#include "usermanager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>
#include <QCryptographicHash>
#include <QDate>

// ============================================================================
// ======================== 用户注册与登录 ====================================
// ============================================================================

// 用户注册
// 流程：
//   1. 对密码进行 SHA-256 加密
//   2. 将用户名和加密后的密码插入 users 表
//   注意：用户名唯一约束由数据库保证（users.username 有 UNIQUE 约束）
// 参数：
//   username — 用户名
//   password — 密码（明文）
// 返回值：true 表示注册成功，false 表示失败（如用户名已存在）
bool UserManager::registerUser(const QString &username, const QString &password)
{
    QSqlQuery query;
    query.prepare("INSERT INTO users (username, password) VALUES (:username, :password)");
    query.bindValue(":username", username.trimmed());  // 去除首尾空格
    // 使用 SHA-256 加密密码后存储
    query.bindValue(":password", QString(QCryptographicHash::hash(
        password.toUtf8(), QCryptographicHash::Sha256).toHex()));

    if (!query.exec()) {
        qDebug() << "注册失败：" << query.lastError().text();
        return false;
    }
    return true;
}

// 用户登录
// 流程：
//   1. 对输入密码进行 SHA-256 加密
//   2. 查询 users 表，比对用户名和加密后的密码
//   3. 如果匹配，将用户信息（ID、用户名、角色）填充到 user 对象中
// 参数：
//   username — 用户名
//   password — 密码（明文）
//   user     — 输出参数，存储登录成功后的用户信息
// 返回值：true 表示登录成功，false 表示失败
bool UserManager::loginUser(const QString &username, const QString &password, User &user)
{
    QSqlQuery query;
    // 查询用户信息（含角色字段 role）
    query.prepare("SELECT id, username, password, role FROM users WHERE username = :username AND password = :password");
    query.bindValue(":username", username.trimmed());
    // 使用 SHA-256 加密输入密码后比对
    query.bindValue(":password", QString(QCryptographicHash::hash(
        password.toUtf8(), QCryptographicHash::Sha256).toHex()));

    if (query.exec() && query.next()) {
        // 填充用户信息
        user.id       = query.value(0).toInt();      // 用户 ID
        user.username = query.value(1).toString();    // 用户名
        user.password = query.value(2).toString();    // 加密后的密码（仅用于内部验证，不对外暴露）
        user.role     = query.value(3).toString();    // 用户角色（"admin" 或 "user"）
        return true;
    }
    return false;
}

// ============================================================================
// ======================== 管理员功能 =======================================
// ============================================================================

// 管理员重置用户密码
// 流程：
//   1. 对新密码进行 SHA-256 加密
//   2. 更新 users 表中指定用户的密码字段
//   注意：仅更新密码字段，不影响用户的学习数据、打卡记录、收藏等
// 参数：
//   username    — 要重置密码的用户名
//   newPassword — 新密码（明文）
// 返回值：true 表示重置成功，false 表示失败（如用户不存在）
bool UserManager::resetPassword(const QString &username, const QString &newPassword)
{
    QSqlQuery query;
    query.prepare("UPDATE users SET password = :pwd WHERE username = :uname");
    // 使用 SHA-256 加密新密码
    query.bindValue(":pwd", QString(QCryptographicHash::hash(
        newPassword.toUtf8(), QCryptographicHash::Sha256).toHex()));
    query.bindValue(":uname", username.trimmed());

    if (!query.exec()) {
        qDebug() << "重置密码失败：" << query.lastError().text();
        return false;
    }
    // numRowsAffected() > 0 表示更新成功（即用户存在）
    return query.numRowsAffected() > 0;
}

// ============================================================================
// ======================== 学习记录 ==========================================
// ============================================================================

// 添加学习记录（标记单词认识/不认识）
// 流程：
//   1. 将 isKnown 转换为 0 或 1 存储到数据库
//   2. 在 study_log 表中插入一条学习记录
// 参数：
//   userId  — 用户 ID
//   wordId  — 单词 ID
//   isKnown — 是否认识（true=认识，false=不认识）
// 返回值：true 表示记录成功，false 表示失败
bool UserManager::addStudyLog(int userId, int wordId, bool isKnown, int studyType, int duration)
{
    QSqlQuery query;
    query.prepare("INSERT INTO study_log (user_id, word_id, is_known, study_type, duration) VALUES (:user_id, :word_id, :is_known, :study_type, :duration)");
    query.bindValue(":user_id", userId);
    query.bindValue(":word_id", wordId);
    query.bindValue(":is_known", isKnown ? 1 : 0);
    query.bindValue(":study_type", studyType);
    query.bindValue(":duration", duration);

    if (!query.exec()) {
        qDebug() << "添加学习记录失败：" << query.lastError().text();
        return false;
    }
    return true;
}

// 获取用户总学习单词数
// 查询 study_log 表中用户学习过的不同单词数量
// 参数：userId — 用户 ID
// 返回值：用户学习过的单词总数（去重后）
int UserManager::getStudyCount(int userId)
{
    QSqlQuery query;
    // 使用 DISTINCT word_id 避免同一单词多次标记导致重复计数
    query.prepare("SELECT COUNT(DISTINCT word_id) FROM study_log WHERE user_id = :user_id");
    query.bindValue(":user_id", userId);
    query.exec();

    if (query.next()) return query.value(0).toInt();
    return 0;
}

// 获取用户已掌握单词数
// 查询 study_log 表中用户标记为"认识"的不同单词数量
// 参数：userId — 用户 ID
// 返回值：用户标记为"认识"的单词数量（去重后）
int UserManager::getKnownCount(int userId)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(DISTINCT word_id) FROM study_log WHERE user_id = :user_id AND is_known = 1");
    query.bindValue(":user_id", userId);
    query.exec();

    if (query.next()) return query.value(0).toInt();
    return 0;
}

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

QMap<QString, int> UserManager::getDailyStudyCount(int userId, int days, int studyType)
{
    QMap<QString, int> result;

    QDate today = QDate::currentDate();
    for (int i = days - 1; i >= 0; --i) {
        QDate date = today.addDays(-i);
        QString dateStr = date.toString("MM-dd");
        result[dateStr] = 0;
    }

    QString sql = QString(
        "SELECT DATE(study_time) as study_date, COUNT(DISTINCT word_id) as count "
        "FROM study_log "
        "WHERE user_id = :user_id "
        "AND study_time >= DATE('now', '-%1 days') "
        "%2 "
        "GROUP BY DATE(study_time)")
        .arg(days);

    if (studyType >= 0) {
        sql = sql.arg("AND study_type = " + QString::number(studyType));
    } else {
        sql = sql.arg("");
    }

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
        qDebug() << "查询每日学习数量失败：" << query.lastError().text();
    }

    return result;
}

QMap<QString, int> UserManager::getDailyStudyDuration(int userId, int days)
{
    QMap<QString, int> result;

    QDate today = QDate::currentDate();
    for (int i = days - 1; i >= 0; --i) {
        QDate date = today.addDays(-i);
        QString dateStr = date.toString("MM-dd");
        result[dateStr] = 0;
    }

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

// ============================================================================
// ======================== 收藏功能 ==========================================
// ============================================================================

// 添加收藏
// 使用 INSERT OR IGNORE 确保同一用户不能重复收藏同一单词
// 参数：
//   userId — 用户 ID
//   wordId — 单词 ID
// 返回值：true 表示收藏成功，false 表示失败（如已收藏或数据库错误）
bool UserManager::addFavorite(int userId, int wordId)
{
    QSqlQuery query;
    // INSERT OR IGNORE：如果已收藏则跳过，不会报错
    query.prepare("INSERT OR IGNORE INTO favorites (user_id, word_id) VALUES (:user_id, :word_id)");
    query.bindValue(":user_id", userId);
    query.bindValue(":word_id", wordId);

    if (!query.exec()) {
        qDebug() << "添加收藏失败：" << query.lastError().text();
        return false;
    }
    return true;
}

// 取消收藏
// 参数：
//   userId — 用户 ID
//   wordId — 单词 ID
// 返回值：true 表示取消成功，false 表示失败（如未收藏）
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
    // numRowsAffected() > 0 表示删除成功（即之前已收藏）
    return query.numRowsAffected() > 0;
}

// 判断单词是否已收藏
// 参数：
//   userId — 用户 ID
//   wordId — 单词 ID
// 返回值：true 表示已收藏，false 表示未收藏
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

// 获取用户收藏的所有单词
// 流程：
//   1. 通过 JOIN 关联 favorites 表和 words 表
//   2. 获取用户收藏的所有单词信息（ID、单词、音标、释义、标签）
//   3. 按单词 ID 排序
// 参数：userId — 用户 ID
// 返回值：用户收藏的单词列表（用于生词本显示和 PDF 导出）
QVector<Word> UserManager::getFavoriteWords(int userId)
{
    QVector<Word> words;
    QSqlQuery query;
    // JOIN 查询：同时获取单词表和收藏表的信息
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

// ============================================================================
// ======================== 复习巩固 ==========================================
// ============================================================================

// 添加不认识记录（不存在则插入，存在则递增次数）
bool UserManager::addUnknownRecord(int userId, int wordId)
{
    QSqlQuery query;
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

// 删除不认识记录（认识后移除）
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

// 获取用户不认识的所有单词
QVector<UserManager::UnknownWord> UserManager::getUnknownWords(int userId)
{
    QVector<UnknownWord> words;
    QSqlQuery query;
    query.prepare(
        "SELECT w.id, w.word, w.phonetic, w.meaning, w.tag, "
        "u.unknown_count, u.last_unknown_date "
        "FROM words w JOIN unknown_words u ON w.id = u.word_id "
        "WHERE u.user_id = :user_id ORDER BY u.unknown_count DESC");
    query.bindValue(":user_id", userId);

    if (query.exec()) {
        while (query.next()) {
            UnknownWord uw;
            uw.id               = query.value(0).toInt();
            uw.word             = query.value(1).toString();
            uw.phonetic         = query.value(2).toString();
            uw.meaning          = query.value(3).toString();
            uw.tag              = query.value(4).toString();
            uw.unknownCount     = query.value(5).toInt();
            uw.lastUnknownDate  = query.value(6).toString();
            words.append(uw);
        }
    } else {
        qDebug() << "查询不认识单词失败：" << query.lastError().text();
    }

    return words;
}