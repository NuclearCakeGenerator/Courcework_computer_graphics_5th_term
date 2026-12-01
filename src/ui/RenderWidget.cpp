#include "RenderWidget.hpp"

#include "renderer/SoftwareRenderer.hpp"
#include "scene/Scene.hpp"
#include "simulation/BulletSimulation.hpp"

#include <QColor>
#include <QPainter>

#include <optional>
#include <utility>

namespace
{
    constexpr int frameWidth = 1280;
    constexpr int frameHeight = 960;
}

class RenderWorker : public QObject
{
public:
    std::vector<std::uint32_t> render(bool advance, std::stop_token stop)
    {
        if (!simulation_)
            simulation_.emplace(makeDemoScene());

        if (advance)
            simulation_->advanceFrame();

        return SoftwareRenderer{}.render(simulation_->scene(), frameWidth, frameHeight, stop);
    }

private:
    std::optional<BulletSimulation> simulation_;
};

RenderWidget::RenderWidget(QWidget *parent)
    : QWidget(parent), worker_(new RenderWorker)
{
    setFixedSize(frameWidth, frameHeight);

    worker_->moveToThread(&renderThread_);
    connect(&renderThread_, &QThread::finished, worker_, &QObject::deleteLater);
    renderThread_.start();
    requestFrame(false);
}

RenderWidget::~RenderWidget()
{
    stop_.request_stop();
    renderThread_.quit();
    renderThread_.wait();
}

void RenderWidget::advanceFrame()
{
    requestFrame(true);
}

void RenderWidget::requestFrame(bool advance)
{
    if (rendering_)
        return;

    rendering_ = true;
    const auto stop = stop_.get_token();
    QMetaObject::invokeMethod(worker_, [this, worker = worker_, advance, stop]
                              {
        auto pixels = worker->render(advance, stop);
        if (!pixels.empty() && !stop.stop_requested())
        {
            QMetaObject::invokeMethod(this, [this, pixels = std::move(pixels)]() mutable {
                displayFrame(std::move(pixels));
            }, Qt::QueuedConnection);
        } }, Qt::QueuedConnection);
    emit renderingChanged(true);
}

void RenderWidget::displayFrame(std::vector<std::uint32_t> pixels)
{
    frame_ = QImage();
    pixels_ = std::move(pixels);
    frame_ = QImage(reinterpret_cast<const uchar *>(pixels_.data()), frameWidth, frameHeight,
                    frameWidth * sizeof(std::uint32_t), QImage::Format_RGBA8888);
    update();
    rendering_ = false;
    emit renderingChanged(false);
}

void RenderWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    if (frame_.isNull())
        painter.fillRect(rect(), QColor(128, 128, 128));
    else
        painter.drawImage(rect(), frame_);
}
