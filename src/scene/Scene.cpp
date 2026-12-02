#include "Scene.hpp"
#include "Obstacles.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace
{
    std::vector<Vec3> ring(int sides, double radius, double height)
    {
        std::vector<Vec3> vertices;
        for (int i = 0; i < sides; ++i)
        {
            const double angle = 2 * std::numbers::pi * i / sides;
            vertices.push_back({radius * std::cos(angle), height, radius * std::sin(angle)});
        }
        return vertices;
    }

    void addWalls(std::vector<Polygon> &faces, const std::vector<Vec3> &lower,
                  const std::vector<Vec3> &upper)
    {
        for (std::size_t i = 0; i < lower.size(); ++i)
        {
            const auto j = (i + 1) % lower.size();
            faces.emplace_back(std::vector<Vec3>{lower[i], upper[i], upper[j], lower[j]});
        }
    }

    Polygon upwardFace(std::vector<Vec3> vertices)
    {
        std::reverse(vertices.begin(), vertices.end());
        return Polygon(vertices);
    }

    std::unique_ptr<Polyhedron> makePlatform()
    {
        const auto bottom = ring(6, 4, -0.30);
        const auto top = ring(6, 4, 0);
        std::vector<Polygon> faces;
        addWalls(faces, bottom, top);
        faces.emplace_back(bottom);
        faces.push_back(upwardFace(top));
        return std::make_unique<Polyhedron>(std::move(faces));
    }

    constexpr double rimHeight = 1.9;
    std::unique_ptr<Polyhedron> makeContainer(int sides, double bottomRadius, double topRadius,
                                              double wallThickness)
    {
        constexpr double baseHeight = 0.01;
        const double floorHeight = baseHeight + wallThickness;
        const double floorFraction = wallThickness / (rimHeight - baseHeight);
        const double radialThickness = wallThickness / std::cos(std::numbers::pi / sides);
        const auto outsideBottom = ring(sides, bottomRadius, baseHeight);
        const auto outsideTop = ring(sides, topRadius, rimHeight);
        const auto insideBottom = ring(sides, std::lerp(bottomRadius, topRadius, floorFraction) - radialThickness, floorHeight);
        const auto insideTop = ring(sides, topRadius - radialThickness, rimHeight);
        std::vector<Polygon> faces;
        addWalls(faces, outsideBottom, outsideTop);
        // Reversing the order makes inner-wall normals point into the cavity.
        addWalls(faces, insideTop, insideBottom);
        faces.emplace_back(outsideBottom);
        faces.push_back(upwardFace(insideBottom));
        for (int i = 0; i < sides; ++i)
        {
            const int j = (i + 1) % sides;
            faces.emplace_back(std::vector<Vec3>{outsideTop[i], insideTop[i], insideTop[j], outsideTop[j]});
        }
        return std::make_unique<Polyhedron>(std::move(faces));
    }
}

Camera Camera::orbited(double radians) const
{
    const Vec3 offset = position - target;
    const double cosine = std::cos(radians);
    const double sine = std::sin(radians);
    Camera camera = *this;
    camera.position = {target.x + offset.x * cosine + offset.z * sine, position.y,
                       target.z - offset.x * sine + offset.z * cosine};
    return camera;
}

Scene makeDemoScene(const SceneParameters &parameters)
{
    const int sides = static_cast<int>(parameters.faces);
    // One world unit is 10 cm.
    const double bottomRadius = parameters.bottomDiameterCm * 0.05;
    const double topRadius = parameters.topDiameterCm * 0.05;
    const double wallThickness = parameters.wallThicknessMm * 0.01;
    const double apothemFactor = std::cos(std::numbers::pi / sides);
    const double clearance = std::min(bottomRadius, topRadius) * apothemFactor - wallThickness;
    const double sphereScale = std::min(1.0, clearance / 0.85);
    const double azimuth = parameters.lightAzimuthDegrees * std::numbers::pi / 180;

    Scene scene{
        .camera = {{5.3, 3.8, 6.6}, {0, 1.25, 0}},
        .light = {{-0.68 * std::sin(azimuth), 0.85, 0.68 * std::cos(azimuth)}, {2.3, 2.2, 2.1}},
        .objects = {},
    };

    scene.objects.push_back({makePlatform(), {.albedo = {0.11, 0.16, 0.22}}});
    scene.objects.push_back({makeContainer(sides, bottomRadius, topRadius, wallThickness),
                             {.specular = 0.22, .shininess = 96, .glass = true, .absorption = {0.7, 0.15, 0.08}}});

    const auto addSphere = [&](Vec3 center, double radius, Material material)
    {
        material.ambient = parameters.sphereAmbient;
        material.diffuse = parameters.sphereDiffuse;
        material.specular = parameters.sphereSpecular;
        center.x *= sphereScale;
        center.z *= sphereScale;
        center.y = rimHeight + center.y * sphereScale;
        scene.objects.push_back({std::make_unique<Sphere>(center, radius * sphereScale), material});
    };

    // Spawn above the rim with enough clearance for the smallest supported opening.
    addSphere({-0.23, 0.58, 0.10}, 0.50, {.albedo = {0.93, 0.17, 0.06}});
    addSphere({0.18, 1.62, -0.17}, 0.43, {.albedo = {0.08, 0.48, 0.94}});
    addSphere({0.26, 2.56, 0.17}, 0.39, {.albedo = {0.95, 0.63, 0.09}});
    addSphere({-0.09, 3.60, 0.02}, 0.51,
              {.shininess = 80, .glass = true, .absorption = {0.12, 0.45, 1.5}});

    scene.camera.target.y = 1.9;
    scene.camera.verticalFovDegrees = 53;
    return scene;
}
