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
    //   study_time — 学习时间戳（自动记录当前时间）
    ok = query.exec("CREATE TABLE IF NOT EXISTS study_log ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "user_id INTEGER NOT NULL,"
                    "word_id INTEGER NOT NULL,"
                    "is_known INTEGER NOT NULL,"
                    "study_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP,"
                    "FOREIGN KEY(word_id) REFERENCES words(id))");
    if (!ok) qDebug() << "创建学习记录表失败：" << query.lastError().text();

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

    return true;
}