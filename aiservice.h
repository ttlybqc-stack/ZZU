#ifndef AISERVICE_H
#define AISERVICE_H

#include <QObject>
#include <QNetworkAccessManager>

// AIService 类 — AI 例句生成服务
// 功能：
//   1. 与 DeepSeek API 通信，发送 HTTP 请求
//   2. 根据单词和释义生成英文例句和中文翻译
//   3. 异步处理网络请求，通过信号通知结果
// 设计模式：
//   - 职责分离：MainWindow 负责界面显示，AIService 负责网络通信和 AI 请求
//   - 异步通信：使用 QNetworkAccessManager 异步发送请求，不阻塞 UI
class AIService : public QObject
{
    Q_OBJECT

public:
    // 构造函数
    // 参数：parent — 父对象指针
    // 行为：创建 QNetworkAccessManager 用于发送 HTTP 请求
    explicit AIService(QObject *parent = nullptr);

    // 生成 AI 例句
    // 参数：
    //   word          — 英文单词
    //   meaning       — 中文释义
    //   apiKeyFromUi  — 用户在主页面输入的 API Key（可选，为空时读取环境变量）
    // 行为：
    //   1. 优先使用传入的 API Key，否则读取环境变量
    //   2. 构建 HTTP POST 请求发送到 DeepSeek API
    //   3. 异步等待响应，通过信号返回结果
    void generateExample(const QString &word, const QString &meaning, const QString &apiKeyFromUi = QString());

    // 生成 AI 语法测试题
    // 参数：
    //   word          — 英文单词
    //   meaning       — 中文释义
    //   apiKeyFromUi  — 用户在主页面输入的 API Key（可选，为空时读取环境变量）
    // 行为：
    //   1. 优先使用传入的 API Key，否则读取环境变量
    //   2. 构建 JSON 模式提示词，要求 AI 出一道考察语法用法的选择题
    //   3. 异步等待响应，通过 quizReady 信号返回结构化结果
    void generateQuiz(const QString &word, const QString &meaning, const QString &apiKeyFromUi = QString());

signals:
    // AI 成功返回例句时发出
    // 参数：example — AI 生成的例句文本（包含英文例句和中文翻译）
    void exampleReady(const QString &example);

    // AI 成功返回语法测试题时发出
    // 参数：
    //   question     — 题干（含 ___ 空格）
    //   options      — 四个选项（A/B/C/D）
    //   answerIndex  — 正确选项下标（0-3）
    //   explanation  — 解析（为什么正确、常见错误是什么）
    //   example      — 该词的正确例句（含中文翻译）
    void quizReady(const QString &question, const QStringList &options, int answerIndex,
                   const QString &explanation, const QString &example);

    // AI 请求失败时发出
    // 参数：message — 错误信息（网络错误、API 错误、解析错误等）
    void errorOccurred(const QString &message);

private:
    // 构建 AI 提示词（Prompt）
    // 参数：
    //   word    — 英文单词
    //   meaning — 中文释义
    // 返回：构建好的提示词字符串
    QString buildPrompt(const QString &word, const QString &meaning) const;

    // 构建语法测试题提示词（Prompt）
    // 参数：
    //   word    — 英文单词
    //   meaning — 中文释义
    // 返回：构建好的提示词字符串（要求 AI 以严格 JSON 返回）
    QString buildQuizPrompt(const QString &word, const QString &meaning) const;

    // 解析 DeepSeek API 返回的 JSON 数据
    // 参数：data — API 返回的原始数据
    // 行为：
    //   1. 解析 JSON 格式
    //   2. 提取 choices[0].message.content 中的例句内容
    //   3. 通过信号返回结果或错误
    void parseResponse(const QByteArray &data);

    // 解析语法测试题请求返回的 JSON 数据
    // 参数：data — API 返回的原始数据
    // 行为：
    //   1. 解析外层 JSON，提取 choices[0].message.content
    //   2. 再次解析 content 中的严格 JSON（题干/选项/答案/解析/例句）
    //   3. 通过 quizReady 信号返回，或 errorOccurred 报错
    void parseQuizResponse(const QByteArray &data);

    // QNetworkAccessManager — Qt 网络请求管理器
    // 负责发送 HTTP 请求和接收响应，支持异步操作
    QNetworkAccessManager *m_manager;
};

#endif // AISERVICE_H