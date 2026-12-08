#pragma once

#include "scene/Scene.hpp"

#include <QElapsedTimer>
#include <QImage>
#include <QProcess>
#include <QString>
#include <QThread>
#include <QWidget>

#include <cstdint>
#include <stop_token>
#include <vector>

class RenderWorker;

class RenderWidget : public QWidget
{
    Q_OBJECT

public:
    explicit RenderWidget(QWidget *parent = nullptr);
    ~RenderWidget() override;
    void startRender(int durationSeconds, int framesPerSecond);
    void resetRender();
    void playVideo();
    void setSceneParameter(double SceneParameters::*parameter, double value);

signals:
    void renderingChanged(bool rendering);
    void frameStarted(int number, int total);
    void frameProgressChanged(int percent);
    void completedFramesChanged(int completed, int total);
    // A negative value means there is no active estimate.
    void etaChanged(double seconds);
    void videoAvailableChanged(bool available);
    void playbackChanged(bool playing);
    void videoError(const QString &message);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void requestFrame();
    void finishFrame(std::vector<std::uint32_t> pixels);

    void failRender(const QString &message);
    void finishPlayback();

    QString videoPath_;
    QProcess player_;
    QThread renderThread_;
    RenderWorker *worker_;
    std::stop_source stop_;
    std::stop_source partialVideoStop_;
    SceneParameters parameters_;
    int frameIndex_ = 0;
    int frameCount_ = 0;
    int framesPerSecond_ = 0;
    QElapsedTimer frameTimer_;
    double averageFrameSeconds_ = 0;
    bool rendering_ = false;
    bool videoReady_ = false;
    std::vector<std::uint32_t> pixels_;
    QImage frame_;
};
