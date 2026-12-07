#pragma once

#include "IObstacle.hpp"

#include <memory>
#include <vector>

struct Material
{
    Vec3 albedo{1, 1, 1};
    double ambient = 0.2;
    double diffuse = 0.7;
    double specular = 0.35;
    double shininess = 48;
    bool glass = false;
    double refractiveIndex = 1.5;
    Vec3 absorption{};
};

struct SceneObject
{
    std::unique_ptr<IObstacle> geometry;
    Material material;
};

struct Camera
{
    Vec3 position;
    Vec3 target;
    Vec3 up{0, 1, 0};
    double verticalFovDegrees = 40;

    // Positive angles orbit counterclockwise when viewed from above (+Y).
    [[nodiscard]] Camera orbited(double radians) const;
};

struct DirectionalLight
{
    Vec3 toLight;
    Vec3 intensity;
};

struct SphereSpawn
{
    double maxRadius = 0;
    double offsetRadius = 0;
    double height = 0;
    Material material;
};

struct Scene
{
    Camera camera;
    DirectionalLight light;
    std::vector<SceneObject> objects;
    SphereSpawn sphereSpawn;
};

struct SceneParameters
{
    double faces = 6;
    double bottomDiameterCm = 20;
    double topDiameterCm = 30;
    double wallThicknessMm = 10;
    double sphereAmbient = 0.2;
    double sphereDiffuse = 0.7;
    double sphereSpecular = 0.5;
    double lightAltitudeDegrees = 45;
};

Scene makeDemoScene(const SceneParameters &parameters = {});
