#ifndef USERMANAGER_H
#define USERMANAGER_H

#include <QString>
#include <QMap>
#include "databasemanager.h"

// UserManager 类 — 用户管理类
// 职责：
//   1. 用户注册与登录（含密码 SHA-256 加密）
//   2. 管理员重置用户密码
//   3. 用户学习记录管理（标记单词认识/不认识）
//   4. 用户收藏功能管理（收藏/取消收藏单词）
// 注意：不管理数据库连接，通过 DataBaseManager::getInstance() 获取全局连接
class UserManager
{
public:
    // 默认构造函数
    UserManager() = default;

    // ========== 用户注册与登录 ==========

    // 用户注册
    // 参数：
    //   username — 用户名
    //   password — 密码（明文，内部会进行 SHA-256 加密）
    // 返回值：true 表示注册成功，false 表示失败（如用户名已存在）
    bool registerUser(const QString &username, const QString &password);

    // 用户登录
    // 参数：
    //   username — 用户名
    //   password — 密码（明文，内部会进行 SHA-256 加密后比对）
    //   user     — 输出参数，存储登录成功后的用户信息（含角色）
    // 返回值：true 表示登录成功，false 表示失败（用户名或密码错误）
    bool loginUser(const QString &username, const QString &password, User &user);

    // ========== 管理员功能 ==========

    // 管理员重置用户密码
    // 参数：
    //   username    — 要重置密码的用户名
    //   newPassword — 新密码（明文，内部会进行 SHA-256 加密）
    // 返回值：true 表示重置成功，false 表示失败（如用户不存在）
    bool resetPassword(const QString &username, const QString &newPassword);

    // ========== 学习记录 ==========

    // 添加学习记录（标记单词认识/不认识）
    // 参数：
    //   userId     — 用户 ID
    //   wordId     — 单词 ID
    //   isKnown    — 是否认识（true=认识，false=不认识）
    //   studyType  — 学习类型（0=学习，1=复习，默认0）
    //   duration   — 学习时长（秒，默认0）
    // 返回值：true 表示记录成功，false 表示失败
    bool addStudyLog(int userId, int wordId, bool isKnown, int studyType = 0, int duration = 0);

    // 获取用户总学习单词数
    // 参数：userId — 用户 ID
    // 返回值：用户学习过的单词总数（含重复标记）
    int getStudyCount(int userId);

    // 获取用户已掌握单词数
    // 参数：userId — 用户 ID
    // 返回值：用户标记为"认识"的单词数量
    int getKnownCount(int userId);

    // 判断单词是否被标记为"认识"
    // 参数：
    //   userId — 用户 ID
    //   wordId — 单词 ID
    // 返回值：true 表示已标记认识
    bool isWordKnown(int userId, int wordId);

    // 判断单词是否被标记为"不认识"
    // 参数：
    //   userId — 用户 ID
    //   wordId — 单词 ID
    // 返回值：true 表示已标记不认识
    bool isWordUnknown(int userId, int wordId);

    // 获取最近N天每天的学习和复习数量
    // 参数：
    //   userId    — 用户 ID
    //   days      — 天数（如7表示最近7天）
    //   studyType — 学习类型（0=学习，1=复习，-1=全部）
    // 返回值：QMap<日期字符串, 数量>，日期格式为"MM-dd"
    QMap<QString, int> getDailyStudyCount(int userId, int days, int studyType = -1);

    // 获取最近N天每天的学习时长（秒）
    // 参数：
    //   userId — 用户 ID
    //   days   — 天数（如7表示最近7天）
    // 返回值：QMap<日期字符串, 时长（秒）>，日期格式为"MM-dd"
    QMap<QString, int> getDailyStudyDuration(int userId, int days);

    // ========== 收藏功能 ==========

    // 添加收藏
    // 参数：
    //   userId — 用户 ID
    //   wordId — 单词 ID
    // 返回值：true 表示收藏成功，false 表示失败（如已收藏）
    bool addFavorite(int userId, int wordId);

    // 取消收藏
    // 参数：
    //   userId — 用户 ID
    //   wordId — 单词 ID
    // 返回值：true 表示取消成功，false 表示失败（如未收藏）
    bool removeFavorite(int userId, int wordId);

    // 判断单词是否已收藏
    // 参数：
    //   userId — 用户 ID
    //   wordId — 单词 ID
    // 返回值：true 表示已收藏，false 表示未收藏
    bool isFavorite(int userId, int wordId);

    // 获取用户收藏的所有单词
    // 参数：userId — 用户 ID
    // 返回值：用户收藏的单词列表（用于生词本显示和导出）
    QVector<Word> getFavoriteWords(int userId);

    // ========== 复习巩固 ==========

    // UnknownWord 结构体 — 表示不认识单词记录
    struct UnknownWord {
        int id;                 // 单词 ID
        QString word;           // 英文单词
        QString phonetic;       // 音标
        QString meaning;        // 中文释义
        QString tag;            // 标签
        int unknownCount;       // 不认识次数
        QString lastUnknownDate; // 最近不认识时间（格式：yyyy-MM-dd）
    };

    // 添加不认识记录（不存在则插入，存在则递增次数）
    // 参数：
    //   userId — 用户 ID
    //   wordId — 单词 ID
    // 返回值：true 表示成功，false 表示失败
    bool addUnknownRecord(int userId, int wordId);

    // 删除不认识记录（认识后移除）
    // 参数：
    //   userId — 用户 ID
    //   wordId — 单词 ID
    // 返回值：true 表示成功，false 表示失败
    bool removeUnknownRecord(int userId, int wordId);

    // 获取用户不认识的所有单词
    // 参数：userId — 用户 ID
    // 返回值：不认识单词列表（按不认识次数降序排序）
    QVector<UnknownWord> getUnknownWords(int userId);
};

#endif // USERMANAGER_H