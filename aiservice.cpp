#include "aiservice.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QSslError>
#include <QUrl>
#include <QtGlobal>

// ================================================================================
// 辅助函数：读取 DeepSeek API Key
// ================================================================================

namespace {

// 读取 DeepSeek API Key
// 优先级：
//   1. 优先读取当前进程环境变量 DEEPSEEK_API_KEY
//   2. 如果环境变量为空，在 Windows 下从注册表读取用户环境变量
// 原因：
//   Qt Creator 在设置环境变量之前打开时，启动的程序可能读不到最新环境变量，
//   因此从注册表作为备用方案。
QString readDeepSeekApiKey()
{
    // 尝试从进程环境变量读取
    QString apiKey = qEnvironmentVariable("DEEPSEEK_API_KEY").trimmed();
    if (!apiKey.isEmpty()) {
        return apiKey;
    }

    // Windows 平台：从注册表读取用户环境变量
#ifdef Q_OS_WIN
    QSettings userEnvironment("HKEY_CURRENT_USER\\Environment", QSettings::NativeFormat);
    apiKey = userEnvironment.value("DEEPSEEK_API_KEY").toString().trimmed();
#endif

    return apiKey;
}

} // namespace

// ================================================================================
// 构造函数与析构函数
// ================================================================================

// 构造函数
// 行为：创建 QNetworkAccessManager 实例，设置为 AIService 的子对象
// 注意：QNetworkAccessManager 设置为子对象后，AIService 销毁时会自动释放它
AIService::AIService(QObject *parent)
    : QObject(parent)
    , m_manager(new QNetworkAccessManager(this))
{
}

// ================================================================================
// 核心功能：生成 AI 例句
// ================================================================================

// 构建 AI 提示词（Prompt）
// 参数：
//   word    — 英文单词
//   meaning — 中文释义
// 返回：构建好的提示词字符串
// 设计：提示词要求 AI 生成适合大学生学习的例句，包含英文例句和中文翻译
QString AIService::buildPrompt(const QString &word, const QString &meaning) const
{
    return QString("你是一个英语学习助手。请为单词 '%1'（释义：%2）生成一个适合大学生学习的英文例句。"
                   "要求：1. 例句要真实、实用 2. 难度适中，包含单词本身 "
                   "3. 例句后给出中文翻译 4. 格式：英文例句\\n中文翻译")
        .arg(word, meaning);
}

// 对外提供的"生成例句"入口函数
// 参数：
//   word          — 英文单词
//   meaning       — 中文释义
//   apiKeyFromUi  — 用户在主页面输入的 API Key（可选）
// 行为：
//   1. 获取有效的 API Key（优先使用传入的，否则读取环境变量）
//   2. 构建 HTTP POST 请求发送到 DeepSeek API
//   3. 异步等待响应，通过信号返回结果
// 注意：不会阻塞 UI 线程，使用 QNetworkAccessManager 异步发送请求
void AIService::generateExample(const QString &word, const QString &meaning, const QString &apiKeyFromUi)
{
    // 获取有效的 API Key
    const QString apiKey = apiKeyFromUi.trimmed().isEmpty()
                               ? readDeepSeekApiKey()      // 从环境变量读取
                               : apiKeyFromUi.trimmed();   // 使用用户输入的

    // 检查 API Key 是否有效
    if (apiKey.isEmpty()) {
        emit errorOccurred("请先在主页面输入 DeepSeek API Key，或设置 DEEPSEEK_API_KEY 环境变量。");
        return;
    }

    // ===== 构建 HTTP 请求 =====

    // DeepSeek API 端点（聊天补全接口）
    QNetworkRequest request(QUrl("https://api.deepseek.com/v1/chat/completions"));

    // 设置请求头：Content-Type 为 JSON
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    // 设置请求头：Authorization（Bearer 认证）
    request.setRawHeader("Authorization", QString("Bearer %1").arg(apiKey).toUtf8());

    // ===== 构建请求体 =====

    // 组装用户消息
    QJsonObject message;
    message["role"] = "user";           // 角色：用户
    message["content"] = buildPrompt(word, meaning);  // 提示词内容

    // 组装完整的请求体
    QJsonObject body;
    body["model"] = "deepseek-chat";    // 指定模型
    body["messages"] = QJsonArray{message};  // 消息列表
    body["temperature"] = 0.7;          // 温度参数：控制回答随机性（0-1，值越高越随机）

    // ===== 发送请求 =====

    // 发送 POST 请求，返回 QNetworkReply 对象代表这次请求
    QNetworkReply *reply = m_manager->post(request, QJsonDocument(body).toJson());

    // ===== 处理响应 =====

    // 请求完成时（成功或失败）触发 finished 信号
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        // 读取 API 返回的原始数据
        QByteArray data = reply->readAll();

        // 检查网络层是否出错（断网、连接失败、服务器拒绝等）
        if (reply->error() != QNetworkReply::NoError) {
            QString message = QString("生成例句失败：%1\n%2")
                                  .arg(reply->errorString(), QString::fromUtf8(data));
            emit errorOccurred(message);  // 发出错误信号
            reply->deleteLater();         // 释放资源
            return;
        }

        // 网络请求成功，继续解析 JSON 数据
        parseResponse(data);

        // 释放 QNetworkReply 资源
        reply->deleteLater();
    });

    // SSL 错误处理（HTTPS 证书问题）
    // 不忽略 SSL 错误，而是提示用户检查网络或证书配置
    connect(reply, &QNetworkReply::sslErrors, this, [this](const QList<QSslError> &) {
        emit errorOccurred("SSL 连接出现错误，请检查网络或证书配置。");
    });
}

// 解析 DeepSeek API 返回的 JSON 数据
// 参数：data — API 返回的原始数据
// 行为：
//   1. 验证 JSON 格式是否正确
//   2. 检查是否包含 error 字段（业务错误）
//   3. 提取 choices[0].message.content 中的例句内容
//   4. 通过信号返回结果或错误
void AIService::parseResponse(const QByteArray &data)
{
    QJsonParseError parseError;

    // 解析 JSON 数据
    QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);

    // 验证 JSON 格式是否正确
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        emit errorOccurred("AI 返回内容不是有效的 JSON。");
        return;
    }

    // 获取根对象
    QJsonObject root = doc.object();

    // 检查是否包含 error 字段（业务错误）
    if (root.contains("error")) {
        QJsonObject error = root["error"].toObject();
        emit errorOccurred(error["message"].toString("AI 接口返回错误。"));
        return;
    }

    // 获取 choices 数组（模型回答列表）
    QJsonArray choices = root["choices"].toArray();

    // 检查 choices 是否为空
    if (choices.isEmpty()) {
        emit errorOccurred("AI 没有返回例句内容。");
        return;
    }

    // 提取第一个回答的 content 字段
    // 路径：choices[0].message.content
    QJsonObject message = choices.first().toObject()["message"].toObject();
    QString example = message["content"].toString().trimmed();

    // 检查例句是否为空
    if (example.isEmpty()) {
        emit errorOccurred("AI 返回的例句为空。");
        return;
    }

    // 解析成功，发出信号通知界面
    emit exampleReady(example);
}

// ================================================================================
// 核心功能：生成 AI 语法测试题
// ================================================================================

// 构建语法测试题提示词（Prompt）
// 参数：
//   word    — 英文单词
//   meaning — 中文释义
// 返回：构建好的提示词字符串（要求 AI 以严格 JSON 返回）
QString AIService::buildQuizPrompt(const QString &word, const QString &meaning) const
{
    return QString(
        "你是一位严谨的英语语法老师。请针对单词 '%1'（释义：%2）出一道语法选择题，"
        "考察学习者在真实语境中正确使用该词的能力（时态、语态、搭配、词性、句型等）。\n"
        "要求：\n"
        "1. 题干是一个包含 ___ 空格的英文句子或短语境\n"
        "2. 提供 4 个选项，只有一个正确\n"
        "3. 解析说明正确原因与常见错误\n"
        "4. 额外给一个使用该词的正确例句（含中文翻译）\n"
        "5. 只输出如下严格 JSON，不要任何额外文字或 Markdown 代码块：\n"
        "{\n"
        "  \"question\": \"...___...\",\n"
        "  \"options\": [\"A 选项\",\"B 选项\",\"C 选项\",\"D 选项\"],\n"
        "  \"answerIndex\": 0,\n"
        "  \"explanation\": \"...\",\n"
        "  \"example\": \"英文例句\\n中文翻译\"\n"
        "}")
        .arg(word, meaning);
}

// 对外提供的"生成语法测试题"入口函数
// 参数与行为同 generateExample，区别是使用 JSON 模式并解析结构化结果
void AIService::generateQuiz(const QString &word, const QString &meaning, const QString &apiKeyFromUi)
{
    const QString apiKey = apiKeyFromUi.trimmed().isEmpty()
                               ? readDeepSeekApiKey()
                               : apiKeyFromUi.trimmed();

    if (apiKey.isEmpty()) {
        emit errorOccurred("请先在主页面输入 DeepSeek API Key，或设置 DEEPSEEK_API_KEY 环境变量。");
        return;
    }

    QNetworkRequest request(QUrl("https://api.deepseek.com/v1/chat/completions"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Authorization", QString("Bearer %1").arg(apiKey).toUtf8());

    QJsonObject message;
    message["role"] = "user";
    message["content"] = buildQuizPrompt(word, meaning);

    QJsonObject body;
    body["model"] = "deepseek-chat";
    body["messages"] = QJsonArray{message};
    body["temperature"] = 0.3;
    body["response_format"] = QJsonObject{{"type", "json_object"}};

    QNetworkReply *reply = m_manager->post(request, QJsonDocument(body).toJson());

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        QByteArray data = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            emit errorOccurred(QString("生成测试题失败：%1").arg(reply->errorString()));
            reply->deleteLater();
            return;
        }
        parseQuizResponse(data);
        reply->deleteLater();
    });
}

// 解析语法测试题请求返回的 JSON 数据
void AIService::parseQuizResponse(const QByteArray &data)
{
    QJsonParseError parseError;

    QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        emit errorOccurred("AI 返回内容不是有效的 JSON。");
        return;
    }

    QJsonObject root = doc.object();
    if (root.contains("error")) {
        QJsonObject error = root["error"].toObject();
        emit errorOccurred(error["message"].toString("AI 接口返回错误。"));
        return;
    }

    QJsonArray choices = root["choices"].toArray();
    if (choices.isEmpty()) {
        emit errorOccurred("AI 没有返回测试题内容。");
        return;
    }

    QJsonObject message = choices.first().toObject()["message"].toObject();
    QString content = message["content"].toString().trimmed();
    if (content.isEmpty()) {
        emit errorOccurred("AI 返回的测试题为空。");
        return;
    }

    // 解析 content 中的严格 JSON（题干 / 选项 / 答案 / 解析 / 例句）
    // 容错：模型可能用 ```json 代码块包裹，或在 JSON 前后加了说明文字，
    // 因此解析失败时尝试截取第一个 '{' 到最后一个 '}' 之间的内容再解析一次。
    QJsonDocument quizDoc = QJsonDocument::fromJson(content.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !quizDoc.isObject()) {
        int first = content.indexOf('{');
        int last = content.lastIndexOf('}');
        if (first != -1 && last > first) {
            quizDoc = QJsonDocument::fromJson(content.mid(first, last - first + 1).toUtf8(), &parseError);
        }
    }
    if (parseError.error != QJsonParseError::NoError || !quizDoc.isObject()) {
        emit errorOccurred("AI 返回的测试题格式不正确（非 JSON）。");
        return;
    }

    QJsonObject quiz = quizDoc.object();
    QString question = quiz["question"].toString().trimmed();
    QJsonArray opts = quiz["options"].toArray();
    QStringList options;
    for (const QJsonValue &v : opts) {
        options.append(v.toString());
    }
    int answerIndex = quiz["answerIndex"].toInt(-1);
    QString explanation = quiz["explanation"].toString().trimmed();
    QString example = quiz["example"].toString().trimmed();

    if (question.isEmpty() || options.size() < 2 ||
        answerIndex < 0 || answerIndex >= options.size()) {
        emit errorOccurred("AI 返回的测试题缺少必要字段或答案下标越界。");
        return;
    }

    emit quizReady(question, options, answerIndex, explanation, example);
}