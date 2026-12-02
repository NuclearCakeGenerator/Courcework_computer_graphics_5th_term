#pragma once

#include <QProcess>

#include <cstdint>
#include <span>
#include <stop_token>

class VideoEncoder
{
public:
    explicit VideoEncoder(QString path);
    ~VideoEncoder();

    QString start(int width, int height, int fps);
    QString appendFrame(std::span<const std::uint32_t> pixels, std::stop_token stop);
    QString finish(std::stop_token stop);

private:
    QString errorMessage();

    QString path_;
    QProcess process_;
    bool complete_ = false;
};
