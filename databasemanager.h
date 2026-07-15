#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QSqlDatabase>
#include <QString>

// Word 结构体 — 表示数据库 words 表中的一条单词记录
// 包含单词的基本信息：ID、英文单词、音标、中文释义、等级标签
struct Word {
    int id;             // 单词唯一标识，自增主键
    QString word;       // 英文单词（如 "apple"）
    QString phonetic;   // 音标（如 "/ˈæpl/"）
    QString meaning;    // 中文释义（如 "苹果"）
    QString tag;        // 单词等级标签（如 "四级"、"基础"、"六级"）
};

// User 结构体 — 表示数据库 users 表中的一条用户记录
// 包含用户的登录信息和角色权限
struct User {
    int id;             // 用户唯一标识，自增主键
    QString username;   // 用户名（登录时使用）
    QString password;   // 密码（SHA-256 加密存储）
    QString role;       // 用户角色："admin"（管理员）或 "user"（普通用户）
};

// DataBaseManager 类 — 数据库连接管理类（单例模式）
// 职责：
//   1. 管理整个应用程序唯一的 SQLite 数据库连接
//   2. 在首次连接时创建所有必要的数据表
//   3. 提供数据库连接状态查询
//   注意：不包含任何业务查询逻辑，业务逻辑分别由 WordManager 和 UserManager 处理
class DataBaseManager
{
public:
    // 获取单例实例（线程安全）
    static DataBaseManager& getInstance();

    // 建立数据库连接，连接成功后自动创建数据表
    // 返回值：true 表示连接成功，false 表示连接失败
    bool connect();

    // 断开数据库连接
    void disconnect();

    // 查询当前数据库连接状态
    // 返回值：true 表示已连接，false 表示未连接
    bool isConnected() const;

private:
    // 私有构造函数，禁止外部实例化（单例模式要求）
    DataBaseManager() = default;

    // 私有析构函数，禁止外部销毁（单例模式要求）
    ~DataBaseManager();

    // 创建数据库表结构（words、users、checkin、favorites、study_log）
    // 仅在首次连接数据库时调用，使用 CREATE TABLE IF NOT EXISTS 保证幂等性
    bool createTables();

    QSqlDatabase m_db;   // SQLite 数据库连接对象
    bool m_connected;    // 连接状态标志：true 表示已连接
};

#endif // DATABASEMANAGER_H