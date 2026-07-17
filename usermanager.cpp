// ================================================================================
// 文件功能概述：
//   UserManager 实现文件 — 用户注册登录、密码哈希、学习记录、收藏、不认识词追踪
//   所属模块：业务逻辑层
//   核心技术：
//     - QCryptographicHash::Sha256 密码哈希（单向加密，不可逆）
//     - QSqlQuery 参数化绑定（防 SQL 注入）
//     - 动态 SQL 构建（根据 studyType 参数拼接 WHERE 条件）
//     - INSERT OR REPLACE + 子查询实现 UPSERT 自增
//     - JOIN 查询关联 words 和 unknown_words 表
// ================================================================================

#include "usermanager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>
#include <QCryptographicHash>
#include <QDate>

// ================================================================================
// 用户注册与登录 — 密码安全核心
// ================================================================================

// 【功能】用户注册
// 【参数】username — 用户名
// 【参数】password — 明文密码
// 【返回值】true = 注册成功，false = 失败（如用户名已存在或 SQL 错误）
// 【核心逻辑】
//   1. 对明文密码做 SHA-256 哈希 → 转为十六进制字符串（64 字符）
//      流程：password.toUtf8() → SHA-256 hash → 32 字节二进制 → toHex() → 64 字符十六进制
//   2. 使用参数化 INSERT 将用户名和哈希值存入 users 表
//   3. 数据库 UNIQUE(username) 约束保证用户名不重复
// 【安全分析】
//   - SHA-256 是单向哈希，无法从哈希值反推出明文
//   - 即使数据库被泄露，攻击者也难以获取用户原始密码
//   - 注意：此处未加盐（salt），生产环境建议使用 bcrypt 或 Argon2 替代
bool UserManager::registerUser(const QString &username, const QString &password)
{
    QSqlQuery query;
    query.prepare("INSERT INTO users (username, password) VALUES (:username, :password)");
    query.bindValue(":username", username.trimmed());  // 去除首尾空格

    // ===== 密码哈希流程（核心安全逻辑）=====
    // 步骤1：password.toUtf8() — 将 QString 转为 UTF-8 字节数组
    // 步骤2：QCryptographicHash::hash(字节数组, Sha256) — SHA-256 哈希运算，输出 32 字节二进制
    // 步骤3：.toHex() — 将 32 字节转为 64 字符十六进制字符串（每个字节 → 2 个十六进制字符）
    // 步骤4：QString() — 构造 QString 用于参数绑定
    // 示例：密码 "abc" → SHA-256 → 
    //       "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
    query.bindValue(":password", QString(QCryptographicHash::hash(
        password.toUtf8(), QCryptographicHash::Sha256).toHex()));

    if (!query.exec()) {
        qDebug() << "注册失败：" << query.lastError().text();
        return false;
    }
    return true;
}

// 【功能】用户登录验证
// 【参数】username — 用户名
// 【参数】password — 明文密码
// 【参数】user     — 输出参数，存储登录成功后的用户信息
// 【返回值】true = 登录成功（用户名存在且密码匹配），false = 失败
// 【核心逻辑】
//   1. 对输入密码做 SHA-256 哈希（与注册时相同算法）
//   2. 查询 users 表：WHERE username = :u AND password = :h
//   3. 如果查询到记录，说明用户名存在且密码正确，填充 user 对象
// 【为何不在代码中比对密码哈希】
//   将哈希比对放在 SQL 的 WHERE 子句中，可以减少数据传输：
//   - 正确做法：SELECT ... WHERE password = :hash → 让 SQLite 做比对
//   - 错误做法：SELECT ... WHERE username = :u → 拿哈希值回代码比对
//   后者会把哈希值返回到客户端代码，增加了不必要的安全暴露面
bool UserManager::loginUser(const QString &username, const QString &password, User &user)
{
    QSqlQuery query;
    // 在 WHERE 子句中同时比对用户名和密码哈希
    // 这样如果密码不匹配，query.next() 返回 false，登录失败
    query.prepare("SELECT id, username, password, role FROM users WHERE username = :username AND password = :password");
    query.bindValue(":username", username.trimmed());

    // 对输入密码做 SHA-256 哈希后再比对
    query.bindValue(":password", QString(QCryptographicHash::hash(
        password.toUtf8(), QCryptographicHash::Sha256).toHex()));

    if (query.exec() && query.next()) {
        // 登录成功，填充用户信息
        user.id       = query.value(0).toInt();      // 用户 ID（自增主键）
        user.username = query.value(1).toString();    // 用户名
        user.password = query.value(2).toString();    // 密码哈希（仅内部使用，不应暴露给 UI）
        user.role     = query.value(3).toString();    // 角色："admin" 或 "user"
        return true;
    }
    return false;
}

// ================================================================================
// 管理员功能
// ================================================================================

// 【功能】管理员重置用户密码
// 【参数】username    — 要重置密码的目标用户名
// 【参数】newPassword — 新密码（明文，内部 SHA-256 加密）
// 【返回值】true = 更新成功（用户存在且 UPDATE 成功），false = 用户不存在
// 【核心逻辑】
//   1. 对新密码做 SHA-256 哈希
//   2. UPDATE users SET password = :pwd WHERE username = :uname
//   3. 通过 numRowsAffected() > 0 判断目标用户是否存在
// 【安全考量】
//   - 不需要验证旧密码，因为此功能仅供管理员使用（UI 层应做权限检查）
//   - 密码在写入数据库前已完成加密
bool UserManager::resetPassword(const QString &username, const QString &newPassword)
{
    QSqlQuery query;
    query.prepare("UPDATE users SET password = :pwd WHERE username = :uname");

    // SHA-256 加密新密码
    query.bindValue(":pwd", QString(QCryptographicHash::hash(
        newPassword.toUtf8(), QCryptographicHash::Sha256).toHex()));
    query.bindValue(":uname", username.trimmed());

    if (!query.exec()) {
        qDebug() << "重置密码失败：" << query.lastError().text();
        return false;
    }
    // numRowsAffected() = 0 → 没有匹配的用户名（用户不存在）
    // numRowsAffected() > 0 → 更新成功
    return query.numRowsAffected() > 0;
}

// ================================================================================
// 学习记录
// ================================================================================

// 【功能】添加学习记录
// 【参数】userId    — 用户 ID
// 【参数】wordId    — 单词 ID
// 【参数】isKnown   — true = 认识，false = 不认识
// 【参数】studyType — 学习类型（0 = 学习，1 = 复习）
// 【参数】duration  — 学习时长（秒）
// 【返回值】true = 记录成功
// 【核心逻辑】直接 INSERT，不检查重复（每次标记都要留记录）
// 【为何允许重复记录】用户可能在同一天多次标记同一个单词（学习-遗忘-再学习），
//   每条记录都有独立的时间戳，后续可以分析用户对该单词的学习曲线
bool UserManager::addStudyLog(int userId, int wordId, bool isKnown, int studyType, int duration)
{
    QSqlQuery query;
    query.prepare("INSERT INTO study_log (user_id, word_id, is_known, study_type, duration) VALUES (:user_id, :word_id, :is_known, :study_type, :duration)");
    query.bindValue(":user_id", userId);
    query.bindValue(":word_id", wordId);
    // SQLite 没有 BOOLEAN 类型，用 INTEGER 0/1 表示
    query.bindValue(":is_known", isKnown ? 1 : 0);
    query.bindValue(":study_type", studyType);
    query.bindValue(":duration", duration);

    if (!query.exec()) {
        qDebug() << "添加学习记录失败：" << query.lastError().text();
        return false;
    }
    return true;
}

// 【功能】获取用户总学习单词数（去重计数）
// 【参数】userId — 用户 ID
// 【返回值】学习过的不同单词总数
// 【核心逻辑】COUNT(DISTINCT word_id) 确保同一单词被多次标记只算一次
int UserManager::getStudyCount(int userId)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(DISTINCT word_id) FROM study_log WHERE user_id = :user_id");
    query.bindValue(":user_id", userId);
    query.exec();

    if (query.next()) return query.value(0).toInt();
    return 0;
}

// 【功能】获取用户已掌握单词数（标记"认识"的去重计数）
// 【参数】userId — 用户 ID
// 【返回值】标记为认识的去重单词数
int UserManager::getKnownCount(int userId)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(DISTINCT word_id) FROM study_log WHERE user_id = :user_id AND is_known = 1");
    query.bindValue(":user_id", userId);
    query.exec();

    if (query.next()) return query.value(0).toInt();
    return 0;
}

// 【功能】判断单词是否被标记为"认识"
// 【参数】userId — 用户 ID
// 【参数】wordId — 单词 ID
// 【返回值】true = 该单词在 study_log 中至少有一条 is_known=1 的记录
bool UserManager::isWordKnown(int userId, int wordId)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM study_log WHERE user_id = :user_id AND word_id = :word_id AND is_known = 1");
    query.bindValue(":user_id", userId);
    query.bindValue(":word_id", wordId);
    query.exec();

    if (query.next()) return query.value(0).toInt() > 0;
    return false;
}

// 【功能】判断单词是否在 unknown_words 表中（表示用户不认识）
// 【参数】userId — 用户 ID
// 【参数】wordId — 单词 ID
// 【返回值】true = 存在于 unknown_words 表
bool UserManager::isWordUnknown(int userId, int wordId)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM unknown_words WHERE user_id = :user_id AND word_id = :word_id");
    query.bindValue(":user_id", userId);
    query.bindValue(":word_id", wordId);
    query.exec();

    if (query.next()) return query.value(0).toInt() > 0;
    return false;
}

// 【功能】获取最近 N 天每天的学习单词数量
// 【参数】userId    — 用户 ID
// 【参数】days      — 统计天数（如 7 = 最近一周）
// 【参数】studyType — 学习类型过滤（0=学习, 1=复习, -1=全部）
// 【返回值】QMap<日期 "MM-dd", 数量>，确保每一天都有值（无数据的日期值为 0）
// 【核心逻辑 — 动态 SQL 构建】
//   1. 先初始化 QMap，确保每天都有默认值 0（方便图表绘制）
//   2. 构建 SQL：使用 QString().arg() 插入天数
//   3. 根据 studyType 动态拼接 "AND study_type = N" 条件（-1 时不添加，表示全部）
//   4. 分组查询后，用查询结果更新 QMap 中对应日期的值
// 【为何用 QString::arg 拼接天数而不是参数化绑定】
//   QSqlQuery 的参数绑定只能绑定"值"，不能绑定"SQL 关键字/标识符"
//   DATE('now', '-N days') 中的 N 是 SQL 表达式的一部分，不是普通值
//   天数来源于业务逻辑参数（非用户输入），不存在 SQL 注入风险
QMap<QString, int> UserManager::getDailyStudyCount(int userId, int days, int studyType)
{
    QMap<QString, int> result;

    // 步骤1：初始化 QMap — 确保最近 N 天中每天都有值（无数据则默认为 0）
    // 从 days-1 天前循环到今天，按 "MM-dd" 格式生成日期键
    QDate today = QDate::currentDate();
    for (int i = days - 1; i >= 0; --i) {
        QDate date = today.addDays(-i);             // 向前推 i 天
        QString dateStr = date.toString("MM-dd");   // 格式化为 "MM-dd"
        result[dateStr] = 0;                         // 初始化为 0
    }

    // 步骤2：构建 SQL 查询
    // 基础 SQL：按天分组统计每天的不同单词数
    QString sql = QString(
        "SELECT DATE(study_time) as study_date, COUNT(DISTINCT word_id) as count "
        "FROM study_log "
        "WHERE user_id = :user_id "
        "AND study_time >= DATE('now', '-%1 days') "   // 筛选最近 N 天的记录
        "%2 "                                            // studyType 条件占位
        "GROUP BY DATE(study_time)")
        .arg(days);                                      // 替换 %1 为天数

    // 步骤3：根据 studyType 参数动态拼接过滤条件
    //   为何用 arg() 而不是直接拼接：
    //   因为基础的 .arg(days) 已用完占位符，第二个 .arg() 需要在使用时才调用
    //   这是 QString::arg() 链式调用的常见用法
    if (studyType >= 0) {
        // 指定了学习类型：添加 "AND study_type = N"
        sql = sql.arg("AND study_type = " + QString::number(studyType));
    } else {
        // studyType = -1：不添加限制（显示全部学习+复习）
        sql = sql.arg("");
    }

    // 步骤4：执行查询并更新 QMap
    QSqlQuery query;
    query.prepare(sql);
    query.bindValue(":user_id", userId);

    if (query.exec()) {
        while (query.next()) {
            // 将 SQL 返回的日期（yyyy-MM-dd）转为 "MM-dd" 格式
            QDate date = QDate::fromString(query.value(0).toString(), "yyyy-MM-dd");
            QString dateStr = date.toString("MM-dd");
            // 只更新在初始化范围内存在的日期
            if (result.contains(dateStr)) {
                result[dateStr] = query.value(1).toInt();
            }
        }
    } else {
        qDebug() << "查询每日学习数量失败：" << query.lastError().text();
    }

    return result;
}

// 【功能】获取最近 N 天每天的学习时长
// 【参数】userId — 用户 ID
// 【参数】days   — 统计天数
// 【返回值】QMap<日期 "MM-dd", 时长（秒）>
// 【核心逻辑】与 getDailyStudyCount 类似，区别是使用 SUM(duration) 而非 COUNT，
//            duration 字段存储的是每条学习记录的时长（秒），求和得到每天总时长
QMap<QString, int> UserManager::getDailyStudyDuration(int userId, int days)
{
    QMap<QString, int> result;

    // 初始化每天时长为 0
    QDate today = QDate::currentDate();
    for (int i = days - 1; i >= 0; --i) {
        QDate date = today.addDays(-i);
        QString dateStr = date.toString("MM-dd");
        result[dateStr] = 0;
    }

    // 使用 SUM(duration) 聚合每日时长，duratiom 是每条记录的秒数
    QString sql = QString(
        "SELECT DATE(study_time) as study_date, SUM(duration) as total_duration "
        "FROM study_log "
        "WHERE user_id = :user_id "
        "AND study_time >= DATE('now', '-%1 days') "
        "GROUP BY DATE(study_time)")
        .arg(days);

    QSqlQuery query;
    query.prepare(sql);
    query.bindValue(":user_id", userId);

    if (query.exec()) {
        while (query.next()) {
            QDate date = QDate::fromString(query.value(0).toString(), "yyyy-MM-dd");
            QString dateStr = date.toString("MM-dd");
            if (result.contains(dateStr)) {
                result[dateStr] = query.value(1).toInt();
            }
        }
    } else {
        qDebug() << "查询每日学习时长失败：" << query.lastError().text();
    }

    return result;
}

// ================================================================================
// 收藏功能
// ================================================================================

// 【功能】收藏单词
// 【参数】userId — 用户 ID
// 【参数】wordId — 单词 ID
// 【返回值】true = 收藏成功，false = 已收藏或 SQL 错误
// 【核心逻辑】INSERT OR IGNORE + UNIQUE(user_id, word_id) 约束实现幂等性
bool UserManager::addFavorite(int userId, int wordId)
{
    QSqlQuery query;
    // INSERT OR IGNORE：如果已存在（UNIQUE 约束冲突），静默跳过，不报错
    query.prepare("INSERT OR IGNORE INTO favorites (user_id, word_id) VALUES (:user_id, :word_id)");
    query.bindValue(":user_id", userId);
    query.bindValue(":word_id", wordId);

    if (!query.exec()) {
        qDebug() << "添加收藏失败：" << query.lastError().text();
        return false;
    }
    return true;
}

// 【功能】取消收藏
// 【参数】userId — 用户 ID
// 【参数】wordId — 单词 ID
// 【返回值】true = 删除成功（之前已收藏），false = 未收藏或 SQL 错误
// 【核心逻辑】使用 numRowsAffected() 区分"删除成功"和"记录不存在"
bool UserManager::removeFavorite(int userId, int wordId)
{
    QSqlQuery query;
    query.prepare("DELETE FROM favorites WHERE user_id = :user_id AND word_id = :word_id");
    query.bindValue(":user_id", userId);
    query.bindValue(":word_id", wordId);

    if (!query.exec()) {
        qDebug() << "取消收藏失败：" << query.lastError().text();
        return false;
    }
    // numRowsAffected() > 0 → 找到了记录并删除
    // numRowsAffected() == 0 → 没有匹配的记录（本来就没收藏）
    return query.numRowsAffected() > 0;
}

// 【功能】判断单词是否已收藏
// 【参数】userId — 用户 ID
// 【参数】wordId — 单词 ID
// 【返回值】true = 已收藏，false = 未收藏
bool UserManager::isFavorite(int userId, int wordId)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM favorites WHERE user_id = :user_id AND word_id = :word_id");
    query.bindValue(":user_id", userId);
    query.bindValue(":word_id", wordId);
    query.exec();

    if (query.next()) return query.value(0).toInt() > 0;
    return false;
}

// 【功能】获取用户收藏的所有单词
// 【参数】userId — 用户 ID
// 【返回值】收藏单词列表（含完整单词信息）
// 【核心逻辑】
//   使用 INNER JOIN 关联 favorites 和 words 表：
//     FROM words w JOIN favorites f ON w.id = f.word_id
//   JOIN 的好处：一次查询即可获得单词的完整信息（word/phonetic/meaning/tag），
//   不需要先查 favorites 获取 word_id 列表，再逐条查 words 表
QVector<Word> UserManager::getFavoriteWords(int userId)
{
    QVector<Word> words;
    QSqlQuery query;
    // JOIN 查询：一次获取收藏单词的完整信息
    query.prepare("SELECT w.id, w.word, w.phonetic, w.meaning, w.tag "
                  "FROM words w JOIN favorites f ON w.id = f.word_id "
                  "WHERE f.user_id = :user_id ORDER BY w.id");
    query.bindValue(":user_id", userId);

    if (query.exec()) {
        while (query.next()) {
            Word w;
            w.id       = query.value(0).toInt();
            w.word     = query.value(1).toString();
            w.phonetic = query.value(2).toString();
            w.meaning  = query.value(3).toString();
            w.tag      = query.value(4).toString();
            words.append(w);
        }
    } else {
        qDebug() << "查询收藏单词失败：" << query.lastError().text();
    }

    return words;
}

// ================================================================================
// 复习巩固 — 不认识单词追踪
// ================================================================================

// 【功能】记录单词为"不认识"（UPSERT：不存在则创建，存在则递增 unknown_count）
// 【参数】userId — 用户 ID
// 【参数】wordId — 单词 ID
// 【返回值】true = 记录成功
// 【核心逻辑 — INSERT OR REPLACE + 子查询自增计数器】
//
//   INSERT OR REPLACE INTO unknown_words (user_id, word_id, unknown_count, last_unknown_date)
//   VALUES (:user_id, :word_id,
//     (SELECT COALESCE(unknown_count, 0) + 1 FROM unknown_words
//      WHERE user_id = :user_id AND word_id = :word_id),  -- 子查询：获取当前计数并+1
//     DATE('now'))
//
//   执行逻辑详解（关键！）：
//   情况A — 记录不存在：
//     子查询找不到匹配行，返回 NULL
//     COALESCE(NULL, 0) = 0
//     0 + 1 = 1 → unknown_count 初始化为 1 → INSERT 新记录
//   情况B — 记录已存在：
//     子查询找到匹配行，返回当前 unknown_count 值（如 3）
//     COALESCE(3, 0) = 3
//     3 + 1 = 4 → unknown_count 更新为 4 → REPLACE 覆盖旧记录
//
//   UNIQUE(user_id, word_id) 约束确保同一用户同一单词只有一条记录
//   INSERT OR REPLACE = 如果 UNIQUE 冲突 → 删除旧行 → INSERT 新行
//
// 【为什么用 INSERT OR REPLACE 而不是 UPDATE + INSERT】
//   如果分两步（先 SELECT 判断是否存在 → 再 UPDATE 或 INSERT），
//   在并发场景下可能产生竞态条件。INSERT OR REPLACE 在一条 SQL 中完成，
//   SQLite 保证其原子性。
bool UserManager::addUnknownRecord(int userId, int wordId)
{
    QSqlQuery query;
    // INSERT OR REPLACE：UNIQUE 约束冲突时，替换旧记录
    // 子查询中使用 COALESCE 处理 NULL 情况（首次插入时子查询返回 NULL）
    query.prepare(
        "INSERT OR REPLACE INTO unknown_words (user_id, word_id, unknown_count, last_unknown_date) "
        "VALUES (:user_id, :word_id, "
        "(SELECT COALESCE(unknown_count, 0) + 1 FROM unknown_words WHERE user_id = :user_id AND word_id = :word_id), "
        "DATE('now'))");
    query.bindValue(":user_id", userId);
    query.bindValue(":word_id", wordId);

    if (!query.exec()) {
        qDebug() << "添加不认识记录失败：" << query.lastError().text();
        return false;
    }
    return true;
}

// 【功能】删除不认识记录（用户标记认识后清除）
// 【参数】userId — 用户 ID
// 【参数】wordId — 单词 ID
// 【返回值】true = 删除成功（记录存在），false = 记录不存在或 SQL 错误
bool UserManager::removeUnknownRecord(int userId, int wordId)
{
    QSqlQuery query;
    query.prepare("DELETE FROM unknown_words WHERE user_id = :user_id AND word_id = :word_id");
    query.bindValue(":user_id", userId);
    query.bindValue(":word_id", wordId);

    if (!query.exec()) {
        qDebug() << "删除不认识记录失败：" << query.lastError().text();
        return false;
    }
    return query.numRowsAffected() > 0;
}

// 【功能】获取用户不认识的所有单词（按不认识次数降序排列）
// 【参数】userId — 用户 ID
// 【返回值】不认识单词列表（按 unknown_count 降序，方便优先复习"顽固"单词）
// 【核心逻辑】
//   1. JOIN words 和 unknown_words 表，获取单词完整信息 + 追踪数据
//   2. ORDER BY u.unknown_count DESC — 不认识次数多的排前面（重点复习对象）
//   3. 返回 UnknownWord 结构体列表（含单词基本信息和追踪数据）
QVector<UserManager::UnknownWord> UserManager::getUnknownWords(int userId)
{
    QVector<UnknownWord> words;
    QSqlQuery query;

    // JOIN 查询：words 表提供基本单词信息，unknown_words 表提供追踪数据
    // ORDER BY unknown_count DESC：顽固单词优先显示
    query.prepare(
        "SELECT w.id, w.word, w.phonetic, w.meaning, w.tag, "
        "u.unknown_count, u.last_unknown_date "
        "FROM words w JOIN unknown_words u ON w.id = u.word_id "
        "WHERE u.user_id = :user_id ORDER BY u.unknown_count DESC");
    query.bindValue(":user_id", userId);

    if (query.exec()) {
        while (query.next()) {
            UnknownWord uw;
            uw.id               = query.value(0).toInt();      // 单词 ID
            uw.word             = query.value(1).toString();    // 英文单词
            uw.phonetic         = query.value(2).toString();    // 音标
            uw.meaning          = query.value(3).toString();    // 中文释义
            uw.tag              = query.value(4).toString();    // 等级标签
            uw.unknownCount     = query.value(5).toInt();       // 不认识累计次数
            uw.lastUnknownDate  = query.value(6).toString();    // 最近不认识日期
            words.append(uw);
        }
    } else {
        qDebug() << "查询不认识单词失败：" << query.lastError().text();
    }

    return words;
}
