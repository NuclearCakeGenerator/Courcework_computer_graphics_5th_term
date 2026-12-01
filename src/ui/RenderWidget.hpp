#pragma once

#include <QImage>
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
    void advanceFrame();

signals:
    void renderingChanged(bool rendering);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void requestFrame(bool advance);
    void displayFrame(std::vector<std::uint32_t> pixels);

    QThread renderThread_;
    RenderWorker *worker_;
    std::stop_source stop_;
    bool rendering_ = false;
    std::vector<std::uint32_t> pixels_;
    QImage frame_;
};
