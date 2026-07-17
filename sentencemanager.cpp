// ================================================================================
// 文件功能概述：
//   SentenceManager 实现文件 — 长难句数据查询
//   所属模块：业务逻辑层
//   核心技术：
//     - QSqlQuery 参数化查询
//     - 静态辅助函数 fromQuery 统一映射，避免每处手动映射的代码重复
// ================================================================================

#include "sentencemanager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>

// ================================================================================
// 静态辅助函数 — 将一条 SQL 查询结果映射为 Sentence 结构体
// ================================================================================
// 【功能】从当前 QSqlQuery 行读取所有列并构造 Sentence 对象
// 【参数】q — 已执行且定位到有效行的 QSqlQuery 引用（调用方保证 next() 已调用）
// 【返回值】填充好字段的 Sentence 对象
// 【设计】
//   将此映射逻辑抽取为静态函数的意义：
//   1. 消除代码重复 — getAllSentences/getByType/getById 都需要相同的映射逻辑
//   2. 维护方便 — 如果 Sentence 结构体增删字段，只需修改这一处
//   3. 列名引用 — 使用 q.value("column_name") 而非 q.value(N)，增加代码可读性
//   （虽然按索引访问略快于按名称，但查询结果通常只有几十到几百条，性能差异可忽略）
static Sentence fromQuery(const QSqlQuery &q)
{
    Sentence s;
    s.id = q.value("id").toInt();
    s.examYear = q.value("exam_year").toString();
    s.examType = q.value("exam_type").toString();
    s.examPaper = q.value("exam_paper").toString();
    s.examSection = q.value("exam_section").toString();
    s.en = q.value("sentence_en").toString();
    s.cn = q.value("sentence_cn").toString();
    s.grammar = q.value("grammar_analysis").toString();
    s.hardWord = q.value("hard_word").toString();
    // is_long_difficult 是 INTEGER 类型（0/1），转为 bool
    s.isLongDifficult = q.value("is_long_difficult").toInt() != 0;
    s.wordCount = q.value("word_count").toInt();
    return s;
}

// ================================================================================
// 查询全部长难句
// ================================================================================

// 【功能】获取全部长难句
// 【参数】无
// 【返回值】所有长难句列表
// 【排序逻辑】ORDER BY word_count DESC, exam_year DESC：
//   - word_count DESC：词数多的优先（长句更有学习价值，先展示）
//   - exam_year DESC：年份新的优先（当代真题更具参考价值）
QVector<Sentence> SentenceManager::getAllSentences()
{
    QVector<Sentence> res;
    QSqlQuery q("SELECT id, exam_year, exam_type, exam_paper, exam_section, "
                "sentence_en, sentence_cn, grammar_analysis, hard_word, is_long_difficult, word_count "
                "FROM sentences ORDER BY word_count DESC, exam_year DESC");
    while (q.next()) {
        res.append(fromQuery(q));
    }
    return res;
}

// ================================================================================
// 按考试类型过滤
// ================================================================================

// 【功能】根据考试类型获取长难句
// 【参数】type — 考试类型代码（如 "CET-4"、"CET-6"、"考研"）
// 【返回值】指定类型的长难句列表，为空则返回空列表
// 【核心逻辑】WHERE exam_type = :t，排序策略与 getAllSentences 一致
QVector<Sentence> SentenceManager::getByType(const QString &type)
{
    QVector<Sentence> res;
    QSqlQuery q;
    q.prepare("SELECT id, exam_year, exam_type, exam_paper, exam_section, "
              "sentence_en, sentence_cn, grammar_analysis, hard_word, is_long_difficult, word_count "
              "FROM sentences WHERE exam_type = :t ORDER BY word_count DESC, exam_year DESC");
    q.bindValue(":t", type);
    if (q.exec()) {
        while (q.next()) res.append(fromQuery(q));
    } else {
        qDebug() << "查询长难句失败：" << q.lastError().text();
    }
    return res;
}

// ================================================================================
// 按 ID 精确查询
// ================================================================================

// 【功能】根据 ID 查询单条长难句
// 【参数】id — 长难句的主键 ID
// 【返回值】找到返回对应 Sentence，未找到返回默认构造的 Sentence（id=0, en 为空）
// 【核心逻辑】主键查询，最快路径（B-Tree 索引，O(log n)）
// 【返回默认值的意义】调用方可通过检查 s.id == 0 或 s.en.isEmpty() 判断是否找到
Sentence SentenceManager::getById(int id)
{
    QSqlQuery q;
    q.prepare("SELECT id, exam_year, exam_type, exam_paper, exam_section, "
              "sentence_en, sentence_cn, grammar_analysis, hard_word, is_long_difficult, word_count "
              "FROM sentences WHERE id = :id");
    q.bindValue(":id", id);
    if (q.exec() && q.next()) {
        return fromQuery(q);
    }
    // 未找到：返回默认构造的 Sentence（id=0 表示无效）
    return Sentence();
}

// ================================================================================
// 统计
// ================================================================================

// 【功能】获取长难句总数
// 【参数】无
// 【返回值】sentences 表中的记录总数
int SentenceManager::getCount()
{
    QSqlQuery q("SELECT COUNT(*) FROM sentences");
    if (q.next()) return q.value(0).toInt();
    return 0;
}
