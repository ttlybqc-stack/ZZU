// ================================================================================
// 文件功能概述：
//   用户管理模块 — 提供用户注册登录、密码管理、学习记录、收藏、复习巩固功能
//   所属模块：业务逻辑层
//   依赖：DataBaseManager（获取数据库连接）、User/Word 结构体
//   安全要点：密码使用 SHA-256 哈希存储，绝不存储明文
// ================================================================================

#ifndef USERMANAGER_H
#define USERMANAGER_H

#include <QString>
#include <QMap>
#include "databasemanager.h"

// ================================================================================
// UserManager 类 — 用户管理类（业务逻辑层）
// 设计理念：
//   - 集中管理所有与用户相关的数据库操作，包括登录验证和行为追踪
//   - 不管理数据库连接，通过 DataBaseManager::getInstance() 获取全局连接
//   - 密码安全：使用 SHA-256 单向哈希，数据库不存储明文密码
// 职责：
//   1. 用户注册与登录（含密码 SHA-256 加密验证）
//   2. 管理员重置用户密码
//   3. 用户学习记录管理（标记单词认识/不认识、查询统计）
//   4. 用户收藏功能管理（收藏/取消收藏/查询收藏）
//   5. 不认识单词追踪（记录不认识次数和日期，用于强化复习）
// ================================================================================
class UserManager
{
public:
    // 默认构造函数
    UserManager() = default;

    // ============================================================================
    // 用户注册与登录
    // ============================================================================

    // 【功能】用户注册（创建新账号）
    // 【参数】username — 用户名
    // 【参数】password — 明文密码（内部自动 SHA-256 加密）
    // 【返回值】true = 注册成功，false = 失败（如用户名已存在）
    // 【安全】密码在进入 SQL 之前就已加密，数据库中只存储 64 位十六进制哈希值
    bool registerUser(const QString &username, const QString &password);

    // 【功能】用户登录验证
    // 【参数】username — 用户名
    // 【参数】password — 明文密码（内部 SHA-256 加密后比对）
    // 【参数】user     — 输出参数，登录成功后填充用户信息（ID、用户名、角色等）
    // 【返回值】true = 用户名密码匹配，false = 不匹配
    // 【安全】使用 "SELECT WHERE username = :u AND password = :h" 而非先查再比，
    //        避免把哈希值返回给客户端，减少泄露风险
    bool loginUser(const QString &username, const QString &password, User &user);

    // ============================================================================
    // 管理员功能
    // ============================================================================

    // 【功能】管理员重置用户密码（不验证旧密码）
    // 【参数】username    — 要重置密码的用户名
    // 【参数】newPassword — 新密码（明文，内部自动 SHA-256 加密）
    // 【返回值】true = 重置成功（该用户存在），false = 用户不存在或操作失败
    // 【安全】仅更新 password 字段，不影响用户的其他数据
    bool resetPassword(const QString &username, const QString &newPassword);

    // ============================================================================
    // 学习记录
    // ============================================================================

    // 【功能】添加学习记录（每次标记认识/不认识都记录一条）
    // 【参数】userId    — 用户 ID
    // 【参数】wordId    — 单词 ID
    // 【参数】isKnown   — true = 认识，false = 不认识
    // 【参数】studyType — 学习类型（0 = 学习，1 = 复习，默认 0）
    // 【参数】duration  — 学习时长（秒，默认 0）
    // 【返回值】true = 记录成功
    // 【设计】不限制重复记录，每次标记都留下 trace，方便后续做行为分析
    bool addStudyLog(int userId, int wordId, bool isKnown, int studyType = 0, int duration = 0);

    // 【功能】获取用户总学习单词数（去重计数）
    // 【参数】userId — 用户 ID
    // 【返回值】在 study_log 中出现过的不同单词总数
    int getStudyCount(int userId);

    // 【功能】获取用户已掌握单词数（标记"认识"的去重计数）
    // 【参数】userId — 用户 ID
    // 【返回值】标记为认识的去重单词数
    int getKnownCount(int userId);

    // 【功能】判断单词是否被标记为"认识"
    // 【参数】userId — 用户 ID
    // 【参数】wordId — 单词 ID
    // 【返回值】true = 该用户至少标记过一次"认识"
    bool isWordKnown(int userId, int wordId);

    // 【功能】判断单词是否出现在不认识单词表（unknown_words）中
    // 【参数】userId — 用户 ID
    // 【参数】wordId — 单词 ID
    // 【返回值】true = 存在于 unknown_words 表中
    bool isWordUnknown(int userId, int wordId);

    // 【功能】获取最近 N 天每天的学习和复习单词数量
    // 【参数】userId    — 用户 ID
    // 【参数】days      — 统计天数（如 7 = 最近 7 天）
    // 【参数】studyType — 学习类型过滤（0=学习, 1=复习, -1=全部）
    // 【返回值】QMap<日期 "MM-dd", 单词数量>，日期从旧到新排列
    // 【用途】绘制主页面的学习趋势柱状图
    QMap<QString, int> getDailyStudyCount(int userId, int days, int studyType = -1);

    // 【功能】获取最近 N 天每天的学习时长
    // 【参数】userId — 用户 ID
    // 【参数】days   — 统计天数
    // 【返回值】QMap<日期 "MM-dd", 时长（秒）>，日期从旧到新排列
    // 【用途】绘制学习时长趋势图
    QMap<QString, int> getDailyStudyDuration(int userId, int days);

    // ============================================================================
    // 收藏功能
    // ============================================================================

    // 【功能】收藏单词（添加到生词本）
    // 【参数】userId — 用户 ID
    // 【参数】wordId — 单词 ID
    // 【返回值】true = 收藏成功，false = 已收藏或操作失败
    // 【核心逻辑】使用 INSERT OR IGNORE + UNIQUE(user_id, word_id) 确保不重复收藏
    bool addFavorite(int userId, int wordId);

    // 【功能】取消收藏
    // 【参数】userId — 用户 ID
    // 【参数】wordId — 单词 ID
    // 【返回值】true = 取消成功（之前已收藏），false = 未收藏或操作失败
    bool removeFavorite(int userId, int wordId);

    // 【功能】判断单词是否已收藏
    // 【参数】userId — 用户 ID
    // 【参数】wordId — 单词 ID
    // 【返回值】true = 已收藏
    bool isFavorite(int userId, int wordId);

    // 【功能】获取用户收藏的所有单词（用于生词本展示和 PDF 导出）
    // 【参数】userId — 用户 ID
    // 【返回值】收藏的单词列表（含完整单词信息，通过 JOIN words 表获取）
    QVector<Word> getFavoriteWords(int userId);

    // ============================================================================
    // 复习巩固 — 不认识单词追踪
    // ============================================================================

    // UnknownWord 结构体 — 表示不认识单词的追踪记录
    // 与数据库 unknown_words 表对应，额外 JOIN words 表获取单词基本信息
    struct UnknownWord {
        int id;                 // 单词 ID（来自 words 表）
        QString word;           // 英文单词
        QString phonetic;       // 音标
        QString meaning;        // 中文释义
        QString tag;            // 等级标签
        int unknownCount;       // 累计标记为不认识的次数（用于判断"顽固"程度）
        QString lastUnknownDate; // 最近一次标记不认识的日期（格式：yyyy-MM-dd）
    };

    // 【功能】记录单词为"不认识"（不存在则创建，存在则递增次数）
    // 【参数】userId — 用户 ID
    // 【参数】wordId — 单词 ID
    // 【返回值】true = 记录成功
    // 【核心逻辑】使用 INSERT OR REPLACE + 子查询自增 unknown_count，
    //            同时更新 last_unknown_date 为当前日期
    bool addUnknownRecord(int userId, int wordId);

    // 【功能】删除不认识记录（用户标记认识后清除）
    // 【参数】userId — 用户 ID
    // 【参数】wordId — 单词 ID
    // 【返回值】true = 删除成功（记录存在），false = 记录不存在或操作失败
    bool removeUnknownRecord(int userId, int wordId);

    // 【功能】获取用户不认识的所有单词（按不认识次数降序排列）
    // 【参数】userId — 用户 ID
    // 【返回值】不认识单词列表（更多次的排在前面，方便优先复习）
    // 【核心逻辑】JOIN words 和 unknown_words 表，ORDER BY unknown_count DESC
    QVector<UnknownWord> getUnknownWords(int userId);
};

#endif // USERMANAGER_H
