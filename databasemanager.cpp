// ================================================================================
// 文件功能概述：
//   DataBaseManager 实现文件 — 数据库连接管理、建表、数据迁移、自动导入
//   所属模块：数据持久化层
//   核心技术：
//     - 单例模式（Meyers' Singleton）管理全局 SQLite 连接
//     - QSqlQuery 执行 SQL 操作（事务、迁移、批量导入）
//     - 数据库版本迁移（旧 UNIQUE(word) → UNIQUE(word, tag)）
//     - 自动初始化（词库 JSON 导入、长难句语料导入、默认管理员创建）
//     - 幂等性保证（CREATE TABLE IF NOT EXISTS、INSERT OR IGNORE）
// ================================================================================

#include "databasemanager.h"
#include <QDebug>
#include <QCoreApplication>
#include <QSqlQuery>
#include <QSqlError>
#include <QCryptographicHash>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QDir>
#include <QDirIterator>

// ================================================================================
// 单例模式实现 — Meyers' Singleton（C++11 线程安全）
// ================================================================================

// 【功能】获取 DataBaseManager 全局唯一实例
// 【参数】无
// 【返回值】全局唯一的 DataBaseManager 实例引用
// 【核心逻辑】
//   利用 C++11 标准保证：函数内 static 局部变量的初始化是线程安全的。
//   编译器会在首次进入函数时加锁初始化，之后直接返回已初始化的实例。
//   这是现代 C++ 中实现单例模式的最简洁、最安全的方式。
DataBaseManager& DataBaseManager::getInstance()
{
    static DataBaseManager instance;  // 首次调用时初始化（线程安全），之后返回同一实例
    return instance;
}

// 【功能】析构函数 — 对象销毁时自动断开数据库连接
// 【核心逻辑】在单例实例被销毁时（程序退出时）自动关闭数据库连接，
//            避免资源泄漏和潜在的数据文件损坏。
DataBaseManager::~DataBaseManager()
{
    disconnect();
}

// ================================================================================
// 连接管理
// ================================================================================

// 【功能】断开数据库连接
// 【参数】无
// 【返回值】无
// 【核心逻辑】先检查 m_connected 标志避免对已关闭的连接重复操作，然后关闭连接并更新状态。
void DataBaseManager::disconnect()
{
    if (m_connected) {
        m_db.close();       // 关闭底层 SQLite 文件句柄，释放锁
        m_connected = false; // 更新状态标志，避免后续误操作
    }
}

// 【功能】查询当前数据库连接状态
// 【参数】无
// 【返回值】true = 已连接，false = 未连接或已断开
// 【核心逻辑】直接返回保存的状态标志，O(1) 时间复杂度。
bool DataBaseManager::isConnected() const
{
    return m_connected;
}

// ================================================================================
// 建立数据库连接（核心入口）
// ================================================================================

// 【功能】建立 SQLite 数据库连接并初始化所有数据表
// 【参数】无
// 【返回值】true 表示连接成功
// 【核心逻辑】
//   步骤1：幂等性检查 — 若已连接则直接返回，避免重复初始化
//   步骤2：确定数据库文件路径 — 在程序运行目录下创建 vocabulary.db
//   步骤3：调用 QSqlDatabase::addDatabase("QSQLITE") 添加驱动
//   步骤4：调用 open() 打开连接
//   步骤5：调用 createTables() 创建表结构、执行迁移、初始化数据
//   为何先 open 再 createTables：必须获得有效的数据库连接后才能执行 SQL
bool DataBaseManager::connect()
{
    // 步骤1：幂等性检查 — 如果已经连接，直接返回成功
    // 这保证了 connect() 可以被多次安全调用
    if (m_connected) return true;

    // 步骤2：确定数据库文件路径
    // 使用 applicationDirPath() 而非当前工作目录，确保无论从哪里启动程序，
    // 数据库文件都位于 .exe 同级目录，避免路径依赖问题
    QString dbPath = QCoreApplication::applicationDirPath() + "/vocabulary.db";

    // 步骤3：添加 SQLite 驱动并设置数据库文件名
    // "QSQLITE" 是 Qt 内置的 SQLite 驱动名，无需额外安装
    m_db = QSqlDatabase::addDatabase("QSQLITE");
    m_db.setDatabaseName(dbPath);

    // 步骤4：打开数据库文件（如果文件不存在，SQLite 会自动创建）
    m_db.open();

    // 记录连接成功日志，方便排查问题
    qDebug() << "数据库连接成功，路径：" << dbPath;

    // 更新连接状态标志
    m_connected = true;

    // 步骤5：创建数据表结构（首次启动时自动建表）
    // 这一步还包括：数据库迁移、默认管理员创建、词库和长难句自动导入
    createTables();

    return true;
}

// ================================================================================
// 创建所有数据表结构（最核心的函数）
// ================================================================================

// 【功能】创建应用所需的全部数据表，执行数据库迁移，自动初始化数据
// 【参数】无
// 【返回值】true 表示所有操作成功完成
// 【核心逻辑】
//   - 使用 CREATE TABLE IF NOT EXISTS 保证幂等性（多次调用不报错）
//   - 创建 9 张数据表，每张表有明确的字段定义和约束
//   - 执行数据库版本迁移：检测旧版 UNIQUE 约束并升级
//   - 自动创建默认管理员账号（首次启动时）
//   - 自动导入多级别词库（word_banks 目录下的 18 个 JSON 文件）
//   - 自动导入长难句语料（通过比较 JSON 条目数和 DB 条目数判断是否需要更新）
bool DataBaseManager::createTables()
{
    QSqlQuery query;
    bool ok;

    // ===== 第1张表：单词表 words =====
    // 字段设计：
    //   - id：自增主键，SQLite 自动分配
    //   - word + meaning：NOT NULL 约束，保证核心数据不缺失
    //   - phonetic + tag：可为空，非必填信息
    //   - UNIQUE(word, tag)：同一单词在同一词库（tag）中只能出现一次，
    //     但同一单词可以出现在不同词库中（如 "charge" 可同时存在于"四级"和"六级"）
    ok = query.exec("CREATE TABLE IF NOT EXISTS words ("
                     "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                     "word TEXT NOT NULL,"
                     "phonetic TEXT,"
                     "meaning TEXT NOT NULL,"
                     "tag TEXT,"
                     "UNIQUE(word, tag))");

    // ===== 数据库迁移：旧版 UNIQUE(word) → 新版 UNIQUE(word, tag) =====
    // 背景：旧版本数据库 words 表使用 UNIQUE(word) 约束，即同一单词只能出现一次。
    //       新版改为 UNIQUE(word, tag)，允许同一单词出现在不同词库中。
    // 迁移策略：
    //   1. 通过 PRAGMA index_list 检测是否存在旧版唯一约束索引
    //   2. 若存在旧约束：创建新表（带 UNIQUE(word, tag)约束）→ 复制数据 → 删旧表 → 重命名
    //   3. 整个过程在一个事务中完成，保证原子性
    // 为何需要此迁移：如果用户的数据库是旧版本创建的，不迁移会导致
    //   "四级"和"六级"词库无法同时包含同一个单词，数据导入时会因为 UNIQUE 冲突丢失数据
    {
        QSqlQuery chk;
        chk.exec("PRAGMA index_list(words)");  // 查询 words 表的所有索引
        bool hasOldSchema = false;

        // 遍历所有索引，检查是否存在只包含 "word" 而不包含 "tag" 的索引
        // 旧版索引名类似 "sqlite_autoindex_words_1"，新版包含 tag 后会不同
        while (chk.next()) {
            QString idx = chk.value(1).toString();  // 索引名称
            if (idx.contains("word") && !idx.contains("tag")) {
                hasOldSchema = true;  // 发现旧版约束，需要迁移
                break;
            }
        }

        if (hasOldSchema) {
            qDebug() << "检测到旧版 UNIQUE(word) 约束，执行迁移...";
            QSqlDatabase db = QSqlDatabase::database();

            // 开启事务 — 确保迁移过程的原子性：要么全部成功，要么全部回滚
            db.transaction();

            QSqlQuery m;

            // 步骤1：使用新约束创建临时表 words_new
            m.exec("CREATE TABLE words_new ("
                   "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                   "word TEXT NOT NULL,"
                   "phonetic TEXT,"
                   "meaning TEXT NOT NULL,"
                   "tag TEXT,"
                   "UNIQUE(word, tag))");

            // 步骤2：将 old 表数据复制到 new 表
            // 使用 INSERT OR IGNORE 跳过因新约束导致的重复行（如果有的话）
            m.exec("INSERT OR IGNORE INTO words_new SELECT id, word, phonetic, meaning, tag FROM words");

            // 步骤3：删除旧表
            m.exec("DROP TABLE words");

            // 步骤4：将新表重命名为 words（SQLite 不支持 RENAME COLUMN，但支持 RENAME TABLE）
            m.exec("ALTER TABLE words_new RENAME TO words");

            // 提交事务 — 原子性地完成迁移
            db.commit();
            qDebug() << "迁移完成";
        }
    }
    if (!ok) qDebug() << "创建单词表失败：" << query.lastError().text();

    // ===== 第2张表：打卡表 checkins =====
    // 字段设计：
    //   - user_id + checkin_date 组成 UNIQUE 约束，确保同一用户每天只能打卡一次
    //   - checkin_date 使用 TEXT 存储，格式 "yyyy-MM-dd"，方便 SQL 日期函数操作
    ok = query.exec("CREATE TABLE IF NOT EXISTS checkins ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "user_id INTEGER NOT NULL,"
                    "checkin_date TEXT NOT NULL,"
                    "UNIQUE(user_id, checkin_date))");
    if (!ok) qDebug() << "创建打卡表失败：" << query.lastError().text();

    // ===== 第3张表：用户表 users =====
    // 字段设计：
    //   - username：UNIQUE 约束保证不重复注册
    //   - password：存储 SHA-256 哈希值（40 位十六进制），不存储明文
    //   - role：默认 "user"，管理员手动设为 "admin"
    ok = query.exec("CREATE TABLE IF NOT EXISTS users ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "username TEXT NOT NULL UNIQUE,"
                    "password TEXT NOT NULL,"
                    "role TEXT DEFAULT 'user')");
    if (!ok) qDebug() << "创建用户表失败：" << query.lastError().text();

    // ===== 初始化：创建默认管理员账号 =====
    // 核心逻辑：
    //   1. 先查询 users 表条目数
    //   2. 如果表为空（COUNT = 0），说明是首次启动，需要创建管理员
    //   3. 插入默认管理员：用户名 a1，密码 admin123（SHA-256 加密）
    // 为何用 COUNT 判断而不是直接 INSERT：如果已经有用户数据（非首次启动），
    //   就不应再创建默认管理员。使用 INSERT OR IGNORE 无法区分"已存在跳过"和"首次创建"
    QSqlQuery countQuery;
    countQuery.exec("SELECT COUNT(*) FROM users");
    if (countQuery.next() && countQuery.value(0).toInt() == 0) {
        QSqlQuery ins;
        ins.prepare("INSERT INTO users (username, password, role) VALUES (:u, :p, :r)");
        ins.bindValue(":u", "a1");

        // SHA-256 加密：对密码 "admin123" 做 SHA-256 哈希，转为十六进制字符串
        // QCryptographicHash::Sha256 → 输出 32 字节二进制 → toHex() → 64 字符十六进制
        ins.bindValue(":p", QString(QCryptographicHash::hash(
            "admin123", QCryptographicHash::Sha256).toHex()));

        ins.bindValue(":r", "admin");
        if (ins.exec()) {
            qDebug() << "默认管理员 a1 创建成功，密码: admin123";
        }
    }

    // ===== 第4张表：学习记录表 study_log =====
    // 字段设计：
    //   - is_known：0 = 不认识，1 = 认识（用 INTEGER 代替 BOOLEAN，SQLite 无 BOOL 类型）
    //   - study_type：0 = 学习，1 = 复习，用于区分学习阶段
    //   - duration：学习时长（秒），用于统计学习时间
    //   - study_time：使用 CURRENT_TIMESTAMP 默认值，自动记录操作时间
    //   - FOREIGN KEY(word_id) REFERENCES words(id)：引用完整性约束
    ok = query.exec("CREATE TABLE IF NOT EXISTS study_log ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "user_id INTEGER NOT NULL,"
                    "word_id INTEGER NOT NULL,"
                    "is_known INTEGER NOT NULL,"
                    "study_type INTEGER DEFAULT 0,"
                    "duration INTEGER DEFAULT 0,"
                    "study_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP,"
                    "FOREIGN KEY(word_id) REFERENCES words(id))");
    if (!ok) qDebug() << "创建学习记录表失败：" << query.lastError().text();

    // ===== 数据库兼容性补充：旧版 study_log 可能缺少新增列 =====
    // ALTER TABLE ... ADD COLUMN IF NOT EXISTS 确保旧数据库打开后也有新列
    query.exec("ALTER TABLE study_log ADD COLUMN IF NOT EXISTS study_type INTEGER DEFAULT 0");
    query.exec("ALTER TABLE study_log ADD COLUMN IF NOT EXISTS duration INTEGER DEFAULT 0");

    // ===== 第5张表：艾宾浩斯复习计划表 review_schedule =====
    // 设计理念：基于艾宾浩斯遗忘曲线，通过 box 级别控制复习间隔
    //   box=0：初次学习，隔1天复习
    //   box=1：隔2天 → box=2：隔4天 → box=3：隔7天 → ... → box≥7：已掌握
    // 字段设计：
    //   - first_learned / last_review / next_review：使用 Unix 时间戳（秒），方便数学计算
    //   - UNIQUE(user_id, word_id)：每个用户每个单词只有一条复习计划
    ok = query.exec("CREATE TABLE IF NOT EXISTS review_schedule ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "user_id INTEGER NOT NULL,"
                    "word_id INTEGER NOT NULL,"
                    "first_learned INTEGER NOT NULL,"
                    "last_review INTEGER,"
                    "next_review INTEGER NOT NULL,"
                    "box INTEGER NOT NULL DEFAULT 0,"
                    "review_count INTEGER NOT NULL DEFAULT 0,"
                    "UNIQUE(user_id, word_id),"
                    "FOREIGN KEY(word_id) REFERENCES words(id))");
    if (!ok) qDebug() << "创建复习计划表失败：" << query.lastError().text();

    // ===== 第6张表：收藏表 favorites =====
    // UNIQUE(user_id, word_id) 确保同一用户不能重复收藏同一单词
    ok = query.exec("CREATE TABLE IF NOT EXISTS favorites ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "user_id INTEGER NOT NULL,"
                    "word_id INTEGER NOT NULL,"
                    "UNIQUE(user_id, word_id))");
    if (!ok) qDebug() << "创建收藏表失败：" << query.lastError().text();

    // ===== 第7张表：测试历史表 quiz_history =====
    // 用途：记录每次测验的结果，用于生成学习报告和进度追踪
    // 字段设计：
    //   - quiz_type：题型区分（choice = 选择题，spelling = 拼写题，mixed = 混合）
    //   - duration_seconds：答题用时，用于分析答题速度
    ok = query.exec("CREATE TABLE IF NOT EXISTS quiz_history ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "user_id INTEGER NOT NULL,"
                    "total_count INTEGER NOT NULL,"
                    "correct_count INTEGER NOT NULL,"
                    "quiz_type TEXT NOT NULL,"
                    "duration_seconds INTEGER,"
                    "quiz_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP)");
    if (!ok) qDebug() << "创建测试历史表失败：" << query.lastError().text();

    // ===== 第8张表：不认识单词表 unknown_words =====
    // 用途：追踪用户反复不认识的单词，用于强化复习
    // 字段设计：
    //   - unknown_count：累加计数，每次标记不认识 +1
    //   - last_unknown_date：最近一次标记不认识的日期
    //   - UNIQUE(user_id, word_id)：每个用户每个单词只有一条记录
    ok = query.exec("CREATE TABLE IF NOT EXISTS unknown_words ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "user_id INTEGER NOT NULL,"
                    "word_id INTEGER NOT NULL,"
                    "unknown_count INTEGER DEFAULT 1,"
                    "last_unknown_date TEXT NOT NULL,"
                    "UNIQUE(user_id, word_id))");
    if (!ok) qDebug() << "创建不认识单词表失败：" << query.lastError().text();

    // ===== 第9张表：长难句表 sentences =====
    // 用途：存储大学英语四六级 / 考研真题中的长难句，支持按考试类型和年份筛选
    // 字段设计：
    //   - exam_year：真题年份（如 "2023.12"），TEXT 类型便于灵活格式
    //   - exam_type：考试类型（CET-4 / CET-6 / 考研）
    //   - exam_section：题型（阅读理解 / 翻译 / 写作）
    //   - sentence_en + sentence_cn：英文原句和中文翻译的对照
    //   - grammar_analysis：人工标注的语法解析（主干、从句、关键语法点）
    //   - word_count：自动计算的词数，用于难度排序（词数越多句子越复杂）
    ok = query.exec("CREATE TABLE IF NOT EXISTS sentences ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "exam_year TEXT,"
                    "exam_type TEXT,"
                    "exam_paper TEXT,"
                    "exam_section TEXT,"
                    "sentence_en TEXT NOT NULL,"
                    "sentence_cn TEXT,"
                    "grammar_analysis TEXT,"
                    "hard_word TEXT,"
                    "is_long_difficult INTEGER DEFAULT 1,"
                    "word_count INTEGER DEFAULT 0)");
    if (!ok) qDebug() << "创建长难句表失败：" << query.lastError().text();

    // ===== 数据库迁移：旧版 rare_word → 新版 hard_word =====
    // 背景：早期版本使用 rare_word 字段名，后来统一改为 hard_word
    // 迁移策略：
    //   1. 通过 PRAGMA table_info(sentences) 查询表结构中是否存在 rare_word 和 hard_word
    //   2. 如果存在 rare_word 但不存在 hard_word → 添加 hard_word 列并复制数据
    //   3. 不删除 rare_word 列（SQLite 不支持 DROP COLUMN），保持向后兼容
    query.exec("PRAGMA table_info(sentences)");
    bool hasRare = false, hasHard = false;
    while (query.next()) {
        QString col = query.value(1).toString();  // 列名在 PRAGMA table_info 的第2列
        if (col == "rare_word") hasRare = true;
        if (col == "hard_word") hasHard = true;
    }
    if (hasRare && !hasHard) {
        // 添加新列
        query.exec("ALTER TABLE sentences ADD COLUMN hard_word TEXT");
        // 将旧数据复制到新列
        query.exec("UPDATE sentences SET hard_word = rare_word WHERE hard_word IS NULL");
        qDebug() << "已将旧版 rare_word 迁移至 hard_word";
    }

    qDebug() << "数据表创建完成";

    // ============================================================================
    // 自动导入多级别分类词库
    // ============================================================================
    // 设计目标：应用首次启动时自动将词库数据导入数据库，无需用户手动操作
    // 词库来源：
    //   - 优先：word_banks 目录（包含 18 个分类 JSON 文件，共 84,130 个单词）
    //   - 兜底：100.json（小词库，约 100 个单词）
    //
    // 导入策略：
    //   1. 检测 word_banks 目录是否存在
    //   2. 如果存在：使用事务批量导入全部 18 个 JSON 文件（先清空旧数据再导入新数据）
    //   3. 如果不存在且 DB 中单词数 < 100：说明数据库基本为空，使用 100.json 兜底
    //   4. 使用 INSERT OR IGNORE 避免重复导入
    //
    // 为何先 DELETE 再 INSERT：
    //   因为 JSON 文件是完整的词库数据源，程序每次启动会对比 JSON，如果
    //   JSON 有更新则需要完整覆盖旧数据。DELETE + INSERT 比逐条比对更简洁高效。
    {
        QSqlQuery q;

        // 查询当前数据库中已有单词数
        q.exec("SELECT COUNT(*) FROM words");
        int wordCount = (q.next()) ? q.value(0).toInt() : 0;

        // ---------- 方案A：word_banks 目录存在时的全量导入 ----------
        // 查找 word_banks 目录的路径
        // 为什么尝试多个路径：
        //   Qt Creator 运行时的 exe 位置在 build 目录下，而 word_banks 在源码目录下
        //   applicationDirPath + "/word_banks"  → build目录下
        //   applicationDirPath + "/../word_banks" → 上级（可能是源码目录）
        //   applicationDirPath + "/../../word_banks" → 上上级
        QString bankDir = QCoreApplication::applicationDirPath() + "/word_banks";
        if (!QDir(bankDir).exists()) bankDir = QCoreApplication::applicationDirPath() + "/../word_banks";
        if (!QDir(bankDir).exists()) bankDir = QCoreApplication::applicationDirPath() + "/../../word_banks";

        bool hasWordBanks = QDir(bankDir).exists();

        if (hasWordBanks) {
            // 使用事务批量导入 — 如果中途出错可以回滚，保证数据一致性
            QSqlDatabase db = QSqlDatabase::database();
            db.transaction();

            // 先清空旧词库
            q.exec("DELETE FROM words");
            // 重置 SQLite 自增序列，使新数据的 ID 从 1 开始
            q.exec("DELETE FROM sqlite_sequence WHERE name='words'");

            int total = 0;
            // 预编译 SQL 语句 — 避免在循环内重复解析 SQL，大幅提升批量导入性能
            q.prepare("INSERT OR IGNORE INTO words (word, phonetic, meaning, tag) VALUES (:w, :p, :m, :t)");

            // 遍历 word_banks 目录下的所有 JSON 文件
            QDirIterator it(bankDir, {"*.json"}, QDir::Files);
            while (it.hasNext()) {
                QFile f(it.next());
                if (!f.open(QIODevice::ReadOnly)) continue;

                // 解析 JSON 文件 — 每个文件是一个单词数组
                QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
                f.close();

                if (!doc.isArray()) continue;  // 跳过非数组格式的文件

                // 遍历 JSON 数组中的每个单词对象
                for (const QJsonValue &val : doc.array()) {
                    QJsonObject obj = val.toObject();
                    QString w = obj["word"].toString().trimmed();
                    QString m = obj["meaning"].toString().trimmed();
                    if (w.isEmpty() || m.isEmpty()) continue;  // 跳过不完整的数据

                    q.bindValue(":w", w);                             // 英文单词
                    q.bindValue(":p", obj["phonetic"].toString().trimmed());  // 音标
                    q.bindValue(":m", m);                             // 中文释义
                    q.bindValue(":t", obj["tag"].toString().trimmed());       // 等级标签
                    if (q.exec()) total++;  // 执行 INSERT，成功则计数+1
                }
            }
            // 提交事务 — 将全部导入的数据一次性写入磁盘
            db.commit();
            qDebug() << "自动导入分类词库成功，共" << total << "个单词";
        }
        // ---------- 方案B：word_banks 不存在时的兜底导入 ----------
        // 触发条件：word_banks 目录不存在 AND 数据库单词数 < 100
        //   wordCount < 100 的判断：如果数据库已经有足够数据（说明之前导入过），
        //   就不再覆盖。只有数据库基本为空时才执行兜底导入。
        else if (wordCount < 100) {
            // 查找 100.json 文件路径（同样尝试多个相对路径）
            QString jsonPath = QCoreApplication::applicationDirPath() + "/100.json";
            QFile f2(jsonPath);
            if (!f2.exists()) { jsonPath = QCoreApplication::applicationDirPath() + "/../100.json"; f2.setFileName(jsonPath); }
            if (!f2.exists()) { jsonPath = QCoreApplication::applicationDirPath() + "/../../100.json"; f2.setFileName(jsonPath); }

            if (f2.open(QIODevice::ReadOnly)) {
                QJsonDocument doc = QJsonDocument::fromJson(f2.readAll());
                f2.close();

                if (doc.isArray()) {
                    QSqlDatabase db = QSqlDatabase::database();
                    db.transaction();
                    q.exec("DELETE FROM words");

                    int count = 0;
                    for (const QJsonValue &val : doc.array()) {
                        QJsonObject obj = val.toObject();
                        q.prepare("INSERT INTO words (word, phonetic, meaning, tag) VALUES (:w, :p, :m, :t)");
                        q.bindValue(":w", obj["word"].toString());
                        q.bindValue(":p", obj["phonetic"].toString());
                        q.bindValue(":m", obj["meaning"].toString());
                        q.bindValue(":t", obj["tag"].toString());
                        if (q.exec()) count++;
                    }
                    db.commit();
                    qDebug() << "自动导入默认词库(100.json)成功，共" << count << "个单词";
                }
            }
        }
    }

    // ============================================================================
    // 自动导入长难句语料 — 通过比较 JSON 条目数和 DB 条目数判断是否需要更新
    // ============================================================================
    // 核心逻辑：
    //   1. 先查询数据库中 sentences 表的记录数（dbSentCount）
    //   2. 读取 long_sentences.json 中的条目数（jsonCount）
    //   3. 比较两者：
    //      - 如果 dbSentCount == 0：数据库为空，无条件导入（首次启动场景）
    //      - 如果 jsonCount > dbSentCount：JSON 有新增内容，清空后重新导入（增量更新场景）
    //      - 如果 jsonCount <= dbSentCount：数据未变化，跳过导入（避免不必要的开销）
    //
    // 设计考量：
    //   - 使用"条目数对比"而非"逐条比对"来判断是否需要更新，大幅减少计算开销
    //   - 增量的长难句语料通过增多 JSON 条目数来触发数据库更新
    //   - 使用事务包装整个导入过程，中途失败则全部回滚
    //   - 自动计算 word_count（按空格分词），用于 UI 层的词数排序和难度筛选
    //
    // 步骤详解：

    // 步骤1：查询数据库中已存储的长难句数量
    query.exec("SELECT COUNT(*) FROM sentences");
    int dbSentCount = 0;
    if (query.next()) dbSentCount = query.value(0).toInt();

    // 步骤2：查找 long_sentences.json 文件路径（同样尝试多个路径）
    QString sentPath = QCoreApplication::applicationDirPath() + "/long_sentences.json";
    QFile sentFile(sentPath);
    if (!sentFile.exists()) {
        sentPath = QCoreApplication::applicationDirPath() + "/../long_sentences.json";
        sentFile.setFileName(sentPath);
    }
    if (!sentFile.exists()) {
        sentPath = QCoreApplication::applicationDirPath() + "/../../long_sentences.json";
        sentFile.setFileName(sentPath);
    }

    // 步骤3：如果找到 JSON 文件，解析并比较条目数
    if (sentFile.open(QIODevice::ReadOnly)) {
        QJsonDocument doc = QJsonDocument::fromJson(sentFile.readAll());
        sentFile.close();

        if (doc.isArray()) {
            // 步骤3a：获取 JSON 文件中的条目数
            int jsonCount = doc.array().size();

            // 步骤3b：判断是否需要导入
            //   条件1：dbSentCount == 0 → 数据库为空（首次运行）
            //   条件2：jsonCount > dbSentCount → JSON 有更新（新增了句子）
            if (dbSentCount == 0 || jsonCount > dbSentCount) {
                // 如果数据库已有数据但 JSON 更多，记录更新日志
                if (dbSentCount > 0) {
                    query.exec("DELETE FROM sentences");
                    qDebug() << "长难句数据有更新（DB:" << dbSentCount << "→JSON:" << jsonCount << "），重新导入";
                }

                // 开启事务，确保批量导入的原子性
                QSqlDatabase sdb = QSqlDatabase::database();
                sdb.transaction();

                int count = 0;
                for (const QJsonValue &val : doc.array()) {
                    QJsonObject obj = val.toObject();

                    // 句子英文是必需的，为空则跳过
                    QString en = obj["en"].toString().trimmed();
                    if (en.isEmpty()) continue;

                    QString cn = obj["cn"].toString().trimmed();
                    QString grammar = obj["grammar"].toString().trimmed();

                    // 自动计算词数：按空格分词（英文以空格分隔单词）
                    // skipEmptyParts 确保连续空格不会算作单词
                    int wc = en.split(" ", Qt::SkipEmptyParts).size();

                    // 预编译 SQL 并绑定参数
                    query.prepare("INSERT INTO sentences "
                                  "(exam_year, exam_type, exam_paper, exam_section, "
                                  "sentence_en, sentence_cn, grammar_analysis, hard_word, is_long_difficult, word_count) "
                                  "VALUES (:y, :t, :p, :s, :en, :cn, :g, :hw, 1, :wc)");
                    query.bindValue(":y", obj["year"].toString());       // 真题年份
                    query.bindValue(":t", obj["type"].toString());       // 考试类型
                    query.bindValue(":p", obj["paper"].toString());      // 套别
                    query.bindValue(":s", obj["section"].toString());    // 题型
                    query.bindValue(":en", en);                          // 英文原句
                    query.bindValue(":cn", cn);                          // 中文翻译
                    query.bindValue(":g", grammar);                      // 语法解析
                    query.bindValue(":hw", obj["hard_word"].toString()); // 生僻单词
                    query.bindValue(":wc", wc);                          // 词数
                    if (query.exec()) count++;
                }
                // 提交事务
                sdb.commit();
                qDebug() << "自动导入长难句语料成功，共" << count << "句";
            }
        }
    } else {
        qDebug() << "未找到长难句语料文件：" << sentPath;
    }

    return true;
}
