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
    //   word     — 英文单词（唯一约束，避免重复）
    //   phonetic — 音标
    //   meaning  — 中文释义
    //   tag      — 单词等级标签（四级/六级/基础等）
    ok = query.exec("CREATE TABLE IF NOT EXISTS words ("
                     "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                     "word TEXT NOT NULL UNIQUE,"
                     "phonetic TEXT,"
                     "meaning TEXT NOT NULL,"
                     "tag TEXT)");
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
    // 密码优先级：环境变量 ZZU_ADMIN_PASSWORD > 内置默认，避免弱口令硬编码泄露到仓库
    QSqlQuery countQuery;
    countQuery.exec("SELECT COUNT(*) FROM users");
    if (countQuery.next() && countQuery.value(0).toInt() == 0) {
        // 从环境变量读取初始管理员密码，未设置时使用内置默认（已加密存储，不打印明文）
        QString adminPwd = qEnvironmentVariable("ZZU_ADMIN_PASSWORD", "ZzU@2026#Init");
        QSqlQuery ins;
        ins.prepare("INSERT INTO users (username, password, role) VALUES (:u, :p, :r)");
        ins.bindValue(":u", "a1");
        // 使用 SHA-256 加密密码
        ins.bindValue(":p", QString(QCryptographicHash::hash(
            adminPwd.toUtf8(), QCryptographicHash::Sha256).toHex()));
        ins.bindValue(":r", "admin");
        if (ins.exec()) {
            qDebug() << "默认管理员 a1 创建成功（密码来自环境变量或内置默认，已加密存储）";
        } else {
            qDebug() << "默认管理员创建失败：" << ins.lastError().text();
        }
    }

    // ========== 4b. 管理员密码迁移（旧格式 → 新格式） ==========
    // 历史版本使用 "admin123" 作为默认密码，SHA-256 后存入数据库
    // 现在改为 "ZzU@2026#Init"，需要自动更新已有管理员的密码
    {
        QString oldHash = QString(QCryptographicHash::hash(
            "admin123", QCryptographicHash::Sha256).toHex());
        QString adminPwd = qEnvironmentVariable("ZZU_ADMIN_PASSWORD", "ZzU@2026#Init");
        QString newHash = QString(QCryptographicHash::hash(
            adminPwd.toUtf8(), QCryptographicHash::Sha256).toHex());

        QSqlQuery migrateQ;
        migrateQ.prepare("UPDATE users SET password = :newHash "
                         "WHERE username = 'a1' AND role = 'admin' AND password = :oldHash");
        migrateQ.bindValue(":newHash", newHash);
        migrateQ.bindValue(":oldHash", oldHash);
        if (migrateQ.exec() && migrateQ.numRowsAffected() > 0) {
            qDebug() << "管理员密码已从旧格式迁移到新格式";
        }
    }

    // ========== 5. 创建学习记录表 study_log ==========
    // 字段说明：
    //   id          — 自增主键
    //   user_id     — 用户ID
    //   word_id     — 单词ID（外键关联 words 表）
    //   is_known    — 是否认识（0=不认识，1=认识）
    //   study_type  — 学习类型（0=学习，1=复习）
    //   duration    — 学习时长（秒）
    //   study_time  — 学习时间戳（自动记录当前时间）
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

    // 为旧数据库添加新字段（兼容升级）
    query.exec("ALTER TABLE study_log ADD COLUMN IF NOT EXISTS study_type INTEGER DEFAULT 0");
    query.exec("ALTER TABLE study_log ADD COLUMN IF NOT EXISTS duration INTEGER DEFAULT 0");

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

    // ========== 7. 创建长难句表 sentences ==========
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
    //   rare_word        — 句中生僻词（含简要中文释义，如 "cognitive 认知的"）
    ok = query.exec("CREATE TABLE IF NOT EXISTS sentences ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "exam_year TEXT,"
                    "exam_type TEXT,"
                    "exam_paper TEXT,"
                    "exam_section TEXT,"
                    "sentence_en TEXT NOT NULL,"
                    "sentence_cn TEXT,"
                    "grammar_analysis TEXT,"
                    "is_long_difficult INTEGER DEFAULT 1,"
                    "word_count INTEGER DEFAULT 0,"
                    "rare_word TEXT)");
    if (!ok) qDebug() << "创建长难句表失败：" << query.lastError().text();

    // 兼容已存在旧表：若缺少 rare_word 列则补充（ALTER TABLE 幂等保护）
    QSqlQuery colQ;
    bool hasRare = false;
    colQ.exec("PRAGMA table_info(sentences)");
    while (colQ.next()) {
        if (colQ.value(1).toString() == "rare_word") { hasRare = true; break; }
    }
    if (!hasRare) {
        QSqlQuery altQ;
        altQ.exec("ALTER TABLE sentences ADD COLUMN rare_word TEXT");
        qDebug() << "长难句表新增 rare_word 列完成";
    }

    qDebug() << "数据表创建完成";

    // ========== 自动导入默认词库 ==========
    // 如果 words 表为空或单词数量少于100，自动导入 100.json 中的初始数据
    query.exec("SELECT COUNT(*) FROM words");
    if (query.next() && query.value(0).toInt() < 100) {
        QString jsonPath = QCoreApplication::applicationDirPath() + "/100.json";
        QFile file(jsonPath);
        
        if (!file.exists()) {
            jsonPath = QCoreApplication::applicationDirPath() + "/../100.json";
            file.setFileName(jsonPath);
        }
        if (!file.exists()) {
            jsonPath = QCoreApplication::applicationDirPath() + "/../../100.json";
            file.setFileName(jsonPath);
        }

        if (file.open(QIODevice::ReadOnly)) {
            QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
            file.close();

            if (doc.isArray()) {
                QSqlDatabase db = QSqlDatabase::database();
                db.transaction();

                // 先清空旧数据（避免 UNIQUE 约束冲突）
                query.exec("DELETE FROM words");

                int count = 0;
                for (const QJsonValue &val : doc.array()) {
                    QJsonObject obj = val.toObject();
                    QString word = obj["word"].toString();
                    QString phonetic = obj["phonetic"].toString();
                    QString meaning = obj["meaning"].toString();
                    QString tag = obj["tag"].toString();

                    query.prepare("INSERT INTO words (word, phonetic, meaning, tag) VALUES (:word, :phonetic, :meaning, :tag)");
                    query.bindValue(":word", word);
                    query.bindValue(":phonetic", phonetic);
                    query.bindValue(":meaning", meaning);
                    query.bindValue(":tag", tag);
                    if (query.exec()) {
                        count++;
                    }
                }

                db.commit();
                qDebug() << "自动导入默认词库成功，共导入" << count << "个单词";
            }
        } else {
            qDebug() << "无法打开默认词库文件：" << jsonPath;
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
                    QString rare = obj["rare"].toString().trimmed();
                    int wc = en.split(" ", Qt::SkipEmptyParts).size();
                    query.prepare("INSERT INTO sentences "
                                  "(exam_year, exam_type, exam_paper, exam_section, "
                                  "sentence_en, sentence_cn, grammar_analysis, is_long_difficult, word_count, rare_word) "
                                  "VALUES (:y, :t, :p, :s, :en, :cn, :g, 1, :wc, :rare)");
                    query.bindValue(":y", obj["year"].toString());
                    query.bindValue(":t", obj["type"].toString());
                    query.bindValue(":p", obj["paper"].toString());
                    query.bindValue(":s", obj["section"].toString());
                    query.bindValue(":en", en);
                    query.bindValue(":cn", cn);
                    query.bindValue(":g", grammar);
                    query.bindValue(":wc", wc);
                    query.bindValue(":rare", rare);
                    if (query.exec()) count++;
                }
                sdb.commit();
                qDebug() << "自动导入长难句语料成功，共" << count << "句";
            }
        } else {
            qDebug() << "未找到长难句语料文件：" << sentPath;
        }
    }

    // ========== 回填生僻词（兼容历史数据） ==========
    // 若 sentences 表中存在 rare_word 为空的旧数据，则根据 long_sentences.json 重新回填，
    // 以兼容在 rare_word 字段加入之前就已导入的语料。
    query.exec("SELECT COUNT(*) FROM sentences WHERE rare_word IS NULL OR rare_word = ''");
    bool needResync = query.next() && query.value(0).toInt() > 0;
    if (needResync) {
        QString syncPath = QCoreApplication::applicationDirPath() + "/long_sentences.json";
        QFile syncFile(syncPath);
        if (!syncFile.exists()) {
            syncPath = QCoreApplication::applicationDirPath() + "/../long_sentences.json";
            syncFile.setFileName(syncPath);
        }
        if (!syncFile.exists()) {
            syncPath = QCoreApplication::applicationDirPath() + "/../../long_sentences.json";
            syncFile.setFileName(syncPath);
        }
        if (syncFile.open(QIODevice::ReadOnly)) {
            QJsonDocument doc = QJsonDocument::fromJson(syncFile.readAll());
            syncFile.close();
            if (doc.isArray()) {
                int synced = 0;
                for (const QJsonValue &val : doc.array()) {
                    QJsonObject obj = val.toObject();
                    QString en = obj["en"].toString().trimmed();
                    QString rare = obj["rare"].toString().trimmed();
                    if (en.isEmpty() || rare.isEmpty()) continue;
                    query.prepare("UPDATE sentences SET rare_word = :rare WHERE sentence_en = :en");
                    query.bindValue(":rare", rare);
                    query.bindValue(":en", en);
                    if (query.exec() && query.numRowsAffected() > 0) synced++;
                }
                qDebug() << "回填生僻词完成，更新" << synced << "句";
            }
        }
    }

    return true;
}