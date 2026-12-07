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

    constexpr double baseHeight = 0.01;
    constexpr double rimHeight = 1.9;
    std::unique_ptr<Polyhedron> makeContainer(int sides, double bottomRadius, double topRadius,
                                              double wallThickness)
    {
        const double floorHeight = baseHeight + wallThickness;
        const double radialThickness = wallThickness / std::cos(std::numbers::pi / sides);
        // Keep the inner and outer walls parallel, extending the outer wall down to the base.
        const double slope = (topRadius - bottomRadius) / (rimHeight - floorHeight);
        const auto outsideBottom = ring(sides, bottomRadius + radialThickness - slope * wallThickness, baseHeight);
        const auto outsideTop = ring(sides, topRadius + radialThickness, rimHeight);
        const auto insideBottom = ring(sides, bottomRadius, floorHeight);
        const auto insideTop = ring(sides, topRadius, rimHeight);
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
    const double clearance = std::min(bottomRadius, topRadius) * apothemFactor;
    const double altitude = parameters.lightAltitudeDegrees * std::numbers::pi / 180;

    Scene scene{
        .camera = {.position = {8, 4, 0}, .target = {0, 1.25, 0}, .verticalFovDegrees = 50},
        .light = {{0, std::sin(altitude), std::cos(altitude)}, {2, 2, 2}},
        .objects = {},
    };

    scene.objects.push_back({makePlatform(), {.albedo = {0.11, 0.16, 0.22}}});
    scene.objects.push_back({makeContainer(sides, bottomRadius, topRadius, wallThickness),
                             {.specular = 0.22, .shininess = 96, .glass = true, .absorption = {0.7, 0.15, 0.08}}});

    auto &spawn = scene.sphereSpawn;
    spawn.maxRadius = 0.95 * clearance;
    spawn.offsetRadius = topRadius + spawn.maxRadius;
    spawn.material.ambient = parameters.sphereAmbient;
    spawn.material.diffuse = parameters.sphereDiffuse;
    spawn.material.specular = parameters.sphereSpecular;

    const auto &camera = scene.camera;
    const Vec3 forward = (camera.target - camera.position).normalized();
    const Vec3 up = forward.cross(camera.up).normalized().cross(forward);
    const double halfHeight = std::tan(camera.verticalFovDegrees * std::numbers::pi / 360);
    const Vec3 topPlane = up - forward * halfHeight;
    // Put even the largest sphere outside the top frustum plane anywhere in the spawn disk.
    spawn.height = (topPlane.dot(camera.position) + spawn.offsetRadius * std::hypot(topPlane.x, topPlane.z) + spawn.maxRadius * std::sqrt(topPlane.dot(topPlane))) / topPlane.y + 0.1;

    return scene;
}
