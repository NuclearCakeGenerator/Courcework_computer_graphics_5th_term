#pragma once

#include <cstdint>
#include <functional>
#include <stop_token>
#include <vector>

struct Camera;
struct Scene;

class SoftwareRenderer
{
public:
    // A worker count of zero uses the hardware concurrency hint.
    explicit SoftwareRenderer(unsigned workers = 0, unsigned slicesPerWorker = 8,
                              int maxGlassBounces = 8);

    using ProgressCallback = std::function<void(int percent)>;

    // Rows run top to bottom, with four RGBA bytes per pixel.
    // A canceled render returns an empty buffer.
    [[nodiscard]] std::vector<std::uint32_t> render(const Scene &scene, int width, int height,
                                                    std::stop_token stop = {},
                                                    const ProgressCallback &onProgress = {}) const;
    [[nodiscard]] std::vector<std::uint32_t> render(const Scene &scene, const Camera &camera,
                                                    int width, int height, std::stop_token stop = {},
                                                    const ProgressCallback &onProgress = {}) const;

private:
    unsigned workerCount_;
    unsigned slicesPerWorker_;
    int maxGlassBounces_;
};
