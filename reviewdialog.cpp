#include "reviewdialog.h"
#include "usermanager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QPropertyAnimation>
#include <QMessageBox>

ReviewDialog::ReviewDialog(int userId, QWidget *parent) :
    QDialog(parent),
    m_userId(userId),
    m_currentIndex(0)
{
    setWindowFlags(Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(460, 500);

    // 无边框窗口不会自动居中，手动计算居中位置
    if (parent) {
        QPoint center = parent->geometry().center();
        move(center.x() - width() / 2, center.y() - height() / 2);
    }

    QWidget *card = new QWidget(this);
    card->setObjectName("reviewCard");
    card->setFixedSize(460, 500);

    QGraphicsDropShadowEffect *shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(15);
    shadow->setXOffset(0);
    shadow->setYOffset(5);
    shadow->setColor(QColor(0, 0, 0, 20));
    card->setGraphicsEffect(shadow);

    QVBoxLayout *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(0, 0, 0, 0);

    QWidget *contentWidget = new QWidget(card);
    contentWidget->setObjectName("contentWidget");

    QVBoxLayout *contentLayout = new QVBoxLayout(contentWidget);
    contentLayout->setContentsMargins(32, 32, 32, 24);
    contentLayout->setSpacing(8);

    QHBoxLayout *headerLayout = new QHBoxLayout();

    QLabel *titleLabel = new QLabel("单词复习", contentWidget);
    titleLabel->setStyleSheet("font-size: 20px; font-weight: 700; color: #1f2937;");
    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch();

    m_closeBtn = new QPushButton("×", contentWidget);
    m_closeBtn->setObjectName("closeBtn");
    m_closeBtn->setFixedSize(32, 32);
    m_closeBtn->setStyleSheet(
        "QPushButton#closeBtn {"
        "   background: rgba(156, 163, 175, 0.1);"
        "   border: none;"
        "   border-radius: 6px;"
        "   color: #6b7280;"
        "   font-size: 20px;"
        "   font-weight: 400;"
        "   padding: 4px 8px;"
        "}"
        "QPushButton#closeBtn:hover {"
        "   background: rgba(239, 68, 68, 0.15);"
        "   color: #ef4444;"
        "}"
        "QPushButton#closeBtn:pressed {"
        "   background: rgba(239, 68, 68, 0.25);"
        "}");

    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::reject);
    headerLayout->addWidget(m_closeBtn);

    contentLayout->addLayout(headerLayout);

    m_progressLabel = new QLabel(contentWidget);
    m_progressLabel->setStyleSheet("font-size: 13px; color: #9ca3af;");
    contentLayout->addWidget(m_progressLabel);

    contentLayout->addSpacing(12);

    m_wordLabel = new QLabel(contentWidget);
    m_wordLabel->setStyleSheet("font-size: 32px; font-weight: 700; color: #1f2937;");
    m_wordLabel->setAlignment(Qt::AlignCenter);
    contentLayout->addWidget(m_wordLabel);

    m_idLabel = new QLabel(contentWidget);
    m_idLabel->setStyleSheet("font-size: 14px; color: #9ca3af;");
    m_idLabel->setAlignment(Qt::AlignCenter);
    contentLayout->addWidget(m_idLabel);

    m_phoneticLabel = new QLabel(contentWidget);
    m_phoneticLabel->setStyleSheet("font-size: 16px; color: #6b7280;");
    m_phoneticLabel->setAlignment(Qt::AlignCenter);
    contentLayout->addWidget(m_phoneticLabel);

    QFrame *separator = new QFrame(contentWidget);
    separator->setFrameShape(QFrame::HLine);
    separator->setFrameShadow(QFrame::Plain);
    separator->setStyleSheet("color: #cbd5e1; margin: 8px 0;");
    contentLayout->addWidget(separator);

    m_meaningLabel = new QLabel(contentWidget);
    m_meaningLabel->setStyleSheet("font-size: 16px; font-weight: 500; color: #374151;");
    m_meaningLabel->setAlignment(Qt::AlignCenter);
    m_meaningLabel->setWordWrap(true);
    contentLayout->addWidget(m_meaningLabel);

    m_tagLabel = new QLabel(contentWidget);
    m_tagLabel->setStyleSheet("font-size: 14px; color: #6366f1; font-weight: 500;");
    m_tagLabel->setAlignment(Qt::AlignCenter);
    contentLayout->addWidget(m_tagLabel);

    contentLayout->addSpacing(8);

    QHBoxLayout *btnLayout = new QHBoxLayout();
    btnLayout->setSpacing(20);

    m_knownBtn = new QPushButton("认识", contentWidget);
    m_knownBtn->setFixedSize(140, 38);
    m_knownBtn->setStyleSheet(
        "QPushButton {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #4ade80, stop:1 #22c55e);"
        "   border: none;"
        "   border-radius: 8px;"
        "   color: white;"
        "   font-size: 15px;"
        "   font-weight: 600;"
        "}"
        "QPushButton:hover {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #22c55e, stop:1 #16a34a);"
        "}"
        "QPushButton:pressed {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #16a34a, stop:1 #15803d);"
        "}");
    connect(m_knownBtn, &QPushButton::clicked, this, &ReviewDialog::onKnownClicked);

    m_unknownBtn = new QPushButton("不认识", contentWidget);
    m_unknownBtn->setFixedSize(140, 38);
    m_unknownBtn->setStyleSheet(
        "QPushButton {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #f87171, stop:1 #ef4444);"
        "   border: none;"
        "   border-radius: 8px;"
        "   color: white;"
        "   font-size: 15px;"
        "   font-weight: 600;"
        "}"
        "QPushButton:hover {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #ef4444, stop:1 #dc2626);"
        "}"
        "QPushButton:pressed {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #dc2626, stop:1 #b91c1c);"
        "}");
    connect(m_unknownBtn, &QPushButton::clicked, this, &ReviewDialog::onUnknownClicked);

    btnLayout->addWidget(m_knownBtn);
    btnLayout->addWidget(m_unknownBtn);

    contentLayout->addLayout(btnLayout);

    cardLayout->addWidget(contentWidget);
    card->setLayout(cardLayout);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->addWidget(card);
    setLayout(mainLayout);

    setStyleSheet(
        "QWidget#reviewCard {"
        "   background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #dbe4f4, stop:1 #e8dff5);"
        "   border-radius: 16px;"
        "}"
        "QWidget#contentWidget {"
        "   background: transparent;"
        "}");

    UserManager userManager;
    QVector<UserManager::UnknownWord> unknownWords = userManager.getUnknownWords(m_userId);

    for (const auto &uw : unknownWords) {
        QMap<QString, QVariant> wordData;
        wordData["id"] = uw.id;
        wordData["word"] = uw.word;
        wordData["phonetic"] = uw.phonetic;
        wordData["meaning"] = uw.meaning;
        wordData["tag"] = uw.tag;
        m_reviewWords.append(wordData);
    }

    showNextWord();
}

ReviewDialog::~ReviewDialog()
{
}

void ReviewDialog::showNextWord()
{
    if (m_currentIndex >= m_reviewWords.size()) {
        showCompletionPage();
        return;
    }

    QMap<QString, QVariant> wordData = m_reviewWords[m_currentIndex];

    m_wordLabel->setStyleSheet("font-size: 32px; font-weight: 700; color: #1f2937;");
    m_wordLabel->setText(wordData["word"].toString());
    m_idLabel->setText(QString("ID: %1").arg(wordData["id"].toInt()));
    m_phoneticLabel->setText(wordData["phonetic"].toString());
    m_meaningLabel->setText(wordData["meaning"].toString());
    m_tagLabel->setText(wordData["tag"].toString());
    m_progressLabel->setText(QString("进度: %1/%2").arg(m_currentIndex + 1).arg(m_reviewWords.size()));

    m_knownBtn->setVisible(true);
    m_unknownBtn->setVisible(true);

    QGraphicsOpacityEffect *effect = new QGraphicsOpacityEffect(m_wordLabel);
    m_wordLabel->setGraphicsEffect(effect);

    QPropertyAnimation *anim = new QPropertyAnimation(effect, "opacity");
    anim->setDuration(300);
    anim->setStartValue(0);
    anim->setEndValue(1);
    anim->start(QPropertyAnimation::DeleteWhenStopped);
}

void ReviewDialog::showCompletionPage()
{
    m_progressLabel->setVisible(false);
    m_idLabel->setVisible(false);
    m_phoneticLabel->setVisible(false);

    QWidget *parentWidget = m_wordLabel->parentWidget();
    for (QObject *child : parentWidget->children()) {
        if (QFrame *frame = qobject_cast<QFrame *>(child)) {
            if (frame->frameShape() == QFrame::HLine) {
                frame->setVisible(false);
            }
        }
    }

    m_wordLabel->setVisible(false);
    m_meaningLabel->setText("恭喜！复习完成");
    m_tagLabel->setText("已完成所有单词复习");

    m_knownBtn->setVisible(false);
    m_unknownBtn->setVisible(false);

    QPushButton *finishBtn = new QPushButton("关闭", this);
    finishBtn->setFixedSize(140, 38);
    finishBtn->setStyleSheet(
        "QPushButton {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #93c5fd, stop:1 #c4b5fd);"
        "   border: none;"
        "   border-radius: 8px;"
        "   color: white;"
        "   font-size: 15px;"
        "   font-weight: 600;"
        "}"
        "QPushButton:hover {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #60a5fa, stop:1 #a78bfa);"
        "}");

    connect(finishBtn, &QPushButton::clicked, this, &QDialog::accept);

    QHBoxLayout *btnLayout = new QHBoxLayout();
    btnLayout->addStretch();
    btnLayout->addWidget(finishBtn);
    btnLayout->addStretch();

    QVBoxLayout *contentLayout = qobject_cast<QVBoxLayout *>(m_wordLabel->parentWidget()->layout());
    if (contentLayout) {
        contentLayout->insertStretch(contentLayout->indexOf(m_meaningLabel), 1);
        contentLayout->insertStretch(contentLayout->indexOf(m_tagLabel) + 1, 1);
        contentLayout->addLayout(btnLayout);
    }
}

void ReviewDialog::onKnownClicked()
{
    if (m_currentIndex >= m_reviewWords.size()) {
        return;
    }

    QMap<QString, QVariant> wordData = m_reviewWords[m_currentIndex];
    int wordId = wordData["id"].toInt();

    UserManager userManager;
    userManager.removeUnknownRecord(m_userId, wordId);
    userManager.addStudyLog(m_userId, wordId, true);

    m_currentIndex++;
    showNextWord();
}

void ReviewDialog::onUnknownClicked()
{
    if (m_currentIndex >= m_reviewWords.size()) {
        return;
    }

    QMap<QString, QVariant> wordData = m_reviewWords[m_currentIndex];
    int wordId = wordData["id"].toInt();

    UserManager userManager;
    userManager.addUnknownRecord(m_userId, wordId);
    userManager.addStudyLog(m_userId, wordId, false);

    m_currentIndex++;
    showNextWord();
}