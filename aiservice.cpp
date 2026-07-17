// ================================================================================
// 文件功能概述：
//   AIService 实现文件 — DeepSeek API 异步通信、提示词构建、JSON 响应解析
//   所属模块：业务逻辑层（AI 集成子模块）
//   核心技术：
//     - QNetworkAccessManager 异步 HTTP POST 请求（非阻塞 UI 线程）
//     - Lambda 表达式 + 信号槽连接（Qt5 现代连接语法）
//     - QJsonDocument / QJsonObject 两层 JSON 解析（外层 API 响应 + 内层内容）
//     - QSettings 读取 Windows 注册表环境变量
//     - reply->deleteLater() 延迟释放模式防止悬空指针
// ================================================================================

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
// 匿名命名空间 — 辅助函数：读取 DeepSeek API Key
// ================================================================================

namespace {

// 【功能】读取 DeepSeek API Key（多级回退策略）
// 【参数】无
// 【返回值】API Key 字符串（可能为空）
// 【核心逻辑 — 三级回退策略】
//   优先级1：进程环境变量 qEnvironmentVariable("DEEPSEEK_API_KEY")
//     → 用户通过系统设置 → 环境变量 → 新建，或启动脚本中 set 设置的变量
//   优先级2（Windows Only）：注册表 HKEY_CURRENT_USER\Environment\DEEPSEEK_API_KEY
//     → 用户通过 Windows 系统属性 → 环境变量 设置的永久变量
// 【为什么需要注册表方案】
//   问题场景：用户在 Windows 系统设置中添加了 DEEPSEEK_API_KEY 环境变量，
//   但在设置环境变量之前已经打开了 Qt Creator，Creator 继承的是旧的进程环境，
//   启动的子进程（本程序）也继承旧环境，所以 qEnvironmentVariable 读不到新变量。
//   解决方案：直接读取注册表中的用户环境变量，因为 Windows 把用户环境变量
//   存储在 HKEY_CURRENT_USER\Environment 注册表键中，Qt 的 QSettings 可以直接读取。
QString readDeepSeekApiKey()
{
    // 优先级1：尝试从当前进程环境变量读取
    // qEnvironmentVariable 比 qgetenv 更安全（线程安全 + 返回 QString）
    QString apiKey = qEnvironmentVariable("DEEPSEEK_API_KEY").trimmed();
    if (!apiKey.isEmpty()) {
        return apiKey;
    }

    // 优先级2（Windows）：从注册表读取用户环境变量
    // QSettings("HKEY_CURRENT_USER\\Environment", NativeFormat) 
    // 实际读取注册表路径：HKEY_CURRENT_USER\Environment
#ifdef Q_OS_WIN
    QSettings userEnvironment("HKEY_CURRENT_USER\\Environment", QSettings::NativeFormat);
    apiKey = userEnvironment.value("DEEPSEEK_API_KEY").toString().trimmed();
#endif

    return apiKey;
}

} // namespace

// ================================================================================
// 构造函数
// ================================================================================

// 【功能】构造函数 — 初始化网络管理器
// 【参数】parent — 父对象指针（由 Qt 对象树管理生命周期）
// 【核心逻辑】
//   new QNetworkAccessManager(this) 中的 this 是关键：
//   m_manager 成为 AIService 的子对象，当 AIService 被销毁时，
//   Qt 对象树会自动调用 delete m_manager，无需手动释放。
//   Qt 父子对象管理机制确保不会产生内存泄漏。
AIService::AIService(QObject *parent)
    : QObject(parent)
    , m_manager(new QNetworkAccessManager(this))
{
}

// ================================================================================
// 核心功能：生成 AI 例句（自然语言模式）
// ================================================================================

// 【功能】构建 AI 提示词（Prompt，自然语言模式）
// 【参数】word    — 英文单词
// 【参数】meaning — 中文释义
// 【返回值】构建好的提示词字符串
// 【Prompt 设计要点】
//   - 角色设定："你是一个英语学习助手" — 限定 AI 以教育者身份回答
//   - 受众定位："适合大学生学习" — 引导 AI 使用适当的词汇难度
//   - 格式要求："英文例句\\n中文翻译" — 指定输出格式便于解析
//   - 实际要求：例句真实实用、难度适中、包含单词本身
QString AIService::buildPrompt(const QString &word, const QString &meaning) const
{
    return QString("你是一个英语学习助手。请为单词 '%1'（释义：%2）生成一个适合大学生学习的英文例句。"
                   "要求：1. 例句要真实、实用 2. 难度适中，包含单词本身 "
                   "3. 例句后给出中文翻译 4. 格式：英文例句\\n中文翻译")
        .arg(word, meaning);
}

// 【功能】异步发送 DeepSeek API 请求并生成例句
// 【参数】word          — 英文单词
// 【参数】meaning       — 中文释义
// 【参数】apiKeyFromUi  — 用户在 UI 中输入的 API Key（优先级最高）
// 【核心逻辑 — 异步 HTTP 请求完整流程】
//
//   1. API Key 获取：三级回退（UI输入 → 环境变量 → 注册表）
//   2. 构建 HTTP POST 请求：
//      - URL：https://api.deepseek.com/v1/chat/completions
//      - Headers：Content-Type: application/json + Authorization: Bearer <key>
//      - Body：JSON { model, messages, temperature }
//   3. 使用 QNetworkAccessManager::post() 发送请求（立即返回，不阻塞）
//   4. 连接 QNetworkReply::finished 信号，在 Lambda 中异步处理响应
//   5. 响应到达后：检查网络错误 → 调用 parseResponse 解析 → 发射信号通知 UI
//   6. 调用 reply->deleteLater() 延迟释放（防止在信号处理中访问已释放对象）
//
// 【为什么用信号槽而不是直接 await】
//   Qt 没有内置的 async/await 机制。使用信号槽是 Qt 标准的异步编程模式，
//   可以避免阻塞 UI 线程（事件循环）。如果使用同步等待，界面会卡死直到响应返回。
void AIService::generateExample(const QString &word, const QString &meaning, const QString &apiKeyFromUi)
{
    // ---------- 步骤1：获取有效的 API Key ----------
    // 优先使用用户输入的 Key，其次从环境变量/注册表读取
    const QString apiKey = apiKeyFromUi.trimmed().isEmpty()
                               ? readDeepSeekApiKey()      // 从环境变量/注册表读取
                               : apiKeyFromUi.trimmed();   // 使用用户直接输入的

    // 如果没有 API Key，无法发送请求，直接通知错误
    if (apiKey.isEmpty()) {
        emit errorOccurred("请先在主页面输入 DeepSeek API Key，或设置 DEEPSEEK_API_KEY 环境变量。");
        return;
    }

    // ---------- 步骤2：构建 HTTP 请求 ----------

    // 创建网络请求对象，设置 API 端点 URL
    // DeepSeek API 兼容 OpenAI Chat Completions 接口格式
    QNetworkRequest request(QUrl("https://api.deepseek.com/v1/chat/completions"));

    // 设置 HTTP 请求头
    // Content-Type: application/json — 告诉服务器请求体是 JSON 格式
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    // Authorization: Bearer <api_key> — Bearer Token 认证方式
    // 使用 setRawHeader 而非 setHeader，因为 Qt 预定义的 Header 枚举中没有 Authorization
    request.setRawHeader("Authorization", QString("Bearer %1").arg(apiKey).toUtf8());

    // ---------- 步骤3：构建请求体（JSON） ----------

    // 构建消息对象（符合 OpenAI Chat Message 格式）
    QJsonObject message;
    message["role"] = "user";                             // 消息角色：用户
    message["content"] = buildPrompt(word, meaning);       // 提示词内容

    // 构建完整的请求体（符合 OpenAI Chat Completions 格式）
    QJsonObject body;
    body["model"] = "deepseek-chat";                      // 使用的模型名称
    body["messages"] = QJsonArray{message};               // 消息列表（数组）
    body["temperature"] = 0.7;                            // 温度参数：控制随机性（0=确定, 1=最大随机）

    // ---------- 步骤4：发送异步 POST 请求 ----------

    // m_manager->post() 返回 QNetworkReply* 指针
    // 此调用是异步的：函数立即返回，实际的网络通信在后台进行
    // QJsonDocument(body).toJson() 将 JSON 对象序列化为字节数组
    QNetworkReply *reply = m_manager->post(request, QJsonDocument(body).toJson());

    // ---------- 步骤5：连接响应完成信号 ----------

    // 使用 Lambda 表达式连接 finished 信号
    // &QNetworkReply::finished：响应完成（成功或失败都会触发）
    // [this, reply]()：捕获 this 和 reply 指针
    //   捕获 this：以便 emit 信号和调用 parseResponse
    //   捕获 reply：以便 readAll() 读取数据和 deleteLater() 释放
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        // 读取服务器返回的全部数据（可能很大，但在内存中）
        QByteArray data = reply->readAll();

        // 检查网络层是否有错误（如 DNS 解析失败、连接超时、HTTP 4xx/5xx）
        if (reply->error() != QNetworkReply::NoError) {
            // 构造包含错误详情的提示信息
            QString message = QString("生成例句失败：%1\n%2")
                                  .arg(reply->errorString(),          // Qt 的错误描述
                                       QString::fromUtf8(data));      // 服务器可能返回的更多信息
            emit errorOccurred(message);  // 发射错误信号通知 UI 层
            reply->deleteLater();         // 延迟释放 reply 对象
            return;
        }

        // 网络层无错误，继续解析 JSON 数据
        parseResponse(data);

        // 释放 QNetworkReply 对象
        // 为什么用 deleteLater() 而不是直接 delete：
        // deleteLater() 将删除操作放入事件循环，确保在当前的信号处理完成后才删除。
        // 如果直接 delete，可能会在信号槽调用链中删除正在使用的对象，导致崩溃。
        reply->deleteLater();
    });

    // ---------- 步骤6：SSL 错误处理 ----------

    // 连接 SSL 错误信号（如证书过期、自签名证书、中间人攻击等）
    // 这里不忽略 SSL 错误（出于安全考虑），而是通知用户检查配置
    // 某些调试环境可能需要忽略 SSL 错误，但生产环境应该保持此行为
    connect(reply, &QNetworkReply::sslErrors, this, [this](const QList<QSslError> &) {
        emit errorOccurred("SSL 连接出现错误，请检查网络或证书配置。");
    });
}

// 【功能】解析 DeepSeek API 的 JSON 响应并提取例句文本
// 【参数】data — API 返回的原始字节数组
// 【核心逻辑 — 标准 DeepSeek Chat Completions 响应解析】
//
//   API 响应 JSON 结构（成功时）：
//   {
//     "id": "chatcmpl-xxx",
//     "object": "chat.completion",
//     "choices": [
//       {
//         "index": 0,
//         "message": {
//           "role": "assistant",
//           "content": "英文例句...\n中文翻译..."
//         },
//         "finish_reason": "stop"
//       }
//     ],
//     "usage": { "prompt_tokens": ..., "completion_tokens": ... }
//   }
//
//   API 响应 JSON 结构（失败时）：
//   {
//     "error": {
//       "message": "Insufficient Balance",
//       "type": "unknown_error"
//     }
//   }
//
//   解析路径：root → choices 数组 → 第一个元素 → message 对象 → content 字段
void AIService::parseResponse(const QByteArray &data)
{
    QJsonParseError parseError;

    // 步骤1：验证 JSON 格式
    QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);

    // 如果不是合法 JSON：说明 API 返回了非标准内容（如 HTML 错误页）
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        emit errorOccurred("AI 返回内容不是有效的 JSON。");
        return;
    }

    // 获取根 JSON 对象
    QJsonObject root = doc.object();

    // 步骤2：检查业务错误（如 API Key 无效、余额不足等）
    // DeepSeek API 的错误信息放在 error.message 中
    if (root.contains("error")) {
        QJsonObject error = root["error"].toObject();
        emit errorOccurred(error["message"].toString("AI 接口返回错误。"));
        return;
    }

    // 步骤3：提取 choices 数组（模型返回的回答列表）
    QJsonArray choices = root["choices"].toArray();

    // 如果 choices 为空：说明模型没有返回任何回答（极其罕见，但做防御性检查）
    if (choices.isEmpty()) {
        emit errorOccurred("AI 没有返回例句内容。");
        return;
    }

    // 步骤4：提取第一条回答中的 content 字段
    // 路径：choices[0] → message → content
    // 我们只发了一条消息，所以只需要第一个 choice
    QJsonObject message = choices.first().toObject()["message"].toObject();
    QString example = message["content"].toString().trimmed();

    // 步骤5：验证内容不为空
    if (example.isEmpty()) {
        emit errorOccurred("AI 返回的例句为空。");
        return;
    }

    // 步骤6：发射成功信号，将例句文本传递给 UI 层
    emit exampleReady(example);
}

// ================================================================================
// 核心功能：生成 AI 语法测试题（JSON 模式）
// ================================================================================

// 【功能】构建语法测试题提示词（JSON 模式 Prompt）
// 【参数】word    — 英文单词
// 【参数】meaning — 中文释义
// 【返回值】构建好的提示词字符串
// 【Prompt 设计要点】
//   - 角色设定："严谨的英语语法老师" — 限定 AI 以语法专家身份回答
//   - 考察目标：在真实语境中的用法（时态、语态、搭配、词性、句型等）
//   - 关键约束："只输出如下严格 JSON，不要任何额外文字或 Markdown 代码块"
//     → 虽然如此要求，但 AI 可能仍然会添加代码块标记，所以 parseQuizResponse 中有容错处理
//   - JSON 结构：{ question, options[], answerIndex, explanation, example }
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

// 【功能】异步发送 DeepSeek API 请求生成语法测试题
// 【参数】word          — 英文单词
// 【参数】meaning       — 中文释义
// 【参数】apiKeyFromUi  — 用户在 UI 中输入的 API Key（可选）
// 【核心逻辑】与 generateExample 基本一致，区别在于：
//   1. 使用 buildQuizPrompt 构建不同的提示词
//   2. 添加 "response_format": {"type": "json_object"} 参数
//      → 强制 DeepSeek 以合法 JSON 格式返回，大幅降低解析失败的概率
//   3. 使用 parseQuizResponse 进行两层 JSON 解析
//   4. temperature 设为 0.3（更低，因为题目需要准确性和确定性）
void AIService::generateQuiz(const QString &word, const QString &meaning, const QString &apiKeyFromUi)
{
    // 步骤1：获取 API Key（三级回退策略，同 generateExample）
    const QString apiKey = apiKeyFromUi.trimmed().isEmpty()
                               ? readDeepSeekApiKey()
                               : apiKeyFromUi.trimmed();

    if (apiKey.isEmpty()) {
        emit errorOccurred("请先在主页面输入 DeepSeek API Key，或设置 DEEPSEEK_API_KEY 环境变量。");
        return;
    }

    // 步骤2：构建 HTTP 请求（与 generateExample 相同的请求配置）
    QNetworkRequest request(QUrl("https://api.deepseek.com/v1/chat/completions"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Authorization", QString("Bearer %1").arg(apiKey).toUtf8());

    // 步骤3：构建消息对象
    QJsonObject message;
    message["role"] = "user";
    message["content"] = buildQuizPrompt(word, meaning);

    // 步骤4：构建请求体
    QJsonObject body;
    body["model"] = "deepseek-chat";
    body["messages"] = QJsonArray{message};
    body["temperature"] = 0.3;  // 更低的 temperature = 更确定、更一致的输出

    // response_format 是 DeepSeek 扩展参数，要求以 JSON 对象格式输出
    // 这能大幅提高 AI 返回合法 JSON 的概率，减少 parseQuizResponse 中的容错需求
    body["response_format"] = QJsonObject{{"type", "json_object"}};

    // 步骤5：发送异步请求
    QNetworkReply *reply = m_manager->post(request, QJsonDocument(body).toJson());

    // 步骤6：连接信号处理响应
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        QByteArray data = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            emit errorOccurred(QString("生成测试题失败：%1").arg(reply->errorString()));
            reply->deleteLater();
            return;
        }
        // 调用专门的测试题解析函数（需要两层 JSON 解析）
        parseQuizResponse(data);
        reply->deleteLater();
    });
}

// 【功能】解析语法测试题请求的 JSON 响应
// 【参数】data — API 返回的原始字节数组
// 【核心逻辑 — 两层 JSON 解析 + 容错处理】
//
//   第一层 JSON（DeepSeek API 标准响应格式）：
//     choices[0].message.content 中是一个字符串
//     这个字符串本身也是一个 JSON（由 Prompt 要求 AI 返回的）
//
//   第二层 JSON（AI 生成的结构化题目数据）：
//     content 字符串解析后得到：
//     {
//       "question": "...___...",
//       "options": ["A. ...", "B. ...", "C. ...", "D. ..."],
//       "answerIndex": 0,
//       "explanation": "...",
//       "example": "英文例句\n中文翻译"
//     }
//
//   【容错处理】
//   AI 不一定严格遵守"只输出 JSON"的约束，可能在 JSON 前后添加说明文字，
//   或用 ```json ... ``` Markdown 代码块包裹。容错策略是：
//   第一次解析 content 失败 → 截取从第一个 '{' 到最后一个 '}' 的内容 → 再解析一次
//   这样即使 AI 在 JSON 前后加了额外文字，也能正确提取出 JSON 部分。
void AIService::parseQuizResponse(const QByteArray &data)
{
    QJsonParseError parseError;

    // ===== 第一层解析：DeepSeek API 外层 JSON =====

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

    // 提取 choices[0].message.content — 这是 AI 返回的文本内容
    QJsonObject message = choices.first().toObject()["message"].toObject();
    QString content = message["content"].toString().trimmed();
    if (content.isEmpty()) {
        emit errorOccurred("AI 返回的测试题为空。");
        return;
    }

    // ===== 第二层解析：AI 生成的结构化 JSON（含容错处理）=====

    // 第一次尝试：直接解析 content 字符串为 JSON
    QJsonDocument quizDoc = QJsonDocument::fromJson(content.toUtf8(), &parseError);

    // 如果解析失败（不是合法 JSON），执行容错处理
    if (parseError.error != QJsonParseError::NoError || !quizDoc.isObject()) {
        // 容错策略：在 content 中查找第一个 '{' 和最后一个 '}'，截取中间的 JSON 部分
        // 这样可以处理以下情况：
        //   1. "好的，以下是题目：\n{ ... }"  → 截取 { ... }
        //   2. "```json\n{ ... }\n```"         → 截取 { ... }
        int first = content.indexOf('{');   // 第一个 '{' 的位置
        int last = content.lastIndexOf('}'); // 最后一个 '}' 的位置
        if (first != -1 && last > first) {
            // mid(first, last - first + 1) 截取从 first 开始、长度为 (last-first+1) 的子串
            quizDoc = QJsonDocument::fromJson(content.mid(first, last - first + 1).toUtf8(), &parseError);
        }
    }

    // 如果容错处理后仍然解析失败（真的不是 JSON），报错
    if (parseError.error != QJsonParseError::NoError || !quizDoc.isObject()) {
        emit errorOccurred("AI 返回的测试题格式不正确（非 JSON）。");
        return;
    }

    // ===== 提取题目各字段 =====

    QJsonObject quiz = quizDoc.object();
    QString question = quiz["question"].toString().trimmed();

    // 提取四个选项
    QJsonArray opts = quiz["options"].toArray();
    QStringList options;
    for (const QJsonValue &v : opts) {
        options.append(v.toString());  // 格式如 "A. 选项内容"
    }

    int answerIndex = quiz["answerIndex"].toInt(-1);  // 默认 -1，后续做越界检查
    QString explanation = quiz["explanation"].toString().trimmed();
    QString example = quiz["example"].toString().trimmed();

    // ===== 验证各字段完整性 =====
    // 题干不能为空，选项至少 2 个（正常应有 4 个），answerIndex 在有效范围内
    if (question.isEmpty() || options.size() < 2 ||
        answerIndex < 0 || answerIndex >= options.size()) {
        emit errorOccurred("AI 返回的测试题缺少必要字段或答案下标越界。");
        return;
    }

    // 发射成功信号，将结构化题目数据传递给 UI 层
    emit quizReady(question, options, answerIndex, explanation, example);
}
