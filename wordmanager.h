#ifndef WORDMANAGER_H
#define WORDMANAGER_H

#include <QVector>
#include <QString>
#include "databasemanager.h"

// WordManager 类 — 词库管理类
// 职责：
//   1. 单词的增删改查（CRUD）
//   2. 从 JSON/TXT 文件导入词库
//   3. 单词搜索和分页查询
//   4. 用户打卡功能
//   5. 学习统计（今日学习单词数）
// 注意：不管理数据库连接，通过 DataBaseManager::getInstance() 获取全局连接
class WordManager
{
public:
    // 默认构造函数
    WordManager() : m_currentTag(QString()) {}

    // ========== 单词 CRUD 操作 ==========

    // 插入单个单词到数据库
    // 参数：word — 要插入的单词对象
    // 返回值：true 表示插入成功，false 表示失败（如单词已存在）
    bool insertWord(const Word &word);

    // 从 JSON 文件导入单词（追加模式）
    // 参数：filePath — JSON 文件路径
    // 返回值：成功返回导入的单词数量，失败返回 -1
    int importFromJson(const QString &filePath);

    // 从 JSON 文件导入单词（替换模式）
    // 参数：filePath — JSON 文件路径
    // 行为：先清空当前词库，再导入新单词
    // 返回值：成功返回导入的单词数量，失败返回 -1
    int replaceWordsFromJson(const QString &filePath);

    // 从 TXT 文件导入单词（追加模式）
    // 参数：filePath — TXT 文件路径
    // 返回值：成功返回导入的单词数量，失败返回 -1
    int importFromTxt(const QString &filePath);

    // 从 TXT 文件导入单词（替换模式）
    // 参数：filePath — TXT 文件路径
    // 行为：先清空当前词库，再导入新单词
    // 返回值：成功返回导入的单词数量，失败返回 -1
    int replaceWordsFromTxt(const QString &filePath);

    // ========== 搜索功能 ==========

    // 根据关键词搜索单词
    // 参数：keyword — 搜索关键词（匹配单词或释义）
    // 返回值：匹配的单词列表
    QVector<Word> searchWords(const QString &keyword);

    // 获取搜索结果数量
    // 参数：keyword — 搜索关键词
    // 返回值：匹配的单词数量
    int getSearchCount(const QString &keyword);

    // ========== 分页查询 ==========

    // 获取分页单词列表
    // 参数：
    //   offset — 起始偏移量（从 0 开始）
    //   limit  — 每页数量
    // 返回值：当前页的单词列表
    QVector<Word> getWordsPaged(int offset, int limit);

    // 搜索并分页获取单词列表
    // 参数：
    //   keyword — 搜索关键词
    //   offset  — 起始偏移量
    //   limit   — 每页数量
    // 返回值：搜索结果的当前页单词列表
    QVector<Word> searchWordsPaged(const QString &keyword, int offset, int limit);

    // ========== 按标签筛选 ==========

    // 按标签获取分页单词列表
    // 参数：
    //   tag    — 单词等级标签（"基础"/"四级"/"六级"，空字符串表示全部）
    //   offset — 起始偏移量
    //   limit  — 每页数量
    // 返回值：当前页的单词列表
    QVector<Word> getWordsByTag(const QString &tag, int offset, int limit);

    // 按标签统计单词数量
    // 参数：tag — 单词等级标签（空字符串表示全部）
    // 返回值：符合条件的单词数量
    int getWordsByTagCount(const QString &tag);

    // ========== 单词查询 ==========

    // 获取单词总数
    // 返回值：数据库中单词的总数量
    int getWordCount();

    // 获取词库总单词数（别名，用于学习统计页面）
    // 返回值：数据库中单词的总数量
    int getTotalWordCount();

    // 根据 ID 查询单词
    // 参数：
    //   id   — 单词 ID
    //   word — 输出参数，用于存储查询到的单词信息
    // 返回值：true 表示查询成功，false 表示未找到
    bool getWordById(int id, Word &word);

    // 获取所有单词（用于导出）
    // 返回值：数据库中所有单词的列表
    QVector<Word> getAllWords();

    // ========== 打卡功能 ==========

    // 用户今日打卡
    // 参数：userId — 用户 ID
    // 行为：在 checkins 表中记录一条打卡记录（若今日未打卡）
    // 返回值：true 表示打卡成功，false 表示今日已打卡或失败
    bool checkInToday(int userId);

    // 获取用户累计打卡天数
    // 参数：userId — 用户 ID
    // 返回值：用户累计打卡的天数
    int getCheckinCount(int userId);

    // ========== 学习统计 ==========

    // 获取用户今日学习单词数
    // 参数：userId — 用户 ID
    // 返回值：用户今日标记认识/不认识的单词数量
    int getTodayStudyCount(int userId);

    // 获取用户已掌握单词数
    // 参数：userId — 用户 ID
    // 返回值：用户标记为"认识"的单词数量（去重后）
    int getLearnedWordCount(int userId);

    // 获取用户收藏单词数
    // 参数：userId — 用户 ID
    // 返回值：用户收藏的单词数量
    int getFavoriteCount(int userId);

    // ========== 词库分类筛选 ==========

    // 设置当前词库标签（为空表示全部单词）
    void setTag(const QString &tag);
    // 获取当前选中的标签
    QString currentTag() const;
    // 获取所有不同的标签（用于下拉框）
    QStringList getDistinctTags();

    // ========== 测试功能 ==========

    // 从 words 表随机获取 count 个单词
    // 参数：count — 需要获取的单词数量
    // 返回值：随机单词列表（可能少于 count，若词库不足）
    QVector<Word> getRandomWords(int count);

    // 获取用户不认识的单词（study_log 中 is_known=0 的单词）
    // 参数：
    //   userId — 用户 ID
    //   count  — 需要获取的单词数量
    // 返回值：不认识的单词列表
    QVector<Word> getUnknownWords(int userId, int count);

    // 从 words 表随机获取 count 个单词，排除指定 ID 列表
    // 参数：
    //   count      — 需要获取的单词数量
    //   excludeIds — 要排除的单词 ID 列表（如正确答案的 ID）
    // 返回值：随机单词列表
    QVector<Word> getRandomWordsExclude(int count, const QVector<int> &excludeIds);

private:
    QString m_currentTag;  // 当前词库分类标签（空=全部）
};

#endif // WORDMANAGER_H