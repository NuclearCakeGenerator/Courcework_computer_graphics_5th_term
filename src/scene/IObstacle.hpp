#pragma once

#include "Vec3.hpp"

#include <limits>

struct Intersection
{
    double distance = std::numeric_limits<double>::infinity();
    Vec3 normal{}; // Unit geometric normal, outward for a closed surface.
};

inline constexpr double rayEpsilon = 1e-5;

class IObstacle
{
public:
    virtual ~IObstacle() = default;

    // direction must be unit length. Hits at or behind rayEpsilon are ignored.
    // On a miss, distance is +infinity and the normal is unused.
    virtual Intersection nearest_intersection(Vec3 from, Vec3 direction) const = 0;
};
