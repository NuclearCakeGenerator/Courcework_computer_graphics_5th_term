#include "MainWindow.hpp"
#include "RenderWidget.hpp"

#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

MainWindow::MainWindow()
{
    setWindowTitle(tr("Падение сфер в стеклянный контейнер"));
    resize(1000, 600);

    auto *content = new QWidget(this);
    setCentralWidget(content);
    auto *layout = new QHBoxLayout(content);
    layout->addWidget(new RenderWidget(content), 1);

    auto *panel = new QWidget(content);
    layout->addWidget(panel);
    auto *controls = new QVBoxLayout(panel);
    controls->setContentsMargins(0, 0, 0, 0);

    const auto addGroup = [panel, controls](const QString &title) {
        auto *group = new QGroupBox(title, panel);
        controls->addWidget(group);
        return new QFormLayout(group);
    };

    const auto addNumber = [this](QFormLayout *form, const QString &label,
                                  double minimum, double maximum, double initial,
                                  double step) {
        auto *field = new QDoubleSpinBox;
        field->setRange(minimum, maximum);
        field->setSingleStep(step);
        field->setValue(initial);
        form->addRow(label, field);
        // connect(field, &QDoubleSpinBox::valueChanged, this, &MainWindow::exitStub);
        return field;
    };

    auto *geometry = addGroup(tr("Контейнер"));
    auto *faces = new QSpinBox;
    faces->setRange(3, 100);
    faces->setValue(6);
    geometry->addRow(tr("Количество граней"), faces);
    // connect(faces, &QSpinBox::valueChanged, this, &MainWindow::exitStub);
    addNumber(geometry, tr("Диаметр дна"), 10, 50, 20, 1);
    addNumber(geometry, tr("Диаметр верха"), 10, 50, 30, 1);
    addNumber(geometry, tr("Толщина стенок"), 0.5, 10, 1, 0.5);

    auto *material = addGroup(tr("Поверхность сфер"));
    addNumber(material, tr("Фоновый коэффициент"), 0, 1, 0.2, 0.05);
    addNumber(material, tr("Диффузный коэффициент"), 0, 1, 0.7, 0.05);
    addNumber(material, tr("Бликовый коэффициент"), 0, 1, 0.5, 0.05);

    auto *lighting = addGroup(tr("Направленный свет"));
    auto *angle = addNumber(lighting, tr("Угол"), 0, 360, 45, 1);
    angle->setSuffix(QStringLiteral("°"));

    auto *start = new QPushButton(tr("Запустить"), panel);
    controls->addWidget(start);
    // connect(start, &QPushButton::clicked, this, &MainWindow::exitStub);
    controls->addStretch();
}

void MainWindow::exitStub()
{
    QCoreApplication::exit(0);
}
