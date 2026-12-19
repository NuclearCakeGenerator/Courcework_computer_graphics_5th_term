#include "Benchmark.hpp"

#include "renderer/SoftwareRenderer.hpp"
#include "scene/Obstacles.hpp"
#include "scene/Scene.hpp"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QImage>
#include <QSaveFile>
#include <QSysInfo>
#include <QTextStream>

#include <algorithm>
#include <chrono>
#include <thread>
#include <utility>
#include <vector>

namespace
{
    constexpr int width = 1000;
    constexpr int height = 700;
    constexpr int slicesPerWorker = 8;

    Scene benchmarkScene()
    {
        SceneParameters parameters;
        parameters.faces = 6;
        parameters.bottomDiameterCm = 20;
        parameters.topDiameterCm = 30;
        parameters.wallThicknessMm = 10;
        parameters.lightAltitudeDegrees = 45;
        auto scene = makeDemoScene(parameters);
        scene.camera = {{8, 4, 0}, {0, 1.25, 0}, {0, 1, 0}, 50};
        scene.objects.push_back({std::make_unique<Sphere>(Vec3{0, 0.65, 0}, 0.35),
                                 {.albedo = {0.8, 0.25, 0.1}}});
        scene.objects.push_back({std::make_unique<Sphere>(Vec3{0, 2.4, 0}, 0.45),
                                 {.glass = true, .refractiveIndex = 1.5, .absorption = {0.2, 0.4, 0.8}}});
        return scene;
    }

    QString csvString(QString value)
    {
        return QStringLiteral("\"") + value.replace(QStringLiteral("\""), QStringLiteral("\"\"")) + QStringLiteral("\"");
    }
}

int runBenchmark(const QDateTime &startedAt)
{
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Measure the fixed scene's frame generation time."));
    parser.addHelpOption();
    parser.addOption({QStringLiteral("benchmark"), QStringLiteral("Run without the GUI.")});
    const QCommandLineOption depthOption("depth", "Maximum glass ray depth.", "number", "8");
    const QCommandLineOption warmupsOption("warmups", "Number of warm-up renders.", "number", "1");
    const QCommandLineOption samplesOption("samples", "Number of measured renders.", "number", "10");
    const QCommandLineOption workersOption("workers", "Number of rendering workers.", "number", "1");
    parser.addOptions({depthOption, warmupsOption, samplesOption, workersOption});
    parser.process(*QCoreApplication::instance());

    bool depthOk, warmupsOk, samplesOk, workersOk;
    const int depth = parser.value(depthOption).toInt(&depthOk);
    const int warmups = parser.value(warmupsOption).toInt(&warmupsOk);
    const int samples = parser.value(samplesOption).toInt(&samplesOk);
    const int workers = parser.value(workersOption).toInt(&workersOk);
    QTextStream out(stdout);
    QTextStream err(stderr);
    if (!depthOk || !warmupsOk || !samplesOk || !workersOk || depth < 0 ||
        warmups < 0 || samples < 1 || workers < 1 || workers > height ||
        !parser.positionalArguments().isEmpty())
    {
        err << "Invalid parameters: depth/warmups >= 0, samples >= 1, workers in [1,700].\n";
        return 1;
    }

    const auto scene = benchmarkScene();
    const SoftwareRenderer renderer(static_cast<unsigned>(workers), slicesPerWorker, depth);
    const auto render = [&](std::vector<std::uint32_t> *capturedFrame = nullptr)
    {
        const auto start = std::chrono::steady_clock::now();
        auto pixels = renderer.render(scene, width, height);
        const auto end = std::chrono::steady_clock::now();
        if (capturedFrame)
            *capturedFrame = std::move(pixels);
        return std::chrono::duration<double, std::milli>(end - start).count();
    };

    const QDir workingDirectory = QDir::current();
    if (!workingDirectory.mkpath(QStringLiteral("benchmark_raw")))
    {
        err << "Failed to create benchmark_raw directory." << Qt::endl;
        return 1;
    }
    const QString path = workingDirectory.filePath(QStringLiteral("benchmark_raw/benchmark-depth-%1.csv").arg(depth));
    out << "Started: " << startedAt.toString(Qt::ISODateWithMs) << "\n"
        << "Scene: fixed, 1000x700; depth: " << depth << "; workers: " << workers
        << "; warmups: " << warmups << "; samples: " << samples << "\n"
        << "Build: " << BENCHMARK_BUILD_TYPE << "; compiler: " << BENCHMARK_COMPILER
        << "; OS: " << QSysInfo::prettyProductName() << "; architecture: "
        << QSysInfo::currentCpuArchitecture() << "; logical CPUs: " << std::thread::hardware_concurrency()
        << Qt::endl;

    for (int i = 0; i < warmups; ++i)
        out << "Warm-up " << i + 1 << ": " << render() << " ms" << Qt::endl;

    std::vector<double> times;
    std::vector<std::uint32_t> capturedFrame;
    times.reserve(samples);
    for (int i = 0; i < samples; ++i)
    {
        times.push_back(render(i == samples - 1 ? &capturedFrame : nullptr));
        out << "Sample " << i + 1 << ": " << times.back() << " ms" << Qt::endl;
    }

    auto sorted = times;
    std::sort(sorted.begin(), sorted.end());
    const double median = samples % 2 ? sorted[samples / 2]
                                      : (sorted[samples / 2 - 1] + sorted[samples / 2]) / 2;

    const QString scenePath = workingDirectory.filePath(QStringLiteral("benchmark_raw/scene.png"));
    if (capturedFrame.size() != static_cast<std::size_t>(width) * height)
    {
        err << "Invalid rendered frame size." << Qt::endl;
        return 1;
    }
    const QImage sceneImage(reinterpret_cast<const uchar *>(capturedFrame.data()), width, height,
                            width * sizeof(std::uint32_t), QImage::Format_RGBA8888);
    QSaveFile sceneFile(scenePath);
    if (!sceneFile.open(QIODevice::WriteOnly) || !sceneImage.save(&sceneFile, "PNG") || !sceneFile.commit())
    {
        err << "Failed to save scene image: " << scenePath << Qt::endl;
        return 1;
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        err << file.errorString() << Qt::endl;
        return 1;
    }
    QTextStream csv(&file);
    csv.setRealNumberNotation(QTextStream::FixedNotation);
    csv.setRealNumberPrecision(6);
    csv << "started_at,depth,workers,warmups,sample_count,width,height,slices_per_worker,build,compiler,os,cpu_arch,logical_cpus,sample,elapsed_ms,min_ms,median_ms,max_ms\n";
    for (int i = 0; i < samples; ++i)
    {
        csv << csvString(startedAt.toString(Qt::ISODateWithMs)) << ',' << depth << ',' << workers << ','
            << warmups << ',' << samples << ',' << width << ',' << height << ',' << slicesPerWorker << ','
            << csvString(QStringLiteral(BENCHMARK_BUILD_TYPE)) << ',' << csvString(QStringLiteral(BENCHMARK_COMPILER))
            << ',' << csvString(QSysInfo::prettyProductName()) << ',' << csvString(QSysInfo::currentCpuArchitecture())
            << ',' << std::thread::hardware_concurrency() << ',' << i + 1 << ',' << times[i]
            << ',' << sorted.front() << ',' << median << ',' << sorted.back() << '\n';
    }
    csv.flush();
    if (csv.status() != QTextStream::Ok || !file.commit())
    {
        err << "Failed to write " << path << ": " << file.errorString() << Qt::endl;
        return 1;
    }
    out << "Min: " << sorted.front() << " ms; median: " << median << " ms; max: "
        << sorted.back() << " ms\nCSV: " << path << "\nScene: " << scenePath << Qt::endl;
    return 0;
}
