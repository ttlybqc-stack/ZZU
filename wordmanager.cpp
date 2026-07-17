// ================================================================================
// 文件功能概述：
//   WordManager 实现文件 — 词库的增删改查、导入导出、搜索分页、打卡统计
//   所属模块：业务逻辑层
//   核心技术：
//     - QSqlQuery 参数化绑定（防御 SQL 注入）
//     - 数据库事务（保证导入/替换操作的原子性）
//     - 动态 SQL 构建（根据条件拼接 WHERE 子句）
//     - QJsonDocument 解析 JSON 词库文件
//     - QTextStream 解析 TXT 词库文件
//     - SQLite RANDOM() 实现随机抽取
// ================================================================================

#include "wordmanager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QSqlDatabase>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonParseError>
#include <QDate>
#include <QTextStream>
#include <QDebug>

// ================================================================================
// 词库分类筛选
// ================================================================================

// 【功能】设置当前词库标签
// 【参数】tag — 等级标签（如 "四级"、"六级"、"基础"，空=全部）
// 【核心逻辑】直接赋值给成员变量，通过 m_currentTag 隐式影响所有后续查询
void WordManager::setTag(const QString &tag)
{
    m_currentTag = tag;
}

// 【功能】获取当前选中的标签
// 【返回值】当前标签字符串，空=全部
QString WordManager::currentTag() const
{
    return m_currentTag;
}

// 【功能】获取所有不同的标签
// 【参数】无
// 【返回值】去重排序后的标签列表
// 【核心逻辑】使用 SELECT DISTINCT 查询去重，ORDER BY 排序，
//            过滤掉 NULL 和空字符串，确保 UI 下拉框选项干净可用
QStringList WordManager::getDistinctTags()
{
    QStringList tags;
    QSqlQuery query("SELECT DISTINCT tag FROM words WHERE tag IS NOT NULL AND tag != '' ORDER BY tag");
    while (query.next()) {
        tags << query.value(0).toString();
    }
    return tags;
}

// ================================================================================
// 单词 CRUD 操作
// ================================================================================

// 【功能】插入单个单词到数据库
// 【参数】word — 要插入的 Word 对象
// 【返回值】true = 插入成功（或已存在而跳过），false = SQL 执行错误
// 【核心逻辑】
//   - 使用 INSERT OR IGNORE：如果 words 表的 UNIQUE(word, tag) 约束触发冲突，
//     SQLite 不会报错，只会静默跳过。这样无论单词是否已存在，返回值都是 true，
//     简化了调用方的错误处理逻辑。
//   - 使用参数化绑定（prepare + bindValue）：防止 SQL 注入，处理特殊字符转义
bool WordManager::insertWord(const Word &word)
{
    QSqlQuery query;
    // INSERT OR IGNORE：如果单词已存在则跳过，不会报错
    query.prepare("INSERT OR IGNORE INTO words (word,phonetic,meaning,tag) VALUES(:word,:phonetic,:meaning,:tag);");
    query.bindValue(":word", word.word);
    query.bindValue(":phonetic", word.phonetic);
    query.bindValue(":meaning", word.meaning);
    query.bindValue(":tag", word.tag);
    return query.exec();
}

// 【功能】从 JSON 文件导入单词（追加模式）
// 【参数】filePath — JSON 文件路径
// 【返回值】成功返回导入的单词数量，失败返回 0
// 【核心逻辑】
//   - 打开文件 → 解析 JSON 数组 → 遍历每个元素 → 调用 insertWord
//   - 使用 insertWord 而非直接 INSERT，利用了 INSERT OR IGNORE 的去重特性
//   - 返回实际插入的单词数（已存在被跳过的单词不计入 count）
// 【为什么不使用事务】追加模式通常数据量小，不需要事务。如需要大容量追加，应使用替换模式
int WordManager::importFromJson(const QString &filePath)
{
    QFile file(filePath);
    // 以只读方式打开文件
    if (!file.open(QIODevice::ReadOnly)) {
        qDebug() << "打不开JSON文件：" << filePath;
        return 0;
    }

    // 读取文件全部内容并解析为 JSON 文档
    // readAll() 一次性读取全部内容，适合较小的词库文件
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    int count = 0;
    // 遍历 JSON 数组中的每个单词对象
    for (const QJsonValue &val : doc.array()) {
        QJsonObject obj = val.toObject();
        Word w;
        w.word     = obj["word"].toString();
        w.phonetic = obj["phonetic"].toString();
        w.meaning  = obj["meaning"].toString();
        w.tag      = obj["tag"].toString();
        // 调用 insertWord，利用 INSERT OR IGNORE 避免重复
        if (insertWord(w)) count++;
    }

    qDebug() << "JSON追加导入完成，共导入" << count << "个单词";
    return count;
}

// 【功能】从 JSON 文件导入单词（替换模式）
// 【参数】filePath — JSON 文件路径
// 【返回值】成功返回导入的单词数量，失败返回 -1
// 【核心逻辑】
//   1. 验证 JSON 文件格式（必须是数组，否则返回 -1）
//   2. 开启数据库事务（transaction）
//   3. 清空 words 表（DELETE FROM words）
//   4. 重置自增序列（DELETE FROM sqlite_sequence WHERE name='words'）
//   5. 遍历 JSON 逐条 INSERT（跳过 word/meaning 为空的无效数据）
//   6. 提交事务（commit）
//   7. 任何步骤失败都回滚（rollback），返回 -1
// 【为何需要重置 sqlite_sequence】DELETE 不会重置自增计数器，下次 INSERT 的 id
//   会接着之前的最大值继续递增。重置后 id 从 1 开始，保持整洁。
int WordManager::replaceWordsFromJson(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qDebug() << "打不开JSON文件：" << filePath;
        return -1;
    }

    // 解析 JSON 并严格检查格式 — 必须是数组，否则拒绝导入
    // 使用 QJsonParseError 可以获取详细的错误信息用于调试
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    file.close();

    // 验证 JSON 格式是否正确、顶层是否为数组
    if (parseError.error != QJsonParseError::NoError || !doc.isArray()) {
        qDebug() << "JSON格式错误：" << parseError.errorString();
        return -1;
    }

    // 开启数据库事务 — 确保"清空旧数据"和"导入新数据"两步的原子性
    // 如果中途断电或出错，数据库能回滚到操作前的状态
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.transaction()) {
        qDebug() << "开启事务失败：" << db.lastError().text();
        return -1;
    }

    // 步骤1：清空当前词库
    QSqlQuery clearQuery;
    if (!clearQuery.exec("DELETE FROM words")) {
        qDebug() << "清空旧词库失败：" << clearQuery.lastError().text();
        db.rollback();  // 回滚事务 — 保证数据库恢复到操作前状态
        return -1;
    }
    // 步骤2：重置 words 表的自增序列，使新导入的单词 ID 从 1 开始
    //        sqlite_sequence 是 SQLite 的内部表，记录自增字段的当前最大值
    clearQuery.exec("DELETE FROM sqlite_sequence WHERE name='words'");

    int count = 0;
    QJsonArray array = doc.array();
    for (const QJsonValue &val : array) {
        QJsonObject obj = val.toObject();
        Word w;
        w.word     = obj["word"].toString().trimmed();     // 去除首尾空格，避免脏数据
        w.phonetic = obj["phonetic"].toString().trimmed();
        w.meaning  = obj["meaning"].toString().trimmed();
        w.tag      = obj["tag"].toString().trimmed();

        // 过滤无效数据：单词或释义为空的行直接跳过
        if (w.word.isEmpty() || w.meaning.isEmpty()) continue;
        if (insertWord(w)) count++;
    }

    // 步骤3：提交事务
    // commit() 失败也 rollback，确保一致性
    if (!db.commit()) {
        qDebug() << "提交词库替换失败：" << db.lastError().text();
        db.rollback();
        return -1;
    }

    qDebug() << "JSON替换词库完成，共导入" << count << "个单词";
    return count;
}

// 【功能】从 TXT 文件导入单词（追加模式）
// 【参数】filePath — TXT 文件路径
// 【返回值】成功返回导入的单词数量，失败返回 -1
// 【TXT 文件格式】每行一个单词，字段用竖线 "|" 分隔：
//   格式：单词|音标|释义|标签
//   示例：abandon|/əˈbændən/|放弃|四级
// 【核心逻辑】逐行读取 → 按 "|" 分割 → 至少需要单词和释义两个字段 → 调用 insertWord
int WordManager::importFromTxt(const QString &filePath)
{
    QFile file(filePath);
    // 以只读 + 文本模式打开 — QIODevice::Text 会处理 Windows 的 \r\n 换行符
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qDebug() << "打不开TXT文件：" << filePath;
        return -1;
    }

    int count = 0;
    QTextStream in(&file);
    // 逐行读取，适合处理大型 TXT 文件（不需要整个文件读入内存）
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        // 跳过空行（如文件末尾的空行）
        if (line.isEmpty()) continue;

        // 按竖线 "|" 分隔每行内容
        QStringList parts = line.split('|');
        // 至少需要单词和释义两个字段
        if (parts.size() < 2) continue;

        Word w;
        w.word     = parts.value(0).trimmed();   // 第1个字段：英文单词
        w.phonetic = parts.value(1).trimmed();   // 第2个字段：音标
        w.meaning  = parts.value(2).trimmed();   // 第3个字段：释义
        w.tag      = parts.value(3).trimmed();   // 第4个字段：标签（可选）

        // 过滤无效数据
        if (w.word.isEmpty() || w.meaning.isEmpty()) continue;
        if (insertWord(w)) count++;
    }

    file.close();
    qDebug() << "TXT追加导入完成，共导入" << count << "个单词";
    return count;
}

// 【功能】从 TXT 文件导入单词（替换模式）
// 【参数】filePath — TXT 文件路径
// 【返回值】成功返回导入的单词数量，失败返回 -1
// 【核心逻辑】与 replaceWordsFromJson 完全一致，只是数据源格式不同（TXT vs JSON）
//   事务保护流程：开启事务 → 清空词库 → 重置序列 → 逐行导入 → 提交事务
int WordManager::replaceWordsFromTxt(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qDebug() << "打不开TXT文件：" << filePath;
        return -1;
    }

    // 开启数据库事务
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.transaction()) {
        qDebug() << "开启事务失败：" << db.lastError().text();
        return -1;
    }

    // 清空当前词库
    QSqlQuery clearQuery;
    if (!clearQuery.exec("DELETE FROM words")) {
        qDebug() << "清空旧词库失败：" << clearQuery.lastError().text();
        db.rollback();
        return -1;
    }
    // 重置自增序列
    clearQuery.exec("DELETE FROM sqlite_sequence WHERE name='words'");

    int count = 0;
    QTextStream in(&file);
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;

        QStringList parts = line.split('|');
        if (parts.size() < 2) continue;

        Word w;
        w.word     = parts.value(0).trimmed();
        w.phonetic = parts.value(1).trimmed();
        w.meaning  = parts.value(2).trimmed();
        w.tag      = parts.value(3).trimmed();

        if (w.word.isEmpty() || w.meaning.isEmpty()) continue;
        if (insertWord(w)) count++;
    }

    file.close();

    // 提交事务
    if (!db.commit()) {
        qDebug() << "提交词库替换失败：" << db.lastError().text();
        db.rollback();
        return -1;
    }

    qDebug() << "TXT替换词库完成，共导入" << count << "个单词";
    return count;
}

// ================================================================================
// 搜索 + 分页功能
// ================================================================================

// 【功能】根据关键词搜索单词（不分页，返回所有匹配）
// 【参数】keyword — 搜索关键词
// 【返回值】匹配的单词列表
// 【核心逻辑】
//   - 使用 LIKE 进行模糊搜索，%keyword% 匹配任意位置包含关键词的字符串
//   - 同时在 word（英文）和 meaning（中文）两个字段上搜索
//   - 如果设置了 m_currentTag，添加 tag = :tag 条件缩小范围
//   - 使用参数化绑定 % + keyword + % 防止 SQL 注入（LIKE 中的 % 只是通配符）
QVector<Word> WordManager::searchWords(const QString &keyword)
{
    QVector<Word> list;
    QSqlQuery query;

    // 根据 m_currentTag 是否为空，构建不同的 SQL 语句
    if (m_currentTag.isEmpty()) {
        query.prepare("SELECT id,word,phonetic,meaning,tag FROM words WHERE word LIKE :keyword OR meaning LIKE :keyword");
    } else {
        query.prepare("SELECT id,word,phonetic,meaning,tag FROM words WHERE (word LIKE :keyword OR meaning LIKE :keyword) AND tag = :tag");
        query.bindValue(":tag", m_currentTag);
    }
    // LIKE 模糊匹配：% 是 SQL 通配符，表示任意字符序列
    query.bindValue(":keyword", "%" + keyword + "%");
    query.exec();

    // 将查询结果逐行转换为 Word 结构体
    while (query.next()) {
        Word w;
        w.id       = query.value(0).toInt();
        w.word     = query.value(1).toString();
        w.phonetic = query.value(2).toString();
        w.meaning  = query.value(3).toString();
        w.tag      = query.value(4).toString();
        list.append(w);
    }

    return list;
}

// 【功能】获取单词总数
// 【参数】无（隐式使用 m_currentTag 过滤）
// 【返回值】单词总数
// 【核心逻辑】根据 m_currentTag 决定是否加 WHERE 条件
int WordManager::getWordCount()
{
    if (m_currentTag.isEmpty()) {
        QSqlQuery query;
        query.exec("SELECT COUNT(*) FROM words");
        if (query.next()) return query.value(0).toInt();
        return 0;
    }
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM words WHERE tag = :tag");
    query.bindValue(":tag", m_currentTag);
    query.exec();
    if (query.next()) return query.value(0).toInt();
    return 0;
}

// 【功能】获取词库总单词数（语义别名）
int WordManager::getTotalWordCount()
{
    return getWordCount();
}

// 【功能】获取用户已掌握单词数（标记 is_known=1 的去重单词数）
// 【参数】userId — 用户 ID
// 【返回值】已掌握单词数
// 【核心逻辑】COUNT(DISTINCT word_id) 确保同一单词多次标记只算一次
int WordManager::getLearnedWordCount(int userId)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(DISTINCT word_id) FROM study_log WHERE user_id = :user_id AND is_known = 1");
    query.bindValue(":user_id", userId);
    query.exec();

    if (query.next()) return query.value(0).toInt();
    return 0;
}

// 【功能】获取用户收藏单词数
// 【参数】userId — 用户 ID
// 【返回值】收藏单词数量
int WordManager::getFavoriteCount(int userId)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM favorites WHERE user_id = :user_id");
    query.bindValue(":user_id", userId);
    query.exec();

    if (query.next()) return query.value(0).toInt();
    return 0;
}

// ================================================================================
// 测试功能 — 随机抽取
// ================================================================================

// 【功能】从 words 表随机获取 count 个单词
// 【参数】count — 需要的单词数量
// 【返回值】随机单词列表
// 【核心逻辑】
//   - 使用 SQLite 的 ORDER BY RANDOM() 实现随机排序
//   - 通过 LIMIT 限制返回数量
//   - RANDOM() 是 SQLite 内置函数，返回伪随机数（每次查询结果不同）
// 【性能注意】ORDER BY RANDOM() 在大型表上较慢（需要全表扫描 + 排序），
//   但对于 10 万级别的单词表，SQLite 处理速度足够快
QVector<Word> WordManager::getRandomWords(int count)
{
    QVector<Word> list;
    QSqlQuery query;
    if (m_currentTag.isEmpty()) {
        query.prepare("SELECT id,word,phonetic,meaning,tag FROM words ORDER BY RANDOM() LIMIT :limit");
    } else {
        query.prepare("SELECT id,word,phonetic,meaning,tag FROM words WHERE tag = :tag ORDER BY RANDOM() LIMIT :limit");
        query.bindValue(":tag", m_currentTag);
    }
    query.bindValue(":limit", count);
    query.exec();

    while (query.next()) {
        Word w;
        w.id       = query.value(0).toInt();
        w.word     = query.value(1).toString();
        w.phonetic = query.value(2).toString();
        w.meaning  = query.value(3).toString();
        w.tag      = query.value(4).toString();
        list.append(w);
    }
    return list;
}

// 【功能】获取用户不认识的单词（用于复习测验）
// 【参数】userId — 用户 ID
// 【参数】count  — 需要的单词数量
// 【返回值】用户不认识的单词列表（随机排序）
// 【核心逻辑】这是一个复杂子查询，用于精确判断用户是否"已经认识"某个单词：
//
//   排除条件：word_id NOT IN (以下子查询)
//   子查询逻辑（关键！）：
//     SELECT sl2.word_id FROM study_log sl2
//     WHERE sl2.user_id = :uid1
//       AND sl2.is_known = 1                    -- 用户标记为"认识"的记录
//       AND sl2.id = (                          -- 只取该单词的最新一条记录
//         SELECT MAX(sl3.id) FROM study_log sl3
//         WHERE sl3.word_id = sl2.word_id
//           AND sl3.user_id = :uid2
//       )
//
//   为什么需要 MAX(id) 这个子查询：
//   用户的学习流程可能是：标记认识 → 过几天忘了 → 标记不认识 → 重新学习 → 标志认识
//   如果只简单地排除 is_known=1 的所有记录，之前标记认识但后来标记不认识的单词
//   也会被排除。用 MAX(id) 取最新记录可以确保只根据"最近一次"的判断来决定。
QVector<Word> WordManager::getUnknownWords(int userId, int count)
{
    QVector<Word> list;
    QSqlQuery query;

    // 构建 SQL：先从 words 表排除用户最近认识过的单词，再随机排序取 count 条
    QString baseSql =
        "SELECT w.id, w.word, w.phonetic, w.meaning, w.tag FROM words w "
        "WHERE w.id NOT IN ("           // 排除条件开始
        "  SELECT sl2.word_id FROM study_log sl2 "
        "  WHERE sl2.user_id = :uid1 "
        "  AND sl2.is_known = 1 "       // 标记为认识
        "  AND sl2.id = (SELECT MAX(sl3.id) FROM study_log sl3 "  // 取该词最新记录
        "                WHERE sl3.word_id = sl2.word_id AND sl3.user_id = :uid2)"
        ") ";                          // 排除条件结束

    // 如果有词库标签限制，追加 AND w.tag = :tag
    if (!m_currentTag.isEmpty()) {
        baseSql += " AND w.tag = :tag ";
    }

    // 随机排序 + 限制数量
    baseSql += " ORDER BY RANDOM() LIMIT :limit";

    query.prepare(baseSql);
    query.bindValue(":uid1", userId);
    query.bindValue(":uid2", userId);
    if (!m_currentTag.isEmpty()) {
        query.bindValue(":tag", m_currentTag);
    }
    query.bindValue(":limit", count);
    query.exec();

    while (query.next()) {
        Word w;
        w.id       = query.value(0).toInt();
        w.word     = query.value(1).toString();
        w.phonetic = query.value(2).toString();
        w.meaning  = query.value(3).toString();
        w.tag      = query.value(4).toString();
        list.append(w);
    }
    return list;
}

// 【功能】随机获取单词但排除指定 ID 列表
// 【参数】count      — 需要的单词数量
// 【参数】excludeIds — 要排除的单词 ID 列表
// 【返回值】不包含排除 ID 的随机单词列表
// 【核心逻辑】
//   - 动态构建 WHERE id NOT IN (:ex0, :ex1, :ex2, ...) 子句
//   - 每个占位符独立命名（:ex0, :ex1...），因为 QSqlQuery 不支持数组绑定
//   - 使用参数化绑定而非字符串拼接，防止 SQL 注入
//   - 为什么需要排除功能：生成选择题时，正确答案已经作为选项 A，干扰项（B/C/D）
//     不能和正确答案重复，所以需要从候选中排除正确答案的 ID
QVector<Word> WordManager::getRandomWordsExclude(int count, const QVector<int> &excludeIds)
{
    QVector<Word> list;
    if (count <= 0) return list;  // 边界检查

    QSqlQuery query;

    // 动态构建 SQL：根据排除列表大小生成对应数量的占位符
    QString sql = "SELECT id,word,phonetic,meaning,tag FROM words";
    QStringList conditions;

    // 如果排除列表非空，构建 id NOT IN (:ex0, :ex1, ...) 条件
    if (!excludeIds.isEmpty()) {
        QStringList placeholders;
        for (int i = 0; i < excludeIds.size(); ++i) {
            placeholders << QString(":ex%1").arg(i);  // 生成 :ex0, :ex1, :ex2...
        }
        conditions << ("id NOT IN (" + placeholders.join(",") + ")");
    }

    // 如果当前有标签过滤，添加 tag 条件
    if (!m_currentTag.isEmpty()) {
        conditions << "tag = :tag";
    }

    // 用 AND 连接所有条件
    if (!conditions.isEmpty()) {
        sql += " WHERE " + conditions.join(" AND ");
    }

    sql += " ORDER BY RANDOM() LIMIT :limit";

    query.prepare(sql);

    // 绑定所有排除 ID 的参数
    for (int i = 0; i < excludeIds.size(); ++i) {
        query.bindValue(QString(":ex%1").arg(i), excludeIds[i]);
    }

    // 绑定标签参数（如果有）
    if (!m_currentTag.isEmpty()) {
        query.bindValue(":tag", m_currentTag);
    }

    query.bindValue(":limit", count);
    query.exec();

    while (query.next()) {
        Word w;
        w.id       = query.value(0).toInt();
        w.word     = query.value(1).toString();
        w.phonetic = query.value(2).toString();
        w.meaning  = query.value(3).toString();
        w.tag      = query.value(4).toString();
        list.append(w);
    }
    return list;
}

// 【功能】获取搜索结果数量
// 【参数】keyword — 搜索关键词
// 【返回值】匹配的单词数量
int WordManager::getSearchCount(const QString &keyword)
{
    QSqlQuery query;
    if (m_currentTag.isEmpty()) {
        query.prepare("SELECT COUNT(*) FROM words WHERE word LIKE :keyword OR meaning LIKE :keyword");
    } else {
        query.prepare("SELECT COUNT(*) FROM words WHERE (word LIKE :keyword OR meaning LIKE :keyword) AND tag = :tag");
        query.bindValue(":tag", m_currentTag);
    }
    query.bindValue(":keyword", "%" + keyword + "%");
    query.exec();
    if (query.next()) return query.value(0).toInt();
    return 0;
}

// 【功能】获取分页单词列表（无搜索条件）
// 【参数】offset — 起始偏移量（第一页 = 0）
// 【参数】limit  — 每页数量
// 【返回值】当前页的单词列表
// 【核心逻辑】LIMIT :limit OFFSET :offset 是 SQL 标准分页语法，
//            SQLite 原生支持，无需额外处理
QVector<Word> WordManager::getWordsPaged(int offset, int limit)
{
    QVector<Word> list;
    QSqlQuery query;
    if (m_currentTag.isEmpty()) {
        query.prepare("SELECT id,word,phonetic,meaning,tag FROM words LIMIT :limit OFFSET :offset");
    } else {
        query.prepare("SELECT id,word,phonetic,meaning,tag FROM words WHERE tag = :tag LIMIT :limit OFFSET :offset");
        query.bindValue(":tag", m_currentTag);
    }
    query.bindValue(":limit", limit);
    query.bindValue(":offset", offset);
    query.exec();

    while (query.next()) {
        Word w;
        w.id       = query.value(0).toInt();
        w.word     = query.value(1).toString();
        w.phonetic = query.value(2).toString();
        w.meaning  = query.value(3).toString();
        w.tag      = query.value(4).toString();
        list.append(w);
    }

    return list;
}

// ================================================================================
// 按标签筛选
// ================================================================================

// 【功能】按标签获取分页单词列表
// 【参数】tag    — 等级标签（空=全部）
// 【参数】offset — 起始偏移量
// 【参数】limit  — 每页数量
// 【返回值】指定标签下当前页的单词列表
QVector<Word> WordManager::getWordsByTag(const QString &tag, int offset, int limit)
{
    QVector<Word> list;
    QSqlQuery query;
    if (tag.isEmpty()) {
        query.prepare("SELECT id,word,phonetic,meaning,tag FROM words LIMIT :limit OFFSET :offset");
    } else {
        query.prepare("SELECT id,word,phonetic,meaning,tag FROM words WHERE tag = :tag LIMIT :limit OFFSET :offset");
        query.bindValue(":tag", tag);
    }
    query.bindValue(":limit", limit);
    query.bindValue(":offset", offset);
    query.exec();

    while (query.next()) {
        Word w;
        w.id       = query.value(0).toInt();
        w.word     = query.value(1).toString();
        w.phonetic = query.value(2).toString();
        w.meaning  = query.value(3).toString();
        w.tag      = query.value(4).toString();
        list.append(w);
    }

    return list;
}

// 【功能】按标签统计单词数量
// 【参数】tag — 等级标签（空=全部）
// 【返回值】符合条件的单词数量
int WordManager::getWordsByTagCount(const QString &tag)
{
    QSqlQuery query;
    if (tag.isEmpty()) {
        query.exec("SELECT COUNT(*) FROM words");
    } else {
        query.prepare("SELECT COUNT(*) FROM words WHERE tag = :tag");
        query.bindValue(":tag", tag);
        query.exec();
    }
    if (query.next()) return query.value(0).toInt();
    return 0;
}

// ================================================================================
// 搜索 + 分页功能
// ================================================================================

// 【功能】搜索并分页获取单词列表
// 【参数】keyword — 搜索关键词（LIKE 模糊匹配 word 和 meaning 字段）
// 【参数】offset  — 起始偏移量
// 【参数】limit   — 每页数量
// 【返回值】搜索结果的当前页单词列表
QVector<Word> WordManager::searchWordsPaged(const QString &keyword, int offset, int limit)
{
    QVector<Word> list;
    QSqlQuery query;
    if (m_currentTag.isEmpty()) {
        query.prepare("SELECT id,word,phonetic,meaning,tag FROM words WHERE word LIKE :keyword OR meaning LIKE :keyword LIMIT :limit OFFSET :offset");
    } else {
        query.prepare("SELECT id,word,phonetic,meaning,tag FROM words WHERE (word LIKE :keyword OR meaning LIKE :keyword) AND tag = :tag LIMIT :limit OFFSET :offset");
        query.bindValue(":tag", m_currentTag);
    }
    query.bindValue(":keyword", "%" + keyword + "%");
    query.bindValue(":limit", limit);
    query.bindValue(":offset", offset);
    query.exec();

    while (query.next()) {
        Word w;
        w.id       = query.value(0).toInt();
        w.word     = query.value(1).toString();
        w.phonetic = query.value(2).toString();
        w.meaning  = query.value(3).toString();
        w.tag      = query.value(4).toString();
        list.append(w);
    }

    return list;
}

// ================================================================================
// 单词查询功能
// ================================================================================

// 【功能】根据 ID 精确查询单词
// 【参数】id   — 单词 ID（主键）
// 【参数】word — 输出参数，存储查询到的单词数据
// 【返回值】true = 找到该 ID 的单词，false = 未找到
// 【核心逻辑】使用主键查询，速度最快（O(log n) 或 O(1)，取决于 B-Tree 索引）
bool WordManager::getWordById(int id, Word &word)
{
    QSqlQuery query;
    query.prepare("SELECT id,word,phonetic,meaning,tag FROM words WHERE id = :id");
    query.bindValue(":id", id);

    if (query.exec() && query.next()) {
        word.id       = query.value(0).toInt();
        word.word     = query.value(1).toString();
        word.phonetic = query.value(2).toString();
        word.meaning  = query.value(3).toString();
        word.tag      = query.value(4).toString();
        return true;
    }
    return false;
}

// 【功能】获取所有单词（用于 PDF 导出）
// 【参数】无（隐式使用 m_currentTag 过滤）
// 【返回值】数据库中所有单词的列表，按 ID 升序排列
// 【使用场景】用户点击"导出 PDF"时调用，一次性获取全部单词数据
QVector<Word> WordManager::getAllWords()
{
    QVector<Word> words;
    QSqlQuery query;
    if (m_currentTag.isEmpty()) {
        query.exec("SELECT id,word,phonetic,meaning,tag FROM words ORDER BY id");
    } else {
        query.prepare("SELECT id,word,phonetic,meaning,tag FROM words WHERE tag = :tag ORDER BY id");
        query.bindValue(":tag", m_currentTag);
        query.exec();
    }

    while (query.next()) {
        Word w;
        w.id       = query.value(0).toInt();
        w.word     = query.value(1).toString();
        w.phonetic = query.value(2).toString();
        w.meaning  = query.value(3).toString();
        w.tag      = query.value(4).toString();
        words.append(w);
    }

    return words;
}

// ================================================================================
// 打卡功能
// ================================================================================

// 【功能】用户今日打卡
// 【参数】userId — 用户 ID
// 【返回值】true = 打卡成功（今日首次），false = 今日已打卡或 SQL 错误
// 【核心逻辑】
//   1. 使用 INSERT OR IGNORE 插入打卡记录
//   2. checkins 表的 UNIQUE(user_id, checkin_date) 约束确保同天只能一条记录
//   3. 如果今日已打卡，INSERT 会被静默忽略（numRowsAffected() = 0）
//   4. 如果今日未打卡，INSERT 成功（numRowsAffected() = 1）
// 【设计考量】
//   使用 numRowsAffected() > 0 判断是否新增，比先 SELECT 再 INSERT 少一次查询。
//   这是利用数据库唯一约束实现"UPSERT"语义的简洁方式。
bool WordManager::checkInToday(int userId)
{
    QSqlQuery query;
    // INSERT OR IGNORE：利用 UNIQUE 约束实现去重打卡
    query.prepare("INSERT OR IGNORE INTO checkins (user_id, checkin_date) VALUES (:uid, :date)");
    query.bindValue(":uid", userId);
    // 使用 QDate::currentDate() 获取当前系统日期，格式化为 "yyyy-MM-dd"
    // 注意：格式必须与数据库中的 checkin_date 字段格式一致
    query.bindValue(":date", QDate::currentDate().toString("yyyy-MM-dd"));

    if (!query.exec()) {
        qDebug() << "打卡失败：" << query.lastError().text();
        return false;
    }

    // numRowsAffected() > 0 → 插入成功（今日首次打卡）
    // numRowsAffected() == 0 → 被 IGNORE 跳过（今日已打卡）
    return query.numRowsAffected() > 0;
}

// 【功能】获取用户累计打卡天数
// 【参数】userId — 用户 ID
// 【返回值】用户所有历史打卡天数的总和
int WordManager::getCheckinCount(int userId)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM checkins WHERE user_id = :uid");
    query.bindValue(":uid", userId);
    query.exec();

    if (query.next()) return query.value(0).toInt();
    return 0;
}

// ================================================================================
// 学习统计
// ================================================================================

// 【功能】获取用户今日学习单词数
// 【参数】userId — 用户 ID
// 【返回值】今日学习的去重单词数量
// 【核心逻辑】
//   - 使用 DATE(study_time) = DATE('now') 匹配今天的学习记录
//   - 使用 COUNT(DISTINCT word_id) 去重计数，同一单词今天标记多次只算一次
//   - DATE('now') 是 SQLite 内置函数，返回当前 UTC 日期；
//     与 QDate::currentDate() 可能存在时区差异，但同一天内不会有问题
int WordManager::getTodayStudyCount(int userId)
{
    QSqlQuery query;
    // DISTINCT word_id 确保同一单词多次标记只计为一次学习
    query.prepare("SELECT COUNT(DISTINCT word_id) FROM study_log "
                  "WHERE user_id = :user_id AND DATE(study_time) = DATE('now')");
    query.bindValue(":user_id", userId);
    query.exec();

    if (query.next()) return query.value(0).toInt();
    return 0;
}
