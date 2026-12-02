#include "MainWindow.hpp"
#include "RenderWidget.hpp"

#include <QCoreApplication>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QProgressBar>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

#include <cmath>

MainWindow::MainWindow()
{
    setWindowTitle(tr("Падение сфер в стеклянный контейнер"));
    resize(1000, 600);

    auto *content = new QWidget(this);
    setCentralWidget(content);
    auto *layout = new QHBoxLayout(content);
    auto *viewport = new RenderWidget(content);
    layout->addWidget(viewport, 1);

    auto *panel = new QWidget(content);
    layout->addWidget(panel);
    auto *controls = new QVBoxLayout(panel);
    controls->setContentsMargins(0, 0, 0, 0);

    const auto addGroup = [panel, controls](const QString &title)
    {
        auto *group = new QGroupBox(title, panel);
        controls->addWidget(group);
        return new QFormLayout(group);
    };

    SceneParameters defaults;
    const auto addSlider = [viewport, defaults](QFormLayout *form, const QString &label,
                              double minimum, double maximum, double SceneParameters::*parameter,
                              double step, const QString &suffix = QString())
    {
        auto *row = new QHBoxLayout;
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setAccessibleName(label);
        slider->setMinimumWidth(140);
        slider->setRange(0, std::lround((maximum - minimum) / step));
        slider->setValue(std::lround((defaults.*parameter - minimum) / step));
        auto *value = new QLabel;
        const auto updateValue = [value, minimum, step, suffix](int position)
        {
            value->setText(value->locale().toString(minimum + position * step) + suffix);
        };
        updateValue(slider->value());
        connect(slider, &QSlider::valueChanged, viewport,
                [viewport, updateValue, minimum, step, parameter](int position)
                {
                    updateValue(position);
                    viewport->setSceneParameter(parameter, minimum + position * step);
                });
        row->addWidget(slider, 1);
        row->addWidget(value);
        form->addRow(label, row);
    };

    auto *geometry = addGroup(tr("Контейнер"));
    addSlider(geometry, tr("Количество граней"), 3, 100, &SceneParameters::faces, 1);
    addSlider(geometry, tr("Диаметр дна"), 10, 50, &SceneParameters::bottomDiameterCm, 1, tr(" см"));
    addSlider(geometry, tr("Диаметр верха"), 10, 50, &SceneParameters::topDiameterCm, 1, tr(" см"));
    addSlider(geometry, tr("Толщина стенок"), 0.5, 10, &SceneParameters::wallThicknessMm, 0.5, tr(" мм"));

    auto *material = addGroup(tr("Поверхность сфер"));
    addSlider(material, tr("Фоновый коэффициент"), 0, 1, &SceneParameters::sphereAmbient, 0.05);
    addSlider(material, tr("Диффузный коэффициент"), 0, 1, &SceneParameters::sphereDiffuse, 0.05);
    addSlider(material, tr("Бликовый коэффициент"), 0, 1, &SceneParameters::sphereSpecular, 0.05);

    auto *lighting = addGroup(tr("Направленный свет"));
    addSlider(lighting, tr("Угол"), 0, 360, &SceneParameters::lightAzimuthDegrees, 1, QStringLiteral("°"));

    auto *progress = new QProgressBar(panel);
    progress->setRange(0, 100);
    progress->setValue(0);
    controls->addWidget(progress);
    connect(viewport, &RenderWidget::frameProgressChanged, progress, &QProgressBar::setValue);

    auto *nextFrame = new QPushButton(tr("Следующий кадр"), panel);
    controls->addWidget(nextFrame);
    nextFrame->setEnabled(false);
    connect(viewport, &RenderWidget::renderingChanged, nextFrame,
            [nextFrame](bool rendering) { nextFrame->setEnabled(!rendering); });
    connect(nextFrame, &QPushButton::clicked, viewport, &RenderWidget::advanceFrame);
    controls->addStretch();
}

void MainWindow::exitStub()
{
    QCoreApplication::exit(0);
}
