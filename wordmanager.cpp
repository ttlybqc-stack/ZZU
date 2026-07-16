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

// ============================================================================
// ======================== 词库分类筛选 ======================================
// ============================================================================

void WordManager::setTag(const QString &tag)
{
    m_currentTag = tag;
}

QString WordManager::currentTag() const
{
    return m_currentTag;
}

QStringList WordManager::getDistinctTags()
{
    QStringList tags;
    QSqlQuery query("SELECT DISTINCT tag FROM words WHERE tag IS NOT NULL AND tag != '' ORDER BY tag");
    while (query.next()) {
        tags << query.value(0).toString();
    }
    return tags;
}

// ============================================================================
// ======================== 单词 CRUD 操作 ====================================
// ============================================================================

// 插入单个单词到数据库
// 使用 INSERT OR IGNORE 避免重复插入（words 表有 UNIQUE 约束）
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

// 从 JSON 文件导入单词（追加模式）
// JSON 文件格式要求：数组格式，每个元素包含 word, phonetic, meaning, tag 字段
// 返回值：成功返回导入数量，失败返回 0
int WordManager::importFromJson(const QString &filePath)
{
    QFile file(filePath);
    // 以只读方式打开文件
    if (!file.open(QIODevice::ReadOnly)) {
        qDebug() << "打不开JSON文件：" << filePath;
        return 0;
    }

    // 读取文件内容并解析为 JSON 文档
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
        // 插入单词，成功则计数+1
        if (insertWord(w)) count++;
    }

    qDebug() << "JSON追加导入完成，共导入" << count << "个单词";
    return count;
}

// 从 JSON 文件导入单词（替换模式）
// 步骤：
//   1. 打开并验证 JSON 文件
//   2. 开启数据库事务
//   3. 清空当前词库（DELETE FROM words）
//   4. 重置自增序列（DELETE FROM sqlite_sequence）
//   5. 导入新单词
//   6. 提交事务
// 返回值：成功返回导入数量，失败返回 -1
int WordManager::replaceWordsFromJson(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qDebug() << "打不开JSON文件：" << filePath;
        return -1;
    }

    // 解析 JSON 并检查格式
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    file.close();

    // 验证 JSON 格式是否正确
    if (parseError.error != QJsonParseError::NoError || !doc.isArray()) {
        qDebug() << "JSON格式错误：" << parseError.errorString();
        return -1;
    }

    // 开启数据库事务，保证数据一致性
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.transaction()) {
        qDebug() << "开启事务失败：" << db.lastError().text();
        return -1;
    }

    // 清空当前词库
    QSqlQuery clearQuery;
    if (!clearQuery.exec("DELETE FROM words")) {
        qDebug() << "清空旧词库失败：" << clearQuery.lastError().text();
        db.rollback();  // 回滚事务
        return -1;
    }
    // 重置 words 表的自增序列，使新导入的单词 ID 从 1 开始
    clearQuery.exec("DELETE FROM sqlite_sequence WHERE name='words'");

    int count = 0;
    QJsonArray array = doc.array();
    for (const QJsonValue &val : array) {
        QJsonObject obj = val.toObject();
        Word w;
        w.word     = obj["word"].toString().trimmed();   // 去除首尾空格
        w.phonetic = obj["phonetic"].toString().trimmed();
        w.meaning  = obj["meaning"].toString().trimmed();
        w.tag      = obj["tag"].toString().trimmed();

        // 跳过无效数据（单词或释义为空）
        if (w.word.isEmpty() || w.meaning.isEmpty()) continue;
        if (insertWord(w)) count++;
    }

    // 提交事务
    if (!db.commit()) {
        qDebug() << "提交词库替换失败：" << db.lastError().text();
        db.rollback();
        return -1;
    }

    qDebug() << "JSON替换词库完成，共导入" << count << "个单词";
    return count;
}

// 从 TXT 文件导入单词（追加模式）
// TXT 文件格式要求：每行一个单词，格式为 "单词|音标|释义|标签"
// 返回值：成功返回导入数量，失败返回 -1
int WordManager::importFromTxt(const QString &filePath)
{
    QFile file(filePath);
    // 以只读文本方式打开文件
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qDebug() << "打不开TXT文件：" << filePath;
        return -1;
    }

    int count = 0;
    QTextStream in(&file);
    // 逐行读取文件
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        // 跳过空行
        if (line.isEmpty()) continue;

        // 按 "|" 分隔每行内容
        QStringList parts = line.split('|');
        // 至少需要单词和释义两个字段
        if (parts.size() < 2) continue;

        Word w;
        w.word     = parts.value(0).trimmed();   // 第1个字段：单词
        w.phonetic = parts.value(1).trimmed();   // 第2个字段：音标
        w.meaning  = parts.value(2).trimmed();   // 第3个字段：释义
        w.tag      = parts.value(3).trimmed();   // 第4个字段：标签（可选）

        // 跳过无效数据
        if (w.word.isEmpty() || w.meaning.isEmpty()) continue;
        if (insertWord(w)) count++;
    }

    file.close();
    qDebug() << "TXT追加导入完成，共导入" << count << "个单词";
    return count;
}

// 从 TXT 文件导入单词（替换模式）
// 逻辑与 replaceWordsFromJson 类似，区别在于解析方式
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

// ============================================================================
// ======================== 搜索 + 分页功能 ===================================
// ============================================================================

// 根据关键词搜索单词（不分页）
// 搜索范围：单词和中文释义
// 参数：keyword — 搜索关键词
// 返回值：匹配的单词列表
QVector<Word> WordManager::searchWords(const QString &keyword)
{
    QVector<Word> list;
    QSqlQuery query;
    if (m_currentTag.isEmpty()) {
        query.prepare("SELECT id,word,phonetic,meaning,tag FROM words WHERE word LIKE :keyword OR meaning LIKE :keyword");
    } else {
        query.prepare("SELECT id,word,phonetic,meaning,tag FROM words WHERE (word LIKE :keyword OR meaning LIKE :keyword) AND tag = :tag");
        query.bindValue(":tag", m_currentTag);
    }
    query.bindValue(":keyword", "%" + keyword + "%");
    query.exec();

    // 将查询结果转换为 Word 对象列表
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

// 获取单词总数
// 返回值：数据库中单词的总数量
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

int WordManager::getTotalWordCount()
{
    return getWordCount();
}

int WordManager::getLearnedWordCount(int userId)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(DISTINCT word_id) FROM study_log WHERE user_id = :user_id AND is_known = 1");
    query.bindValue(":user_id", userId);
    query.exec();

    if (query.next()) return query.value(0).toInt();
    return 0;
}

int WordManager::getFavoriteCount(int userId)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM favorites WHERE user_id = :user_id");
    query.bindValue(":user_id", userId);
    query.exec();

    if (query.next()) return query.value(0).toInt();
    return 0;
}

// ============================================================================
// ======================== 测试功能 ==========================================
// ============================================================================

// 从 words 表随机获取 count 个单词
// 使用 SQLite 的 ORDER BY RANDOM() 实现随机抽取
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

// 获取用户不认识的单词（study_log 中 is_known=0 的单词）
// 通过子查询从 study_log 中找出用户标记为不认识且最近未标记为认识的单词
QVector<Word> WordManager::getUnknownWords(int userId, int count)
{
    QVector<Word> list;
    QSqlQuery query;
    QString baseSql =
        "SELECT w.id, w.word, w.phonetic, w.meaning, w.tag FROM words w "
        "WHERE w.id NOT IN ("
        "  SELECT sl2.word_id FROM study_log sl2 "
        "  WHERE sl2.user_id = :uid1 "
        "  AND sl2.is_known = 1 "
        "  AND sl2.id = (SELECT MAX(sl3.id) FROM study_log sl3 "
        "                WHERE sl3.word_id = sl2.word_id AND sl3.user_id = :uid2)"
        ") ";
    if (!m_currentTag.isEmpty()) {
        baseSql += " AND w.tag = :tag ";
    }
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

// 从 words 表随机获取 count 个单词，排除指定 ID 列表
// 用于生成选择题的干扰项：保证干扰项与正确答案不同
QVector<Word> WordManager::getRandomWordsExclude(int count, const QVector<int> &excludeIds)
{
    QVector<Word> list;
    if (count <= 0) return list;

    QSqlQuery query;
    // 构建排除条件
    QString sql = "SELECT id,word,phonetic,meaning,tag FROM words";
    QStringList conditions;
    if (!excludeIds.isEmpty()) {
        QStringList placeholders;
        for (int i = 0; i < excludeIds.size(); ++i) {
            placeholders << QString(":ex%1").arg(i);
        }
        conditions << ("id NOT IN (" + placeholders.join(",") + ")");
    }
    if (!m_currentTag.isEmpty()) {
        conditions << "tag = :tag";
    }
    if (!conditions.isEmpty()) {
        sql += " WHERE " + conditions.join(" AND ");
    }
    sql += " ORDER BY RANDOM() LIMIT :limit";

    query.prepare(sql);
    for (int i = 0; i < excludeIds.size(); ++i) {
        query.bindValue(QString(":ex%1").arg(i), excludeIds[i]);
    }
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

// 获取搜索结果数量
// 参数：keyword — 搜索关键词
// 返回值：匹配的单词数量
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

// 获取分页单词列表（无搜索条件）
// 参数：
//   offset — 起始偏移量（从 0 开始）
//   limit  — 每页数量
// 返回值：当前页的单词列表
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

// ============================================================================
// ======================== 按标签筛选 ========================================
// ============================================================================

// 按标签获取分页单词列表
// 参数：
//   tag    — 单词等级标签（"基础"/"四级"/"六级"，空字符串表示全部）
//   offset — 起始偏移量
//   limit  — 每页数量
// 返回值：当前页的单词列表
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

// 按标签统计单词数量
// 参数：tag — 单词等级标签（空字符串表示全部）
// 返回值：符合条件的单词数量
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

// ============================================================================
// ======================== 搜索 + 分页功能 ===================================
// ============================================================================

// 搜索并分页获取单词列表
// 参数：
//   keyword — 搜索关键词
//   offset  — 起始偏移量
//   limit   — 每页数量
// 返回值：搜索结果的当前页单词列表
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

// ============================================================================
// ======================== 单词查询功能 =======================================
// ============================================================================

// 根据 ID 查询单词
// 参数：
//   id   — 单词 ID
//   word — 输出参数，存储查询结果
// 返回值：true 表示查询成功，false 表示未找到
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

// 获取所有单词（用于导出 PDF）
// 返回值：数据库中所有单词的列表，按 ID 排序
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

// ============================================================================
// ======================== 打卡功能 ==========================================
// ============================================================================

// 用户今日打卡
// 使用 INSERT OR IGNORE 确保同一用户同一天只能打卡一次
// 参数：userId — 用户 ID
// 返回值：true 表示打卡成功，false 表示今日已打卡或失败
bool WordManager::checkInToday(int userId)
{
    QSqlQuery query;
    query.prepare("INSERT OR IGNORE INTO checkins (user_id, checkin_date) VALUES (:uid, :date)");
    query.bindValue(":uid", userId);
    // 使用当前日期格式 "yyyy-MM-dd"
    query.bindValue(":date", QDate::currentDate().toString("yyyy-MM-dd"));

    if (!query.exec()) {
        qDebug() << "打卡失败：" << query.lastError().text();
        return false;
    }

    // numRowsAffected() > 0 表示插入成功（即今日未打卡）
    // numRowsAffected() == 0 表示今日已打卡（UNIQUE 约束导致插入被忽略）
    return query.numRowsAffected() > 0;
}

// 获取用户累计打卡天数
// 参数：userId — 用户 ID
// 返回值：用户累计打卡的天数
int WordManager::getCheckinCount(int userId)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM checkins WHERE user_id = :uid");
    query.bindValue(":uid", userId);
    query.exec();

    if (query.next()) return query.value(0).toInt();
    return 0;
}

// ============================================================================
// ======================== 学习统计 ==========================================
// ============================================================================

// 获取用户今日学习单词数
// 统计 study_log 表中今日用户标记认识/不认识的不同单词数量
// 参数：userId — 用户 ID
// 返回值：用户今日学习的单词数量
int WordManager::getTodayStudyCount(int userId)
{
    QSqlQuery query;
    // 使用 DISTINCT word_id 避免同一单词多次标记导致重复计数
    query.prepare("SELECT COUNT(DISTINCT word_id) FROM study_log "
                  "WHERE user_id = :user_id AND DATE(study_time) = DATE('now')");
    query.bindValue(":user_id", userId);
    query.exec();

    if (query.next()) return query.value(0).toInt();
    return 0;
}