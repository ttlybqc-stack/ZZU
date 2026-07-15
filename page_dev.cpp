#include "page_dev.h"
#include <QVBoxLayout>
#include <QLabel>
#include <QFont>

PageDev::PageDev(const QString &title, QWidget *parent)
    : QWidget(parent)
    , m_title(title)
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(40, 40, 40, 40);
    layout->setAlignment(Qt::AlignCenter);

    QLabel *label = new QLabel(m_title, this);
    label->setStyleSheet("color: #6b7280; font-size: 24px; font-weight: 600;");
    label->setAlignment(Qt::AlignCenter);
    layout->addWidget(label);
}