#include "MainWindow.hpp"
#include "RenderWidget.hpp"
#include "simulation/BulletSimulation.hpp"

#include <QCoreApplication>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

#include <cmath>
#include <limits>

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
    addSlider(geometry, tr("Внутренний диаметр дна"), 10, 50, &SceneParameters::bottomDiameterCm, 1, tr(" см"));
    addSlider(geometry, tr("Внутренний диаметр верха"), 10, 50, &SceneParameters::topDiameterCm, 1, tr(" см"));
    addSlider(geometry, tr("Толщина стенок"), 0.5, 30, &SceneParameters::wallThicknessMm, 0.5, tr(" мм"));

    auto *material = addGroup(tr("Поверхность сфер"));
    addSlider(material, tr("Фоновый коэффициент"), 0, 1, &SceneParameters::sphereAmbient, 0.05);
    addSlider(material, tr("Диффузный коэффициент"), 0, 1, &SceneParameters::sphereDiffuse, 0.05);
    addSlider(material, tr("Бликовый коэффициент"), 0, 1, &SceneParameters::sphereSpecular, 0.05);

    auto *lighting = addGroup(tr("Направленный свет"));
    addSlider(lighting, tr("Угол над горизонтом"), 0, 90, &SceneParameters::lightAltitudeDegrees, 1, QStringLiteral("°"));

    auto *video = addGroup(tr("Видео"));
    auto *duration = new QSpinBox;
    duration->setRange(1, 3600);
    duration->setValue(3);
    duration->setSuffix(tr(" с"));
    video->addRow(tr("Длительность"), duration);

    auto *fps = new QSpinBox;
    fps->setRange(1, BulletSimulation::stepsPerSecond);
    fps->setValue(30);
    video->addRow(tr("Кадров в секунду"), fps);

    auto *frameCount = new QLabel;
    const auto updateFrameCount = [this, duration, fps, frameCount]
    {
        frameCount->setText(locale().toString(duration->value() * fps->value()));
    };
    connect(duration, &QSpinBox::valueChanged, frameCount, updateFrameCount);
    connect(fps, &QSpinBox::valueChanged, frameCount, updateFrameCount);
    updateFrameCount();
    video->addRow(tr("Всего кадров"), frameCount);

    auto *frameProgress = new QProgressBar(panel);
    frameProgress->setAccessibleName(tr("Текущий кадр"));
    frameProgress->setFormat(tr("Текущий кадр — %p%"));
    frameProgress->setRange(0, 100);
    frameProgress->setValue(0);
    controls->addWidget(frameProgress);
    connect(viewport, &RenderWidget::frameProgressChanged, frameProgress, &QProgressBar::setValue);

    auto *completedFrames = new QProgressBar(panel);
    completedFrames->setAccessibleName(tr("Готовые кадры"));
    completedFrames->setRange(0, duration->value() * fps->value());
    completedFrames->setValue(0);
    completedFrames->setFormat(tr("Готовые кадры — %v из %m"));
    controls->addWidget(completedFrames);
    const auto updatePendingTotal = [completedFrames, duration, fps]
    {
        if (completedFrames->value() == 0)
            completedFrames->setMaximum(duration->value() * fps->value());
    };
    connect(duration, &QSpinBox::valueChanged, completedFrames, updatePendingTotal);
    connect(fps, &QSpinBox::valueChanged, completedFrames, updatePendingTotal);
    connect(viewport, &RenderWidget::completedFramesChanged, completedFrames,
            [completedFrames](int completed, int total)
            {
                completedFrames->setRange(0, total);
                completedFrames->setValue(completed);
            });

    const auto etaLabel = [this](const QString &value)
    { return tr("Осталось времени — %1").arg(value); };
    auto *eta = new QLabel(etaLabel(QStringLiteral("—")), panel);
    controls->addWidget(eta);
    connect(viewport, &RenderWidget::etaChanged, eta, [this, eta, etaLabel](double seconds)
            {
        QString value;
        if (!std::isfinite(seconds))
            value = QStringLiteral("∞");
        else if (seconds < 0)
            value = QStringLiteral("—");
        else if (std::ceil(seconds) >= static_cast<double>(std::numeric_limits<qint64>::max()))
            value = tr("%1 с").arg(locale().toString(seconds, 'g', 4));
        else
        {
            const auto total = static_cast<qint64>(std::ceil(seconds));
            value = QStringLiteral("%1:%2:%3")
                .arg(total / 3600, 2, 10, QLatin1Char('0'))
                .arg((total / 60) % 60, 2, 10, QLatin1Char('0'))
                .arg(total % 60, 2, 10, QLatin1Char('0'));
        }
        eta->setText(etaLabel(value)); });

    auto *start = new QPushButton(tr("Начать рендеринг"), panel);
    controls->addWidget(start);
    connect(start, &QPushButton::clicked, viewport, [viewport, duration, fps]
            { viewport->startRender(duration->value(), fps->value()); });

    auto *reset = new QPushButton(tr("Стоп"), panel);
    reset->setEnabled(false);
    controls->addWidget(reset);
    connect(reset, &QPushButton::clicked, viewport, &RenderWidget::resetRender);
    connect(viewport, &RenderWidget::renderingChanged, reset, &QPushButton::setEnabled);

    for (auto *form : {geometry, material, lighting, video})
    {
        auto *group = form->parentWidget();
        connect(viewport, &RenderWidget::renderingChanged, group,
                [group](bool rendering)
                { group->setEnabled(!rendering); });
    }
    connect(viewport, &RenderWidget::renderingChanged, start,
            [start](bool rendering)
            { start->setEnabled(!rendering); });
    auto *play = new QPushButton(tr("Воспроизвести видео"), panel);
    play->setEnabled(false);
    controls->addWidget(play);
    connect(play, &QPushButton::clicked, viewport, &RenderWidget::playVideo);
    connect(viewport, &RenderWidget::videoAvailableChanged, play, &QPushButton::setEnabled);
    connect(viewport, &RenderWidget::playbackChanged, start,
            [start](bool playing)
            { start->setEnabled(!playing); });
    connect(viewport, &RenderWidget::videoError, this, [this](const QString &message)
            { QMessageBox::warning(this, tr("Ошибка видео"), message); });
    controls->addStretch();
}

void MainWindow::exitStub()
{
    QCoreApplication::exit(0);
}
