// ================================================================================
// 文件功能概述：
//   AI 服务模块 — 与 DeepSeek 大语言模型 API 通信，提供 AI 例句生成和语法测试题生成
//   所属模块：业务逻辑层（AI 集成子模块）
//   依赖：Qt Network 模块（QNetworkAccessManager）
//   技术栈：DeepSeek Chat API、异步 HTTP 请求、JSON 解析、信号槽机制
// ================================================================================

#ifndef AISERVICE_H
#define AISERVICE_H

#include <QObject>
#include <QNetworkAccessManager>

// ================================================================================
// AIService 类 — AI 例句与测试题生成服务
// 设计理念：
//   - 职责分离：UI 层（MainWindow）负责展示和用户交互，AIService 负责网络通信
//   - 异步通信：使用 QNetworkAccessManager 异步发送 HTTP 请求，不会阻塞 UI 线程
//   - 信号驱动：通过 Qt 信号槽机制将 AI 返回的结果异步通知给 UI 层
//   - 与数据库无关：AIService 不访问任何数据库，只做 HTTP 通信和 JSON 解析
// 功能：
//   1. 与 DeepSeek API 通信发送 HTTP POST 请求（chat/completions 端点）
//   2. 根据单词和释义生成英文例句和中文翻译（自然语言模式）
//   3. 生成语法选择题（JSON 模式，返回结构化数据）
//   4. 异步处理网络响应，通过信号通知 UI 层
// API Key 获取策略：
//   1. 优先级1：用户在主页面手动输入的 API Key
//   2. 优先级2：系统环境变量 DEEPSEEK_API_KEY
//   3. 优先级3（Windows）：注册表中的用户环境变量（解决 Qt Creator 启动时读不到环境变量的问题）
// ================================================================================
class AIService : public QObject
{
    Q_OBJECT  // Qt 元对象宏，使信号槽机制可用

public:
    // 【功能】构造函数
    // 【参数】parent — Qt 父对象指针，用于自动内存管理
    // 【核心逻辑】创建 QNetworkAccessManager 实例，设置为 AIService 的子对象
    //            父对象销毁时自动释放 m_manager，无需手动 delete
    explicit AIService(QObject *parent = nullptr);

    // --------------------------------------------------------------------------
    // 生成 AI 例句（自然语言模式，返回自由格式文本）
    // --------------------------------------------------------------------------

    // 【功能】异步调用 DeepSeek API 生成英文例句
    // 【参数】word         — 要生成例句的英文单词
    // 【参数】meaning      — 该单词的中文释义（用于 AI 更准确理解语境）
    // 【参数】apiKeyFromUi — 用户在 UI 上输入的 API Key（可选，为空则读环境变量）
    // 【行为】
    //   1. 获取有效 API Key（优先传入值 → 环境变量 → 注册表）
    //   2. 构建包含提示词的 HTTP POST 请求发送到 https://api.deepseek.com/v1/chat/completions
    //   3. 不等待结果，立即返回（异步）
    //   4. 收到响应后通过 exampleReady(example) 或 errorOccurred(msg) 信号通知调用方
    void generateExample(const QString &word, const QString &meaning, const QString &apiKeyFromUi = QString());

    // --------------------------------------------------------------------------
    // 生成 AI 语法测试题（JSON 模式，返回结构化 JSON 数据）
    // --------------------------------------------------------------------------

    // 【功能】异步调用 DeepSeek API 生成一道语法选择题
    // 【参数】word         — 要造句的英文单词
    // 【参数】meaning      — 该单词的中文释义
    // 【参数】apiKeyFromUi — 用户在 UI 上输入的 API Key（可选）
    // 【行为】
    //   1. 获取有效 API Key
    //   2. 构建 JSON 模式提示词（要求 AI 以 strict JSON 格式返回题干/选项/答案/解析/例句）
    //   3. response_format = { "type": "json_object" } 确保 DeepSeek 返回合法 JSON
    //   4. 收到响应后通过 quizReady(...) 或 errorOccurred(msg) 信号通知调用方
    void generateQuiz(const QString &word, const QString &meaning, const QString &apiKeyFromUi = QString());

signals:
    // --------------------------------------------------------------------------
    // 信号1：AI 成功返回例句时发出
    // 参数：example — AI 生成的自然语言回答（含英文例句和中文翻译分行）
    // 连接方：MainWindow 中用于更新例句文本框
    // --------------------------------------------------------------------------
    void exampleReady(const QString &example);

    // --------------------------------------------------------------------------
    // 信号2：AI 成功返回语法测试题时发出
    // 参数：
    //   question     — 题干（含 ___ 空格的英文句子或短语）
    //   options      — 四个选项列表（A/B/C/D 字符串）
    //   answerIndex  — 正确选项下标（0-3）
    //   explanation  — 解析说明（为什么正确、常见错误是什么）
    //   example      — 该单词的正确用法例句（含中文翻译）
    // 连接方：MainWindow 中用于构建语法测试界面
    // --------------------------------------------------------------------------
    void quizReady(const QString &question, const QStringList &options, int answerIndex,
                   const QString &explanation, const QString &example);

    // --------------------------------------------------------------------------
    // 信号3：AI 请求失败时发出（网络错误 / API 错误 / JSON 解析错误）
    // 参数：message — 可读的错误信息，可直接显示给用户
    // 连接方：MainWindow 中用于弹出错误提示
    // --------------------------------------------------------------------------
    void errorOccurred(const QString &message);

private:
    // --------------------------------------------------------------------------
    // 构建 AI 提示词（Prompt）
    // 参数：word — 英文单词，meaning — 中文释义
    // 返回：提示词字符串
    // 设计：告知 AI 角色（英语学习助手），明确输出格式和难度要求
    // --------------------------------------------------------------------------
    QString buildPrompt(const QString &word, const QString &meaning) const;

    // --------------------------------------------------------------------------
    // 构建语法测试题提示词（Prompt，JSON 模式）
    // 参数：word — 英文单词，meaning — 中文释义
    // 返回：提示词字符串
    // 设计：明确要求 AI 以严格 JSON 格式返回，包含题干/选项/答案/解析/例句五个字段
    // --------------------------------------------------------------------------
    QString buildQuizPrompt(const QString &word, const QString &meaning) const;

    // --------------------------------------------------------------------------
    // 解析 DeepSeek API 返回的 JSON 响应（例句模式）
    // 参数：data — API 返回的原始字节数组
    // 行为：
    //   1. 验证外层 JSON 格式
    //   2. 检查 error 字段（API 业务错误如余额不足）
    //   3. 提取 choices[0].message.content 中的文本内容
    //   4. 通过 exampleReady 或 errorOccurred 信号通知调用方
    // --------------------------------------------------------------------------
    void parseResponse(const QByteArray &data);

    // --------------------------------------------------------------------------
    // 解析语法测试题请求返回的 JSON 响应
    // 参数：data — API 返回的原始字节数组
    // 行为：
    //   1. 解析外层 JSON，提取 choices[0].message.content 中的字符串
    //   2. 再次将 content 解析为 JSON（题目+选项+答案+解析+例句）
    //   3. 容错处理：如果 content 被 ```json 代码块包裹或前后有说明文字，
    //      会自动截取第一个 '{' 到最后一个 '}' 的内容再解析
    //   4. 验证所有必需字段完整后，通过 quizReady 信号返回
    // --------------------------------------------------------------------------
    void parseQuizResponse(const QByteArray &data);

    // --------------------------------------------------------------------------
    // QNetworkAccessManager — Qt 网络请求管理器
    // 负责所有 HTTP 通信：发送请求、接收响应、处理重定向、管理 Cookie
    // 设置为子对象后，AIService 销毁时自动释放
    // 为什么不用单例：每个 AIService 实例只需要一个 manager，且随 AIService 生命周期管理
    // --------------------------------------------------------------------------
    QNetworkAccessManager *m_manager;
};

#endif // AISERVICE_H
