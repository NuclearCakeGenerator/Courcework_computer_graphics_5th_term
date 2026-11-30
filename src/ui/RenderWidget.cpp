#include "RenderWidget.hpp"

#include "renderer/SoftwareRenderer.hpp"
#include "scene/Scene.hpp"

#include <QPainter>

namespace
{
constexpr int frameWidth = 1280;
constexpr int frameHeight = 960;
}

RenderWidget::RenderWidget(QWidget *parent)
    : QWidget(parent),
      pixels_(SoftwareRenderer{}.render(makeDemoScene(), frameWidth, frameHeight)),
      frame_(reinterpret_cast<const uchar *>(pixels_.data()), frameWidth, frameHeight,
             frameWidth * sizeof(std::uint32_t), QImage::Format_RGBA8888)
{
    setFixedSize(frame_.size());
}

void RenderWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.drawImage(rect(), frame_);
}
