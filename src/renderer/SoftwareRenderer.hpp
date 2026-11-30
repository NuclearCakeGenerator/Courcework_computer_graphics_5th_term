#pragma once

#include <cstdint>
#include <vector>

struct Scene;

class SoftwareRenderer
{
public:
    // Rows run top to bottom, with four RGBA bytes per pixel.
    [[nodiscard]] std::vector<std::uint32_t> render(const Scene &scene, int width, int height) const;
};
