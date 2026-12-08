#include "RenderWidget.hpp"
#include "VideoEncoder.hpp"

#include "renderer/SoftwareRenderer.hpp"
#include "scene/Scene.hpp"
#include "simulation/BulletSimulation.hpp"

#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QPainter>
#include <QStandardPaths>
#include <QUuid>

#include <limits>
#include <numbers>
#include <optional>
#include <utility>

namespace
{
    constexpr int frameWidth = 1000;
    constexpr int frameHeight = 700;
    constexpr double cameraRadiansPerSecond = std::numbers::pi / 3;
}

struct RenderedFrame
{
    std::vector<std::uint32_t> pixels;
    QString error;
};

class RenderWorker : public QObject
{
public:
    RenderedFrame render(const SceneParameters &parameters, int frameIndex, int framesPerSecond,
                         bool last, const QString &path,
                         std::stop_token stop,
                         const SoftwareRenderer::ProgressCallback &onProgress)
    {
        if (frameIndex == 0)
        {
            writtenFrames_ = 0;
            encoder_.emplace(path);
            if (const auto error = encoder_->start(frameWidth, frameHeight, framesPerSecond); !error.isEmpty())
            {
                abortVideo();
                return {{}, error};
            }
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

        simulation_->trySpawnSphere();
        const auto &scene = simulation_->scene();
        const double seconds = static_cast<double>(frameIndex) / framesPerSecond;
        const auto camera = scene.camera.orbited(cameraRadiansPerSecond * seconds);
        auto pixels = SoftwareRenderer{}.render(scene, camera, frameWidth, frameHeight, stop, onProgress);
        QString error;
        if (!stop.stop_requested())
        {
            error = encoder_->appendFrame(pixels, stop);
            if (error.isEmpty())
                ++writtenFrames_;
        }
        if (last && error.isEmpty() && !stop.stop_requested())
            error = encoder_->finish(stop);
        if (!error.isEmpty())
            abortVideo();
        return {std::move(pixels), std::move(error)};
    }

    std::pair<int, QString> finishPartialVideo(std::stop_token stop)
    {
        int frames = 0;
        QString error;
        if (encoder_ && writtenFrames_ > 0 && !stop.stop_requested())
        {
            error = encoder_->finish(stop);
            if (error.isEmpty() && !stop.stop_requested())
                frames = writtenFrames_;
        }
        abortVideo();
        return {frames, std::move(error)};
    }

    void abortVideo()
    {
        encoder_.reset();
    }

private:
    std::optional<BulletSimulation> simulation_;
    std::optional<VideoEncoder> encoder_;
    int writtenFrames_ = 0;
};

RenderWidget::RenderWidget(QWidget *parent)
    : QWidget(parent), worker_(new RenderWorker)
{
    setFixedSize(frameWidth, frameHeight);

    worker_->moveToThread(&renderThread_);
    connect(&renderThread_, &QThread::finished, worker_, &QObject::deleteLater);
    renderThread_.start();

    player_.setStandardOutputFile(QProcess::nullDevice());
    connect(&player_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error)
            {
        if (error == QProcess::FailedToStart)
        {
            finishPlayback();
            emit videoError(player_.errorString());
        } });
    connect(&player_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status)
            {
        const auto detail = QString::fromLocal8Bit(player_.readAllStandardError()).trimmed();
        finishPlayback();
        if (code != 0 || status != QProcess::NormalExit)
            emit videoError(detail.isEmpty() ? player_.errorString() : detail); });
}

RenderWidget::~RenderWidget()
{
    player_.disconnect(this);
    if (player_.state() != QProcess::NotRunning)
    {
        player_.kill();
        player_.waitForFinished();
    }

    stop_.request_stop();
    partialVideoStop_.request_stop();
    renderThread_.quit();
    renderThread_.wait();
}

void RenderWidget::startRender(int durationSeconds, int framesPerSecond)
{
    if (rendering_ || player_.state() != QProcess::NotRunning || durationSeconds < 1 || durationSeconds > 3600 ||
        framesPerSecond < 1 || framesPerSecond > BulletSimulation::stepsPerSecond)
        return;

    const auto videoName = QStringLiteral("render-%1.mp4").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    videoPath_ = QDir(QCoreApplication::applicationDirPath()).filePath(videoName);
    videoReady_ = false;
    partialVideoStop_.request_stop();
    partialVideoStop_ = std::stop_source{};
    emit videoAvailableChanged(false);
    frameIndex_ = 0;
    frameCount_ = durationSeconds * framesPerSecond;
    framesPerSecond_ = framesPerSecond;
    rendering_ = true;
    stop_ = std::stop_source{};
    frame_ = QImage();
    pixels_.clear();
    update();
    emit renderingChanged(true);
    emit completedFramesChanged(0, frameCount_);
    emit etaChanged(std::numeric_limits<double>::infinity());
    requestFrame();
}

void RenderWidget::resetRender()
{
    if (!rendering_)
        return;

    stop_.request_stop();
    QMetaObject::invokeMethod(worker_, [this, worker = worker_, stop = partialVideoStop_.get_token()]
                              {
            auto [frames, error] = worker->finishPartialVideo(stop);
            QMetaObject::invokeMethod(this, [this, stop, frames, error = std::move(error)]
            {
                if (stop.stop_requested())
                    return;
                emit completedFramesChanged(frames, frameCount_);
                videoReady_ = frames > 0;
                emit videoAvailableChanged(videoReady_);
                if (!error.isEmpty())
                    emit videoError(error);
            }, Qt::QueuedConnection); }, Qt::QueuedConnection);
    rendering_ = false;
    emit frameProgressChanged(0);
    emit etaChanged(-1);
    emit renderingChanged(false);
}

void RenderWidget::playVideo()
{
    if (!videoReady_ || player_.state() != QProcess::NotRunning)
        return;

    const auto executable = QStandardPaths::findExecutable(QStringLiteral("ffplay"));
    if (executable.isEmpty())
    {
        emit videoError(tr("FFplay is missing from PATH."));
        return;
    }

    emit playbackChanged(true);
    emit videoAvailableChanged(false);
    player_.start(executable, {QStringLiteral("-loop"), QStringLiteral("-1"), QStringLiteral("-an"), QStringLiteral("-loglevel"), QStringLiteral("error"),
                               QStringLiteral("-window_title"), tr("Падение сфер"), videoPath_});
}

void RenderWidget::finishPlayback()
{
    emit playbackChanged(false);
    emit videoAvailableChanged(videoReady_);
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
    frameTimer_.start();

    QMetaObject::invokeMethod(worker_, [this, worker = worker_, parameters = parameters_, index = frameIndex_, fps = framesPerSecond_, last = frameIndex_ + 1 == frameCount_, path = videoPath_, stop = stop_.get_token()]
                              {
            if (stop.stop_requested())
                return;

            auto result = worker->render(parameters, index, fps, last, path, stop, [this, stop](int percent) {
                if (percent == 100 || stop.stop_requested())
                    return;

                QMetaObject::invokeMethod(this, [this, stop, percent] {
                    if (!stop.stop_requested())
                        emit frameProgressChanged(percent);
                }, Qt::QueuedConnection);
            });
            QMetaObject::invokeMethod(this, [this, stop, result = std::move(result)]() mutable {
                if (stop.stop_requested())
                    return;
                if (result.error.isEmpty())
                    finishFrame(std::move(result.pixels));
                else
                    failRender(result.error);
            }, Qt::QueuedConnection); }, Qt::QueuedConnection);
}

void RenderWidget::failRender(const QString &message)
{
    rendering_ = false;
    emit etaChanged(-1);
    emit renderingChanged(false);
    emit videoError(message);
}

void RenderWidget::finishFrame(std::vector<std::uint32_t> pixels)
{
    constexpr double sampleWeight = 0.25;
    const double frameSeconds = frameTimer_.nsecsElapsed() / 1e9;
    averageFrameSeconds_ = frameIndex_ == 0 ? frameSeconds : sampleWeight * frameSeconds + (1 - sampleWeight) * averageFrameSeconds_;

    frame_ = QImage();
    pixels_ = std::move(pixels);
    frame_ = QImage(reinterpret_cast<const uchar *>(pixels_.data()), frameWidth, frameHeight,
                    frameWidth * sizeof(std::uint32_t), QImage::Format_RGBA8888);
    update();
    emit frameProgressChanged(100);
    ++frameIndex_;
    emit completedFramesChanged(frameIndex_, frameCount_);
    const int remainingFrames = frameCount_ - frameIndex_;
    emit etaChanged(remainingFrames == 0 ? 0 : averageFrameSeconds_ * remainingFrames);
    if (frameIndex_ < frameCount_)
    {
        requestFrame();
    }
    else
    {
        rendering_ = false;
        videoReady_ = true;
        emit renderingChanged(false);
        emit videoAvailableChanged(true);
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
