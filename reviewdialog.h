#ifndef REVIEWDIALOG_H
#define REVIEWDIALOG_H

#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QGraphicsOpacityEffect>

class ReviewDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ReviewDialog(int userId, QWidget *parent = nullptr);
    ~ReviewDialog();

private slots:
    void onKnownClicked();
    void onUnknownClicked();

private:
    void showNextWord();
    void showCompletionPage();

    int m_userId;
    QVector<QMap<QString, QVariant>> m_reviewWords;
    int m_currentIndex;

    QWidget *m_card;
    QLabel *m_wordLabel;
    QLabel *m_idLabel;
    QLabel *m_phoneticLabel;
    QLabel *m_meaningLabel;
    QLabel *m_tagLabel;
    QLabel *m_progressLabel;
    QPushButton *m_knownBtn;
    QPushButton *m_unknownBtn;
    QPushButton *m_closeBtn;
};

#endif // REVIEWDIALOG_H