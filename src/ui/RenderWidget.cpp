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
    std::vector<std::uint32_t> render(const SceneParameters &parameters, bool advance,
                                      std::stop_token stop,
                                      const SoftwareRenderer::ProgressCallback &onProgress)
    {
        if (!advance)
            simulation_.emplace(makeDemoScene(parameters));

        if (advance)
            simulation_->advanceFrame();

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

void RenderWidget::setSceneParameter(double SceneParameters::*parameter, double value)
{
    parameters_.*parameter = value;
    if (rendering_)
    {
        resetPending_ = true;
        stop_.request_stop();
    }
    else
    {
        requestFrame(false);
    }
}

void RenderWidget::requestFrame(bool advance)
{
    if (rendering_)
        return;

    rendering_ = true;
    stop_ = std::stop_source{};
    QMetaObject::invokeMethod(worker_, [this, worker = worker_, parameters = parameters_, advance, stop = stop_.get_token()]
                              {
            auto pixels = worker->render(parameters, advance, stop, [this, stop](int percent) {
                if (percent == 100 || stop.stop_requested())
                    return;

                QMetaObject::invokeMethod(this, [this, stop, percent] {
                    if (!stop.stop_requested())
                        emit frameProgressChanged(percent);
                }, Qt::QueuedConnection);
            });
            QMetaObject::invokeMethod(this, [this, pixels = std::move(pixels)]() mutable {
                finishFrame(std::move(pixels));
            }, Qt::QueuedConnection); }, Qt::QueuedConnection);
    emit frameProgressChanged(0);
    emit renderingChanged(true);
}

void RenderWidget::finishFrame(std::vector<std::uint32_t> pixels)
{
    rendering_ = false;
    if (std::exchange(resetPending_, false))
    {
        requestFrame(false);
        return;
    }

    frame_ = QImage();
    pixels_ = std::move(pixels);
    frame_ = QImage(reinterpret_cast<const uchar *>(pixels_.data()), frameWidth, frameHeight,
                    frameWidth * sizeof(std::uint32_t), QImage::Format_RGBA8888);
    update();
    emit frameProgressChanged(100);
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
