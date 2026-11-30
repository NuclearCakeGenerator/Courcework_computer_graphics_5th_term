#pragma once

#include <QImage>
#include <QWidget>

#include <cstdint>
#include <vector>

class RenderWidget : public QWidget
{
public:
    explicit RenderWidget(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    const std::vector<std::uint32_t> pixels_;
    QImage frame_;
};
