#include "mainwindow.h"
#include "databasemanager.h"
#include "wordmanager.h"
#include "logindialog.h"
#include <QApplication>

// ================================================================================
// 主函数 — 程序入口点
// ================================================================================

// 主函数
// 参数：
//   argc — 命令行参数数量
//   argv — 命令行参数数组
// 返回：程序退出码（0 表示正常退出）
// 流程：
//   1. 创建 QApplication 实例（Qt 应用程序核心）
//   2. 初始化数据库连接
//   3. 显示登录对话框，登录成功后显示主窗口
//   4. 关闭主窗口或取消登录则退出程序
int main(int argc, char *argv[])
{
    // 创建 Qt 应用程序实例
    QApplication a(argc, argv);

    // 初始化数据库连接
    // 获取 DataBaseManager 单例并建立 SQLite 数据库连接
    // 如果数据库文件不存在，会自动创建并初始化表结构
    DataBaseManager::getInstance().connect();

    // ===== 调试代码：测试数据库查询 =====
    // 以下代码用于验证数据库连接和查询功能是否正常
    WordManager wm;
    QVector<Word> allWords = wm.searchWords("ap");  // 搜索包含 "ap" 的单词
    qDebug() << "数据库中根据关键字搜索到的单词总数量：" << allWords.size();

    // 输出搜索结果
    for (const Word& w : allWords) {
        qDebug() << "id: " << w.id << "单词：" << w.word << "释义: " << w.meaning;
    }

    // ===== 主循环：登录 -> 主窗口 -> 退出 -> 重新登录 =====
    // 使用 while(true) 实现登录循环：
    //   - 用户登录成功后进入主窗口
    //   - 主窗口关闭后回到登录界面
    //   - 用户取消登录则退出循环
    while (true) {
        // 创建登录对话框
        LoginDialog loginDialog;

        // 显示登录对话框（模态对话框）
        // 如果用户点击取消或关闭对话框，返回值不为 Accepted，退出循环
        if (loginDialog.exec() != QDialog::Accepted) {
            break;
        }

        // 登录成功，获取当前用户信息
        User currentUser = loginDialog.getCurrentUser();

        // 创建主窗口，传入用户信息
        MainWindow w(currentUser);

        // 显示主窗口
        w.show();

        // 进入主事件循环（用户操作主窗口）
        // 当主窗口关闭后，直接退出程序
        a.exec();
        break;  // 关闭主窗口后退出，不再回到登录页
    }

    // 程序正常退出，返回 0
    return 0;
}