// ================================================================================
// 文件功能概述：
//   长难句数据访问模块 — 定义 Sentence 数据结构和管理类，提供长难句查询
//   所属模块：业务逻辑层
//   依赖：DataBaseManager（获取数据库连接）
//   数据来源：应用启动时由 DataBaseManager::createTables() 自动从 long_sentences.json 导入
// ================================================================================

#ifndef SENTENCEMANAGER_H
#define SENTENCEMANAGER_H

#include <QVector>
#include <QString>
#include "databasemanager.h"

// ================================================================================
// Sentence 结构体 — 表示数据库 sentences 表中的一条长难句记录
// 用途：在长难句学习界面展示真题例句，帮助学习者掌握复杂语法结构
// 数据来源：四六级/考研真题中人工标注的长难句，存储在 long_sentences.json
// ================================================================================
struct Sentence {
    int id = 0;                  // 自增主键，由 SQLite 自动分配
    QString examYear;            // 真题年份（如 "2023.12"、"2022.06"），用于按年份筛选
    QString examType;            // 考试类型：CET-4（四级）/ CET-6（六级）/ 考研
    QString examPaper;           // 套别（如 "第1套"、"第2套"），同一场考试有 2-3 套卷子
    QString examSection;         // 题型出处：阅读理解 / 翻译 / 写作 / 完形填空
    QString en;                  // 英文原句（NOT NULL，为核心显示内容）
    QString cn;                  // 中文整句翻译（与 en 对照显示）
    QString grammar;             // 人工标注的语法解析（如"主干 + 定语从句"、"虚拟语气"等）
    QString hardWord;            // 句子中最生僻/最难的关键单词，帮助学习者定位难点
    bool isLongDifficult = true; // 是否长难句（1 = 是，0 = 否），默认全部为长难句
    int wordCount = 0;           // 词数（由程序按空格自动计算），用于难度排序和筛选
};

// ================================================================================
// SentenceManager 类 — 长难句数据访问类
// 设计理念：
//   - 虽然是简单的 CRUD 查询，但独立成类便于后续扩展（如加入收藏、搜索等）
//   - 排序策略：优先按词数从高到低（即"长"句优先），词数相同按年份降序（新题优先）
//   - 不管理数据库连接，通过 DataBaseManager::getInstance() 获取全局连接
// 职责：
//   1. 长难句的查询与过滤（全部 / 按考试类型）
//   2. 按词数和年份排序展示
// ================================================================================
class SentenceManager
{
public:
    // 默认构造函数（无成员变量，无初始化需求）
    SentenceManager() = default;

    // 【功能】获取全部长难句
    // 【参数】无
    // 【返回值】所有长难句列表
    // 【排序】按 word_count 降序 → exam_year 降序（词数多的、年份新的优先显示）
    QVector<Sentence> getAllSentences();

    // 【功能】根据考试类型过滤长难句
    // 【参数】type — 考试类型代码（如 "CET-4"、"CET-6"、"考研"）
    // 【返回值】指定类型的全部长难句，按词数降序排列
    QVector<Sentence> getByType(const QString &type);

    // 【功能】根据 ID 精确查询单条长难句
    // 【参数】id — 长难句 ID（主键）
    // 【返回值】找到返回对应的 Sentence 对象，未找到返回默认构造的 Sentence（id=0）
    Sentence getById(int id);

    // 【功能】获取长难句总数
    // 【参数】无
    // 【返回值】sentences 表中的总记录数
    // 【用途】UI 层显示统计信息（如 "共 456 句"）
    int getCount();
};

#endif // SENTENCEMANAGER_H
