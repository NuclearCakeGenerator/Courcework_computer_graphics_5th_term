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
    constexpr int frameWidth = 1000;
    constexpr int frameHeight = 700;
}

class RenderWorker : public QObject
{
public:
    std::vector<std::uint32_t> render(const SceneParameters &parameters, int frameIndex, int framesPerSecond,
                                      std::stop_token stop,
                                      const SoftwareRenderer::ProgressCallback &onProgress)
    {
        if (frameIndex == 0)
        {
            simulation_.emplace(makeDemoScene(parameters));
        }
        else
        {
            // Derive the target tick from the frame index to avoid accumulating rounding error.
            const auto physicsTick = [framesPerSecond](std::int64_t index)
            {
                return index * BulletSimulation::stepsPerSecond / framesPerSecond;
            };
            const int steps = static_cast<int>(physicsTick(frameIndex) - physicsTick(frameIndex - 1));
            simulation_->advanceFrame(steps);
        }

        return SoftwareRenderer{}.render(simulation_->scene(), frameWidth, frameHeight, stop, onProgress);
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
}

RenderWidget::~RenderWidget()
{
    stop_.request_stop();
    renderThread_.quit();
    renderThread_.wait();
}

void RenderWidget::startRender(int durationSeconds, int framesPerSecond)
{
    if (rendering_ || durationSeconds < 1 || durationSeconds > 3600 ||
        framesPerSecond < 1 || framesPerSecond > BulletSimulation::stepsPerSecond)
        return;

    frameIndex_ = 0;
    frameCount_ = durationSeconds * framesPerSecond;
    framesPerSecond_ = framesPerSecond;
    rendering_ = true;
    stop_ = std::stop_source{};
    frame_ = QImage();
    pixels_.clear();
    update();
    emit renderingChanged(true);
    requestFrame();
}

void RenderWidget::resetRender()
{
    if (!rendering_)
        return;

    stop_.request_stop();
    rendering_ = false;
    emit frameProgressChanged(0);
    emit renderingChanged(false);
}

void RenderWidget::setSceneParameter(double SceneParameters::*parameter, double value)
{
    if (!rendering_)
        parameters_.*parameter = value;
}

void RenderWidget::requestFrame()
{
    emit frameStarted(frameIndex_ + 1, frameCount_);
    emit frameProgressChanged(0);

    QMetaObject::invokeMethod(worker_, [this, worker = worker_, parameters = parameters_, index = frameIndex_, fps = framesPerSecond_, stop = stop_.get_token()]
                              {
            if (stop.stop_requested())
                return;

            auto pixels = worker->render(parameters, index, fps, stop, [this, stop](int percent) {
                if (percent == 100 || stop.stop_requested())
                    return;

                QMetaObject::invokeMethod(this, [this, stop, percent] {
                    if (!stop.stop_requested())
                        emit frameProgressChanged(percent);
                }, Qt::QueuedConnection);
            });
            QMetaObject::invokeMethod(this, [this, stop, pixels = std::move(pixels)]() mutable {
                if (!stop.stop_requested())
                    finishFrame(std::move(pixels));
            }, Qt::QueuedConnection); }, Qt::QueuedConnection);
}

void RenderWidget::finishFrame(std::vector<std::uint32_t> pixels)
{
    frame_ = QImage();
    pixels_ = std::move(pixels);
    frame_ = QImage(reinterpret_cast<const uchar *>(pixels_.data()), frameWidth, frameHeight,
                    frameWidth * sizeof(std::uint32_t), QImage::Format_RGBA8888);
    update();
    emit frameProgressChanged(100);
    ++frameIndex_;
    if (frameIndex_ < frameCount_)
    {
        requestFrame();
    }
    else
    {
        rendering_ = false;
        emit renderingChanged(false);
    }
}

void RenderWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    if (frame_.isNull())
        painter.fillRect(rect(), QColor(128, 128, 128));
    else
        painter.drawImage(rect(), frame_);
}
