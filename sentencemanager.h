#ifndef SENTENCEMANAGER_H
#define SENTENCEMANAGER_H

#include <QVector>
#include <QString>
#include "databasemanager.h"

// Sentence 结构体 — 表示数据库 sentences 表中的一条长难句记录
struct Sentence {
    int id = 0;                  // 自增主键
    QString examYear;            // 真题年份（如 "2023.12"）
    QString examType;            // 考试类型（CET-4 / CET-6 / 考研）
    QString examPaper;           // 套别（如 "第1套"）
    QString examSection;         // 题型（阅读理解 / 翻译 / 写作）
    QString en;                  // 英文原句
    QString cn;                  // 中文整句翻译
    QString grammar;             // 语法解析（主干 / 从句 / 关键点）
    QString rareWord;            // 句子中最生僻的单词（含简要中文释义）
    bool isLongDifficult = true; // 是否长难句
    int wordCount = 0;           // 词数（用于难度排序）
};

// SentenceManager 类 — 长难句数据访问类
// 职责：
//   1. 长难句的查询与过滤
//   2. 按词数 / 年份排序
// 注意：不管理数据库连接，通过 DataBaseManager::getInstance() 获取全局连接
class SentenceManager
{
public:
    SentenceManager() = default;

    // 获取全部长难句（默认按词数降序，词数相同按年份降序）
    QVector<Sentence> getAllSentences();

    // 根据考试类型过滤（如 "CET-6"），仍按词数降序
    QVector<Sentence> getByType(const QString &type);

    // 根据 ID 查询单句；未找到返回默认 Sentence（id=0）
    Sentence getById(int id);

    // 长难句总数
    int getCount();
};

#endif // SENTENCEMANAGER_H
