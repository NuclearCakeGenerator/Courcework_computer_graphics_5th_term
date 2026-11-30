#pragma once

#include "IObstacle.hpp"

#include <vector>

class Sphere final : public IObstacle
{
public:
    Sphere(Vec3 center, double radius);
    Intersection nearest_intersection(Vec3 from, Vec3 direction) const override;

private:
    Vec3 center_;
    double radius_;
};

class Triangle final : public IObstacle
{
public:
    // Non-collinear vertices ordered to give the desired normal.
    Triangle(Vec3 a, Vec3 b, Vec3 c);
    Intersection nearest_intersection(Vec3 from, Vec3 direction) const override;

private:
    Vec3 origin_, edge1_, edge2_, normal_;
};

class Polygon final : public IObstacle
{
public:
    // Convex planar face with at least three vertices in perimeter order.
    explicit Polygon(const std::vector<Vec3> &vertices);
    Intersection nearest_intersection(Vec3 from, Vec3 direction) const override;

private:
    std::vector<Triangle> triangles_;
};

class Polyhedron final : public IObstacle
{
public:
    explicit Polyhedron(std::vector<Polygon> faces);
    Intersection nearest_intersection(Vec3 from, Vec3 direction) const override;

private:
    std::vector<Polygon> faces_;
};
