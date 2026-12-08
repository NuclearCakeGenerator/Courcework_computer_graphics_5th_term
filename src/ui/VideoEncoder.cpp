#include "VideoEncoder.hpp"

#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

#include <utility>

namespace
{
    constexpr int processTimeoutMs = 30000;
    constexpr int cancellationIntervalMs = 100;
}

VideoEncoder::VideoEncoder(QString path) : path_(std::move(path)) {}

VideoEncoder::~VideoEncoder()
{
    if (process_.state() != QProcess::NotRunning)
    {
        process_.kill();
        process_.waitForFinished();
    }

    if (!complete_)
        QFile::remove(path_);
}

QString VideoEncoder::start(int width, int height, int fps)
{
    const auto executable = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    if (executable.isEmpty())
        return QStringLiteral("FFmpeg was not found on PATH.");

    process_.setStandardOutputFile(QProcess::nullDevice());
    process_.start(executable, {QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error"),
                                QStringLiteral("-y"), QStringLiteral("-f"), QStringLiteral("rawvideo"),
                                QStringLiteral("-pixel_format"), QStringLiteral("rgba"),
                                QStringLiteral("-video_size"), QStringLiteral("%1x%2").arg(width).arg(height),
                                QStringLiteral("-framerate"), QString::number(fps),
                                QStringLiteral("-i"), QStringLiteral("pipe:0"),
                                QStringLiteral("-c:v"), QStringLiteral("libx264"),
                                QStringLiteral("-preset"), QStringLiteral("fast"),
                                QStringLiteral("-crf"), QStringLiteral("15"),
                                QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"), path_});

    return process_.waitForStarted(5000) ? QString{} : errorMessage();
}

QString VideoEncoder::appendFrame(std::span<const std::uint32_t> pixels, std::stop_token stop)
{
    const auto *data = reinterpret_cast<const char *>(pixels.data());
    const auto byteCount = static_cast<qint64>(pixels.size_bytes());
    if (process_.state() != QProcess::Running || process_.write(data, byteCount) != byteCount)
        return errorMessage();

    QElapsedTimer timer;
    timer.start();
    while (process_.bytesToWrite() > 0 && !stop.stop_requested())
    {
        if (process_.waitForBytesWritten(cancellationIntervalMs))
            timer.restart();
        else if (process_.state() != QProcess::Running || timer.elapsed() >= processTimeoutMs)
            return errorMessage();
    }
    return {};
}

QString VideoEncoder::finish(std::stop_token stop)
{
    if (complete_ || stop.stop_requested())
        return {};

    process_.closeWriteChannel();
    QElapsedTimer timer;
    timer.start();
    while (process_.state() != QProcess::NotRunning && !stop.stop_requested())
    {
        if (process_.waitForFinished(cancellationIntervalMs))
            break;
        if (timer.elapsed() >= processTimeoutMs)
            return errorMessage();
    }

    if (stop.stop_requested())
        return {};
    if (process_.exitStatus() != QProcess::NormalExit || process_.exitCode() != 0 ||
        QFileInfo(path_).size() == 0)
        return errorMessage();

    complete_ = true;
    return {};
}

QString VideoEncoder::errorMessage()
{
    const auto detail = QString::fromLocal8Bit(process_.readAllStandardError()).trimmed();
    return detail.isEmpty() ? process_.errorString() : detail;
}
