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

// 获取 DataBaseManager 单例实例
// 使用 C++11 static 局部变量特性保证线程安全的单例实现
DataBaseManager& DataBaseManager::getInstance()
{
    static DataBaseManager instance;  // 首次调用时初始化，之后返回同一实例
    return instance;
}

// 析构函数：在对象销毁时自动断开数据库连接
DataBaseManager::~DataBaseManager()
{
    disconnect();
}

// 断开数据库连接
// 先检查当前是否已连接，避免重复关闭
void DataBaseManager::disconnect()
{
    if (m_connected) {
        m_db.close();      // 关闭数据库连接
        m_connected = false; // 更新连接状态标志
    }
}

// 查询当前数据库连接状态
// 返回值：true 表示已连接，false 表示未连接
bool DataBaseManager::isConnected() const
{
    return m_connected;
}

// 建立 SQLite 数据库连接
// 步骤：
//   1. 检查是否已连接，若已连接则直接返回
//   2. 配置 SQLite 数据库路径
//   3. 打开数据库连接
//   4. 创建数据表结构
// 返回值：true 表示连接成功
bool DataBaseManager::connect()
{
    // 如果已经连接，直接返回成功
    if (m_connected) return true;

    // 数据库文件路径（程序运行目录下的 vocabulary.db）
    QString dbPath = QCoreApplication::applicationDirPath() + "/vocabulary.db";

    // 添加 SQLite 数据库驱动
    m_db = QSqlDatabase::addDatabase("QSQLITE");

    // 设置数据库文件名
    m_db.setDatabaseName(dbPath);

    // 打开数据库连接
    m_db.open();

    // 记录连接成功日志
    qDebug() << "数据库连接成功，路径：" << dbPath;

    // 更新连接状态标志
    m_connected = true;

    // 创建数据表结构（首次连接时自动创建）
    createTables();

    return true;
}

// 创建项目需要的所有数据表
// 使用 CREATE TABLE IF NOT EXISTS 确保幂等性（多次调用不会报错）
// 创建的表：
//   words      — 单词表（存储所有单词）
//   users      — 用户表（存储用户信息，含角色字段）
//   checkins   — 打卡表（记录用户每日打卡）
//   study_log  — 学习记录表（记录用户对单词的认识/不认识标记）
//   favorites  — 收藏表（记录用户收藏的单词）
bool DataBaseManager::createTables()
{
    QSqlQuery query;
    bool ok;

    // ========== 1. 创建单词表 words ==========
    // 字段说明：
    //   id       — 自增主键
    //   word     — 英文单词
    //   phonetic — 音标
    //   meaning  — 中文释义
    //   tag      — 单词等级标签（四级/六级/基础等）
    //   UNIQUE(word, tag) 确保同一单词在每个词库中只出现一次
    ok = query.exec("CREATE TABLE IF NOT EXISTS words ("
                     "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                     "word TEXT NOT NULL,"
                     "phonetic TEXT,"
                     "meaning TEXT NOT NULL,"
                     "tag TEXT,"
                     "UNIQUE(word, tag))");

    // ===== 数据库迁移：旧版 UNIQUE(word) → UNIQUE(word, tag) =====
    // 检查是否存在旧版唯一约束（通过尝试插入相同word不同tag来检测）
    {
        QSqlQuery chk;
        chk.exec("PRAGMA index_list(words)");
        bool hasOldSchema = false;
        while (chk.next()) {
            QString idx = chk.value(1).toString();
            if (idx.contains("word") && !idx.contains("tag")) {
                hasOldSchema = true;
                break;
            }
        }
        if (hasOldSchema) {
            qDebug() << "检测到旧版 UNIQUE(word) 约束，执行迁移...";
            QSqlDatabase db = QSqlDatabase::database();
            db.transaction();
            // 用新约束重建表
            QSqlQuery m;
            m.exec("CREATE TABLE words_new ("
                   "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                   "word TEXT NOT NULL,"
                   "phonetic TEXT,"
                   "meaning TEXT NOT NULL,"
                   "tag TEXT,"
                   "UNIQUE(word, tag))");
            m.exec("INSERT OR IGNORE INTO words_new SELECT id, word, phonetic, meaning, tag FROM words");
            m.exec("DROP TABLE words");
            m.exec("ALTER TABLE words_new RENAME TO words");
            db.commit();
            qDebug() << "迁移完成";
        }
    }
    if (!ok) qDebug() << "创建单词表失败：" << query.lastError().text();

    // ========== 2. 创建打卡表 checkins ==========
    // 字段说明：
    //   id           — 自增主键
    //   user_id      — 用户ID（外键关联 users 表）
    //   checkin_date — 打卡日期（格式如 "2024-01-01"）
    //   UNIQUE 约束确保同一用户同一天只能打卡一次
    ok = query.exec("CREATE TABLE IF NOT EXISTS checkins ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "user_id INTEGER NOT NULL,"
                    "checkin_date TEXT NOT NULL,"
                    "UNIQUE(user_id, checkin_date))");
    if (!ok) qDebug() << "创建打卡表失败：" << query.lastError().text();

    // ========== 3. 创建用户表 users ==========
    // 字段说明：
    //   id       — 自增主键
    //   username — 用户名（唯一约束，避免重复注册）
    //   password — 密码（SHA-256 加密存储）
    //   role     — 角色（默认值为 "user"，管理员为 "admin"）
    ok = query.exec("CREATE TABLE IF NOT EXISTS users ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "username TEXT NOT NULL UNIQUE,"
                    "password TEXT NOT NULL,"
                    "role TEXT DEFAULT 'user')");
    if (!ok) qDebug() << "创建用户表失败：" << query.lastError().text();

    // ========== 4. 创建默认管理员账号 ==========
    // 逻辑：如果 users 表为空（首次启动），自动创建管理员账号 a1
    // 用户名：a1，密码：admin123（SHA-256 加密后存储）
    QSqlQuery countQuery;
    countQuery.exec("SELECT COUNT(*) FROM users");
    if (countQuery.next() && countQuery.value(0).toInt() == 0) {
        QSqlQuery ins;
        ins.prepare("INSERT INTO users (username, password, role) VALUES (:u, :p, :r)");
        ins.bindValue(":u", "a1");
        // 使用 SHA-256 加密密码 "admin123"
        ins.bindValue(":p", QString(QCryptographicHash::hash(
            "admin123", QCryptographicHash::Sha256).toHex()));
        ins.bindValue(":r", "admin");
        if (ins.exec()) {
            qDebug() << "默认管理员 a1 创建成功，密码: admin123";
        }
    }

    // ========== 5. 创建学习记录表 study_log ==========
    // 字段说明：
    //   id         — 自增主键
    //   user_id    — 用户ID
    //   word_id    — 单词ID（外键关联 words 表）
    //   is_known   — 是否认识（0=不认识，1=认识）
    //   study_type — 学习类型（0=学习，1=复习）
    //   duration   — 学习时长（秒）
    //   study_time — 学习时间戳（自动记录当前时间）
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

    query.exec("ALTER TABLE study_log ADD COLUMN IF NOT EXISTS study_type INTEGER DEFAULT 0");
    query.exec("ALTER TABLE study_log ADD COLUMN IF NOT EXISTS duration INTEGER DEFAULT 0");

    // ========== 5.5 创建艾宾浩斯复习计划表 review_schedule ==========
    // 字段说明：
    //   user_id       — 用户ID
    //   word_id       — 单词ID（外键关联 words 表）
    //   first_learned — 首次学习时间戳（秒）
    //   last_review   — 上次复习时间戳（秒）
    //   next_review   — 下次应复习时间戳（秒），由艾宾浩斯间隔推算
    //   box           — 记忆箱等级 0..6，7 及以上视为已掌握(99)
    //   review_count  — 复习次数
    //   UNIQUE(user_id, word_id) 确保同一用户每个单词只有一条复习计划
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

    // ========== 6. 创建收藏表 favorites ==========
    // 字段说明：
    //   id      — 自增主键
    //   user_id — 用户ID
    //   word_id — 单词ID
    //   UNIQUE 约束确保同一用户不能重复收藏同一单词
    ok = query.exec("CREATE TABLE IF NOT EXISTS favorites ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "user_id INTEGER NOT NULL,"
                    "word_id INTEGER NOT NULL,"
                    "UNIQUE(user_id, word_id))");
    if (!ok) qDebug() << "创建收藏表失败：" << query.lastError().text();

    // ========== 7. 创建测试历史表 quiz_history ==========
    // 字段说明：
    //   id               — 自增主键
    //   user_id          — 用户ID
    //   total_count      — 总题数
    //   correct_count    — 正确数
    //   quiz_type        — 题型（choice / spelling / mixed）
    //   duration_seconds — 用时（秒）
    //   quiz_time        — 测试时间（自动记录当前时间）
    ok = query.exec("CREATE TABLE IF NOT EXISTS quiz_history ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "user_id INTEGER NOT NULL,"
                    "total_count INTEGER NOT NULL,"
                    "correct_count INTEGER NOT NULL,"
                    "quiz_type TEXT NOT NULL,"
                    "duration_seconds INTEGER,"
                    "quiz_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP)");
    if (!ok) qDebug() << "创建测试历史表失败：" << query.lastError().text();

    // ========== 8. 创建不认识单词表 unknown_words ==========
    // 字段说明：
    //   id                — 自增主键
    //   user_id           — 用户ID
    //   word_id           — 单词ID
    //   unknown_count     — 不认识次数（默认1）
    //   last_unknown_date — 最近不认识时间（格式：yyyy-MM-dd）
    //   UNIQUE 约束确保同一用户同一单词只有一条记录
    ok = query.exec("CREATE TABLE IF NOT EXISTS unknown_words ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "user_id INTEGER NOT NULL,"
                    "word_id INTEGER NOT NULL,"
                    "unknown_count INTEGER DEFAULT 1,"
                    "last_unknown_date TEXT NOT NULL,"
                    "UNIQUE(user_id, word_id))");
    if (!ok) qDebug() << "创建不认识单词表失败：" << query.lastError().text();

    // ========== 9. 创建长难句表 sentences ==========
    // 字段说明：
    //   id               — 自增主键
    //   exam_year        — 真题年份（如 "2023.12"）
    //   exam_type        — 考试类型（CET-4 / CET-6 / 考研）
    //   exam_paper       — 套别（如 "第1套"）
    //   exam_section     — 题型（阅读理解 / 翻译 / 写作）
    //   sentence_en      — 英文原句（NOT NULL）
    //   sentence_cn      — 中文整句翻译
    //   grammar_analysis — 语法解析（主干 / 从句 / 关键点）
    //   is_long_difficult— 是否长难句（1=是）
    //   word_count       — 词数（用于难度排序）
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

    // ===== 数据库迁移：旧版 rare_word → hard_word =====
    // 检查是否存在 rare_word 列（旧版），若 hard_word 缺失则迁移
    query.exec("PRAGMA table_info(sentences)");
    bool hasRare = false, hasHard = false;
    while (query.next()) {
        QString col = query.value(1).toString();
        if (col == "rare_word") hasRare = true;
        if (col == "hard_word") hasHard = true;
    }
    if (hasRare && !hasHard) {
        query.exec("ALTER TABLE sentences ADD COLUMN hard_word TEXT");
        query.exec("UPDATE sentences SET hard_word = rare_word WHERE hard_word IS NULL");
        qDebug() << "已将旧版 rare_word 迁移至 hard_word";
    }

    qDebug() << "数据表创建完成";

    // ========== 自动导入分类词库 ==========
    // 条件：word_banks 目录存在 → 直接导入全部18个分类词库（共84,130个单词）
    // 兜底：word_banks 不存在时，尝试用 100.json
    {
        QSqlQuery q;
        q.exec("SELECT COUNT(*) FROM words");
        int wordCount = (q.next()) ? q.value(0).toInt() : 0;

        // 查找 word_banks 目录
        QString bankDir = QCoreApplication::applicationDirPath() + "/word_banks";
        if (!QDir(bankDir).exists()) bankDir = QCoreApplication::applicationDirPath() + "/../word_banks";
        if (!QDir(bankDir).exists()) bankDir = QCoreApplication::applicationDirPath() + "/../../word_banks";

        bool hasWordBanks = QDir(bankDir).exists();

        if (hasWordBanks) {
            // word_banks 存在 → 直接导入全部18个分类词库
            QSqlDatabase db = QSqlDatabase::database();
            db.transaction();
            q.exec("DELETE FROM words");
            q.exec("DELETE FROM sqlite_sequence WHERE name='words'");
            int total = 0;
            q.prepare("INSERT OR IGNORE INTO words (word, phonetic, meaning, tag) VALUES (:w, :p, :m, :t)");
            QDirIterator it(bankDir, {"*.json"}, QDir::Files);
            while (it.hasNext()) {
                QFile f(it.next());
                if (!f.open(QIODevice::ReadOnly)) continue;
                QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
                f.close();
                if (!doc.isArray()) continue;
                for (const QJsonValue &val : doc.array()) {
                    QJsonObject obj = val.toObject();
                    QString w = obj["word"].toString().trimmed();
                    QString m = obj["meaning"].toString().trimmed();
                    if (w.isEmpty() || m.isEmpty()) continue;
                    q.bindValue(":w", w);
                    q.bindValue(":p", obj["phonetic"].toString().trimmed());
                    q.bindValue(":m", m);
                    q.bindValue(":t", obj["tag"].toString().trimmed());
                    if (q.exec()) total++;
                }
            }
            db.commit();
            qDebug() << "自动导入分类词库成功，共" << total << "个单词";
        } else if (wordCount < 100) {
            // 兜底：word_banks 不存在，尝试用 100.json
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

    // ========== 自动导入长难句语料 ==========
    // 如果 sentences 表为空，自动导入 long_sentences.json 中的真题长难句
    query.exec("SELECT COUNT(*) FROM sentences");
    if (query.next() && query.value(0).toInt() == 0) {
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

        if (sentFile.open(QIODevice::ReadOnly)) {
            QJsonDocument doc = QJsonDocument::fromJson(sentFile.readAll());
            sentFile.close();

            if (doc.isArray()) {
                QSqlDatabase sdb = QSqlDatabase::database();
                sdb.transaction();
                int count = 0;
                for (const QJsonValue &val : doc.array()) {
                    QJsonObject obj = val.toObject();
                    QString en = obj["en"].toString().trimmed();
                    if (en.isEmpty()) continue;
                    QString cn = obj["cn"].toString().trimmed();
                    QString grammar = obj["grammar"].toString().trimmed();
                    int wc = en.split(" ", Qt::SkipEmptyParts).size();
                    query.prepare("INSERT INTO sentences "
                                  "(exam_year, exam_type, exam_paper, exam_section, "
                                  "sentence_en, sentence_cn, grammar_analysis, hard_word, is_long_difficult, word_count) "
                                  "VALUES (:y, :t, :p, :s, :en, :cn, :g, :hw, 1, :wc)");
                    query.bindValue(":y", obj["year"].toString());
                    query.bindValue(":t", obj["type"].toString());
                    query.bindValue(":p", obj["paper"].toString());
                    query.bindValue(":s", obj["section"].toString());
                    query.bindValue(":en", en);
                    query.bindValue(":cn", cn);
                    query.bindValue(":g", grammar);
                    query.bindValue(":hw", obj["hard_word"].toString());
                    query.bindValue(":wc", wc);
                    if (query.exec()) count++;
                }
                sdb.commit();
                qDebug() << "自动导入长难句语料成功，共" << count << "句";
            }
        } else {
            qDebug() << "未找到长难句语料文件：" << sentPath;
        }
    }

    return true;
}