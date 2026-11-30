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

    std::unique_ptr<Polyhedron> makeContainer()
    {
        constexpr int sides = 6;
        const auto outsideBottom = ring(sides, 1.49, 0.01);
        const auto outsideTop = ring(sides, 1.96, 1.9);
        const auto insideBottom = ring(sides, 1.40, 0.17);
        const auto insideTop = ring(sides, 1.83, 1.9);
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

Scene makeDemoScene()
{
    Scene scene{
        .camera = {{5.3, 3.8, 6.6}, {0, 1.25, 0}},
        .light = {{-0.55, 0.85, 0.4}, {2.3, 2.2, 2.1}},
        .objects = {},
    };

    // scene.objects.push_back({std::make_unique<Polygon>(std::vector<Vec3>{
    //                              {-50, -0.31, -50}, {-50, -0.31, 50}, {50, -0.31, 50}, {50, -0.31, -50}}),
    //                          {.albedo = {0.39, 0.43, 0.48}, .specular = 0.05}});
    scene.objects.push_back({makePlatform(), {.albedo = {0.11, 0.16, 0.22}}});
    scene.objects.push_back({makeContainer(),
                             {.specular = 0.22, .shininess = 96, .glass = true, .absorption = {0.7, 0.15, 0.08}}});
    scene.objects.push_back({std::make_unique<Sphere>(Vec3{-0.62, 0.70, 0.25}, 0.50),
                             {.albedo = {0.93, 0.17, 0.06}}});
    scene.objects.push_back({std::make_unique<Sphere>(Vec3{0.46, 0.62, -0.44}, 0.43),
                             {.albedo = {0.08, 0.48, 0.94}}});
    scene.objects.push_back({std::make_unique<Sphere>(Vec3{0.67, 1.63, 0.45}, 0.39),
                             {.albedo = {0.95, 0.63, 0.09}}});
    scene.objects.push_back({std::make_unique<Sphere>(Vec3{-0.24, 2.79, 0.05}, 0.51),
                             {.specular = 0.33, .shininess = 80, .glass = true, .absorption = {0.12, 0.45, 1.5}}});
    return scene;
}
