#include "RenderWidget.hpp"

#include "renderer/SoftwareRenderer.hpp"
#include "scene/Scene.hpp"

#include <QPainter>

#include <utility>

namespace
{
    constexpr int frameWidth = 1280;
    constexpr int frameHeight = 960;
}

RenderWidget::RenderWidget(QWidget *parent)
    : QWidget(parent), simulation_(makeDemoScene())
{
    setFixedSize(frameWidth, frameHeight);
    renderFrame();
}

void RenderWidget::advanceFrame()
{
    simulation_.advanceFrame();
    renderFrame();
}

void RenderWidget::renderFrame()
{
    auto pixels = SoftwareRenderer{}.render(simulation_.scene(), frameWidth, frameHeight);
    frame_ = QImage();
    pixels_ = std::move(pixels);
    frame_ = QImage(reinterpret_cast<const uchar *>(pixels_.data()), frameWidth, frameHeight,
                    frameWidth * sizeof(std::uint32_t), QImage::Format_RGBA8888);
    update();
}

void RenderWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.drawImage(rect(), frame_);
}
