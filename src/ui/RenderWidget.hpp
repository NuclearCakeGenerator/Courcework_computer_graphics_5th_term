#pragma once

#include <QImage>
#include <QWidget>

class RenderWidget : public QWidget
{
public:
    explicit RenderWidget(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QImage frame_;
};
