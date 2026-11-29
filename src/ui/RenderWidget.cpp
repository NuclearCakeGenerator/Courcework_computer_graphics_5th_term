#include "RenderWidget.hpp"

#include <QColor>
#include <QPainter>

RenderWidget::RenderWidget(QWidget *parent)
    : QWidget(parent), frame_(640, 480, QImage::Format_RGBA8888)
{
    setFixedSize(frame_.size());
    frame_.fill(QColor(128, 128, 128));
}

void RenderWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.drawImage(rect(), frame_);
}
