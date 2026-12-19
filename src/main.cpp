#include "ui/MainWindow.hpp"
#include "tests/VisualTests.hpp"
#include "research/Benchmark.hpp"

#include <QApplication>
#include <QDateTime>

#include <string_view>

int main(int argc, char *argv[])
{
    const auto startedAt = QDateTime::currentDateTime();
    for (int i = 1; i < argc; ++i)
    {
        if (std::string_view(argv[i]) == "--benchmark")
        {
            QCoreApplication app(argc, argv);
            return runBenchmark(startedAt);
        }
        if (std::string_view(argv[i]) == "--visual-test")
        {
            QCoreApplication app(argc, argv);
            return runVisualTests(startedAt);
        }
    }

    QApplication app(argc, argv);
    MainWindow window;
    window.show();
    return app.exec();
}
