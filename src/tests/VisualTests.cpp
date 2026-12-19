#include "VisualTests.hpp"

#include "renderer/SoftwareRenderer.hpp"
#include "scene/Obstacles.hpp"
#include "scene/Scene.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QImage>

#include <array>
#include <memory>
#include <vector>

namespace
{
    constexpr int width = 1000;
    constexpr int height = 700;

    Scene frontView()
    {
        Scene scene;
        scene.camera = {{0, 0, 6}, {0, 0, 0}, {0, 1, 0}, 40};
        scene.light = {{-0.5, 1, 1}, {2, 2, 2}};
        return scene;
    }

    void addSphere(Scene &scene, Vec3 center, double radius, Material material)
    {
        scene.objects.push_back({std::make_unique<Sphere>(center, radius), material});
    }

    Scene visibilityScene()
    {
        auto scene = frontView();
        // Both centers project to the same pixel, but the farther sphere has a visible rim.
        addSphere(scene, {0, 0, -2.6}, 1.6, {.albedo = {0.05, 0.3, 0.95}});
        addSphere(scene, {0, 0, 0}, 0.8, {.albedo = {0.95, 0.08, 0.04}});
        return scene;
    }

    Scene shadowScene()
    {
        auto scene = makeDemoScene();
        scene.objects.pop_back(); // Keep only the opaque platform.
        scene.camera = {{6, 6, 7}, {0, 0.5, 0}, {0, 1, 0}, 50};
        scene.light = {{1, 1, 0}, {2, 2, 2}};
        addSphere(scene, {0, 1.2, 0}, 0.6, {.albedo = {0.85, 0.3, 0.1}});
        return scene;
    }

    Scene refractionScene(bool withGlass)
    {
        auto scene = frontView();
        // The vertical colored stripes give a fixed reference for image distortion.
        const std::array<Vec3, 4> colors = {{{0.9, 0.1, 0.1}, {0.1, 0.8, 0.2},
                                             {0.1, 0.3, 0.95}, {0.95, 0.8, 0.1}}};
        for (std::size_t i = 0; i < colors.size(); ++i)
        {
            const double left = -2.5 + static_cast<double>(i) * 1.0;
            const double right = left + 1.0;
            scene.objects.push_back({
                std::make_unique<Polygon>(std::vector<Vec3>{{left, -1.3, -2.0}, {right, -1.3, -2.0},
                                                          {right, 1.3, -2.0}, {left, 1.3, -2.0}}),
                {.albedo = colors[i], .ambient = 0.4, .diffuse = 0.6, .specular = 0}});
        }
        if (withGlass)
        {
            addSphere(scene, {-0.5, 0, 0}, 0.85,
                      {.specular = 0.1, .shininess = 80, .glass = true,
                       .absorption = {0.1, 0.95, 0.95}});
        }

        // Its direct view stays clear of the glass at every recursion depth.
        addSphere(scene, {1.35, -0.4, 0}, 0.4, {.albedo = {0.9, 0.3, 0.08}});
        return scene;
    }

    bool saveFrame(const Scene &scene, const QDir &directory, const QString &prefix,
                   const QString &testName, int caseNumber = 0, int depth = 8)
    {
        QString fileName = prefix + QStringLiteral("-") + testName;
        if (caseNumber > 0)
            fileName += QStringLiteral("-%1").arg(caseNumber);

        const auto filePath = directory.filePath(fileName + QStringLiteral(".bmp"));
        const auto pixels = SoftwareRenderer{0, 8, depth}.render(scene, width, height);
        if (pixels.size() != static_cast<std::size_t>(width) * height)
        {
            qCritical().noquote() << "Failed to render" << filePath;
            return false;
        }

        const QImage image(reinterpret_cast<const uchar *>(pixels.data()), width, height,
                           width * sizeof(std::uint32_t), QImage::Format_RGBA8888);
        if (!image.save(filePath, "BMP"))
        {
            qCritical().noquote() << "Failed to save" << filePath;
            return false;
        }

        qInfo().noquote() << filePath;
        return true;
    }
}

int runVisualTests(const QDateTime &startedAt)
{
    const QDir directory(QCoreApplication::applicationDirPath());
    const QString prefix = startedAt.toString(QStringLiteral("yyyy-MM-dd_HH-mm-ss-zzz"));
    bool success = true;

    success &= saveFrame(visibilityScene(), directory, prefix, QStringLiteral("visibility"));
    success &= saveFrame(shadowScene(), directory, prefix, QStringLiteral("shadow"));
    // success &= saveFrame(refractionScene(false), directory, prefix, QStringLiteral("refraction"), 1);

    const auto glass = refractionScene(true);
    success &= saveFrame(glass, directory, prefix, QStringLiteral("refraction"));
    success &= saveFrame(glass, directory, prefix, QStringLiteral("depth"), 1, 0);
    success &= saveFrame(glass, directory, prefix, QStringLiteral("depth"), 2, 1);
    success &= saveFrame(glass, directory, prefix, QStringLiteral("depth"), 3, 2);

    int caseNumber = 1;
    for (int sides : {3, 6})
    {
        for (double wallThickness : {5.0, 25.0})
        {
            SceneParameters parameters;
            parameters.faces = sides;
            parameters.wallThicknessMm = wallThickness;
            auto scene = makeDemoScene(parameters);
            scene.camera.position = {5, 5, 5};
            success &= saveFrame(scene, directory, prefix, QStringLiteral("container"), caseNumber++);
        }
    }

    return success ? 0 : 1;
}
