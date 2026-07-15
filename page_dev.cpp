#include "page_dev.h"
#include <QVBoxLayout>
#include <QLabel>
#include <QFont>

PageDev::PageDev(const QString &title, QWidget *parent)
    : QWidget(parent)
    , m_title(title)
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setAlignment(Qt::AlignCenter);

    QLabel *label = new QLabel(m_title, this);
    label->setStyleSheet("color: #9ca3af; font-size: 20px;");
    label->setAlignment(Qt::AlignCenter);
    layout->addWidget(label);
}