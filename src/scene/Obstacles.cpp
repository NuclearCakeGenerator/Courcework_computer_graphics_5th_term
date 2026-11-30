#include "Obstacles.hpp"

#include <cmath>
#include <utility>

namespace
{
    template <class Child>
    Intersection nearestChild(const std::vector<Child> &children, Vec3 from, Vec3 direction)
    {
        Intersection nearest;
        for (const auto &child : children)
        {
            const auto hit = child.nearest_intersection(from, direction);
            if (hit.distance < nearest.distance)
                nearest = hit;
        }
        return nearest;
    }
}

Sphere::Sphere(Vec3 center, double radius) : center_(center), radius_(radius) {}

Intersection Sphere::nearest_intersection(Vec3 from, Vec3 direction) const
{
    const auto offset = from - center_;
    const double halfB = offset.dot(direction);
    const double discriminant = halfB * halfB - offset.dot(offset) + radius_ * radius_;
    if (discriminant < 0)
        return {};

    const double root = std::sqrt(discriminant);
    double distance = -halfB - root;
    if (distance <= rayEpsilon)
        distance = -halfB + root;
    if (distance <= rayEpsilon)
        return {};
    return {distance, (offset + direction * distance).normalized()};
}

Triangle::Triangle(Vec3 a, Vec3 b, Vec3 c)
    : origin_(a), edge1_(b - a), edge2_(c - a), normal_(edge1_.cross(edge2_).normalized()) {}

Intersection Triangle::nearest_intersection(Vec3 from, Vec3 direction) const
{
    const auto p = direction.cross(edge2_);
    const double determinant = edge1_.dot(p);
    constexpr double tolerance = 1e-10;
    if (std::abs(determinant) < tolerance)
        return {};

    const auto offset = from - origin_;
    const double u = offset.dot(p) / determinant;
    if (u < -tolerance || u > 1 + tolerance)
        return {};

    const auto q = offset.cross(edge1_);
    const double v = direction.dot(q) / determinant;
    if (v < -tolerance || u + v > 1 + tolerance)
        return {};

    const double distance = edge2_.dot(q) / determinant;
    return distance > rayEpsilon ? Intersection{distance, normal_} : Intersection{};
}

Polygon::Polygon(const std::vector<Vec3> &vertices)
{
    for (std::size_t i = 2; i < vertices.size(); ++i)
        triangles_.emplace_back(vertices[0], vertices[i - 1], vertices[i]);
}

Intersection Polygon::nearest_intersection(Vec3 from, Vec3 direction) const
{
    return nearestChild(triangles_, from, direction);
}

Polyhedron::Polyhedron(std::vector<Polygon> faces) : faces_(std::move(faces)) {}

Intersection Polyhedron::nearest_intersection(Vec3 from, Vec3 direction) const
{
    return nearestChild(faces_, from, direction);
}
