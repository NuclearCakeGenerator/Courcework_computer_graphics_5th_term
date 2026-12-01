#pragma once

#include "simulation/BulletSimulation.hpp"

#include <QImage>
#include <QWidget>

#include <cstdint>
#include <vector>

class RenderWidget : public QWidget
{
public:
    explicit RenderWidget(QWidget *parent = nullptr);
    void advanceFrame();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void renderFrame();

    BulletSimulation simulation_;
    std::vector<std::uint32_t> pixels_;
    QImage frame_;
};
