#include "sentencemanager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>

// 将一条 SELECT 结果映射为 Sentence 结构体
// 列顺序必须与下方各查询的 SELECT 字段保持一致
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
    s.rareWord = q.value("rare_word").toString();
    s.isLongDifficult = q.value("is_long_difficult").toInt() != 0;
    s.wordCount = q.value("word_count").toInt();
    return s;
}

QVector<Sentence> SentenceManager::getAllSentences()
{
    QVector<Sentence> res;
    QSqlQuery q("SELECT id, exam_year, exam_type, exam_paper, exam_section, "
                "sentence_en, sentence_cn, grammar_analysis, rare_word, is_long_difficult, word_count "
                "FROM sentences ORDER BY word_count DESC, exam_year DESC");
    while (q.next()) {
        res.append(fromQuery(q));
    }
    return res;
}

QVector<Sentence> SentenceManager::getByType(const QString &type)
{
    QVector<Sentence> res;
    QSqlQuery q;
    q.prepare("SELECT id, exam_year, exam_type, exam_paper, exam_section, "
              "sentence_en, sentence_cn, grammar_analysis, rare_word, is_long_difficult, word_count "
              "FROM sentences WHERE exam_type = :t ORDER BY word_count DESC, exam_year DESC");
    q.bindValue(":t", type);
    if (q.exec()) {
        while (q.next()) res.append(fromQuery(q));
    } else {
        qDebug() << "查询长难句失败：" << q.lastError().text();
    }
    return res;
}

Sentence SentenceManager::getById(int id)
{
    QSqlQuery q;
    q.prepare("SELECT id, exam_year, exam_type, exam_paper, exam_section, "
              "sentence_en, sentence_cn, grammar_analysis, rare_word, is_long_difficult, word_count "
              "FROM sentences WHERE id = :id");
    q.bindValue(":id", id);
    if (q.exec() && q.next()) {
        return fromQuery(q);
    }
    return Sentence(); // 未找到返回默认（id=0）
}

int SentenceManager::getCount()
{
    QSqlQuery q("SELECT COUNT(*) FROM sentences");
    if (q.next()) return q.value(0).toInt();
    return 0;
}
