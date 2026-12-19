#include "SoftwareRenderer.hpp"
#include "scene/Scene.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <condition_variable>
#include <mutex>
#include <numbers>
#include <thread>

namespace
{
    struct SurfaceHit
    {
        Intersection intersection;
        const Material *material = nullptr;
    };

    struct Medium
    {
        const Material &material;
        const Medium *outside;
    };

    SurfaceHit nearestSurface(const Scene &scene, Vec3 origin, Vec3 direction)
    {
        SurfaceHit nearest;
        for (const auto &object : scene.objects)
        {
            const auto hit = object.geometry->nearest_intersection(origin, direction);
            if (hit.distance < nearest.intersection.distance)
                nearest = {hit, &object.material};
        }
        return nearest;
    }

    Vec3 sky(Vec3 direction)
    {
        const double blend = std::clamp(0.5 + 0.5 * direction.y, 0.0, 1.0);
        return Vec3{0.40, 0.42, 0.46} * (1 - blend) + Vec3{0.65, 0.93, 1.35} * blend;
        // return Vec3{};
    }

    double mediumIndex(const Medium *medium)
    {
        return medium ? medium->material.refractiveIndex : 1.0;
    }

    Vec3 attenuation(Vec3 absorption, double distance)
    {
        return {std::exp(-absorption.x * distance),
                std::exp(-absorption.y * distance),
                std::exp(-absorption.z * distance)};
    }

    Vec3 trace(const Scene &scene, Vec3 toLight, Vec3 origin, Vec3 direction,
               const Medium *medium, int bounces)
    {
        const auto [hit, material] = nearestSurface(scene, origin, direction);
        if (!material)
            return sky(direction);
        if (material->glass && bounces <= 0)
        {
            const Vec3 radiance = sky(direction);
            return medium ? radiance * attenuation(medium->material.absorption, hit.distance)
                          : radiance;
        }

        const bool entering = direction.dot(hit.normal) < 0;
        const Vec3 normal = entering ? hit.normal : -hit.normal;
        const Vec3 point = origin + direction * hit.distance;
        const Vec3 above = point + normal * rayEpsilon;
        const double nDotL = normal.dot(toLight);

        Vec3 radiance{};
        if (!material->glass)
            radiance = scene.light.intensity * material->albedo * material->ambient;

        if (nDotL > 0 && !nearestSurface(scene, above, toLight).material)
        {
            const Vec3 halfVector = (toLight - direction).normalized();
            const double highlight = std::pow(std::clamp(normal.dot(halfVector), 0.0, 1.0),
                                              material->shininess);
            radiance = radiance + scene.light.intensity * (material->specular * highlight);
            if (!material->glass)
                radiance = radiance + scene.light.intensity * material->albedo * (material->diffuse * nDotL);
        }

        if (material->glass)
        {
            const Medium inside{*material, medium};
            const Medium *transmitted = entering ? &inside : (medium ? medium->outside : nullptr);
            const double n1 = entering ? mediumIndex(medium) : material->refractiveIndex;
            const double n2 = mediumIndex(transmitted);
            const double eta = n1 / n2;
            const double cosine = std::clamp(-direction.dot(normal), 0.0, 1.0);
            const double sinSquared = eta * eta * (1 - cosine * cosine);
            const Vec3 reflected = (direction + normal * (2 * cosine)).normalized();

            if (sinSquared >= 1)
            {
                radiance = radiance + trace(scene, toLight, above, reflected, medium, bounces - 1);
            }
            else
            {
                const double contrast = (n1 - n2) / (n1 + n2);
                const double r0 = contrast * contrast;
                const double transmittedCosine = std::sqrt(1 - sinSquared);
                const double fresnelCosine = n1 > n2 ? transmittedCosine : cosine;
                const double fresnel = r0 + (1 - r0) * std::pow(1 - fresnelCosine, 5);
                const Vec3 refracted = (direction * eta + normal * (eta * cosine - transmittedCosine)).normalized();
                radiance = radiance + trace(scene, toLight, above, reflected, medium, bounces - 1) * fresnel + trace(scene, toLight, point - normal * rayEpsilon, refracted, transmitted, bounces - 1) * (1 - fresnel);
            }
        }

        if (medium)
            radiance = radiance * attenuation(medium->material.absorption, hit.distance);
        return radiance;
    }

    std::uint8_t encodeChannel(double linear)
    {
        const double mapped = linear / (1 + linear);
        return static_cast<std::uint8_t>(std::lround(255 * std::pow(mapped, 1.0 / 2.2)));
    }

    std::uint32_t encodePixel(Vec3 radiance)
    {
        return std::bit_cast<std::uint32_t>(std::array<std::uint8_t, 4>{
            encodeChannel(radiance.x), encodeChannel(radiance.y), encodeChannel(radiance.z), 255});
    }
}

SoftwareRenderer::SoftwareRenderer(unsigned workers, unsigned slicesPerWorker, int maxGlassBounces)
    : workerCount_(workers == 0 ? std::max(1u, std::thread::hardware_concurrency()) : workers),
      slicesPerWorker_(std::max(1u, slicesPerWorker)),
      maxGlassBounces_(std::max(0, maxGlassBounces))
{
}

std::vector<std::uint32_t> SoftwareRenderer::render(const Scene &scene, int width, int height,
                                                    std::stop_token stop,
                                                    const ProgressCallback &onProgress) const
{
    return render(scene, scene.camera, width, height, stop, onProgress);
}

std::vector<std::uint32_t> SoftwareRenderer::render(const Scene &scene, const Camera &camera,
                                                    int width, int height, std::stop_token stop,
                                                    const ProgressCallback &onProgress) const
{
    if (width <= 0 || height <= 0 || stop.stop_requested())
        return {};

    const Vec3 forward = (camera.target - camera.position).normalized();
    const Vec3 right = forward.cross(camera.up).normalized();
    const Vec3 up = right.cross(forward);
    const Vec3 toLight = scene.light.toLight.normalized();
    const double halfHeight = std::tan(camera.verticalFovDegrees * std::numbers::pi / 360);
    const double halfWidth = halfHeight * width / height;

    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(width) * height);
    const unsigned rowCount = static_cast<unsigned>(height);
    const unsigned workers = std::min(workerCount_, rowCount);
    const unsigned sliceCount = workers * std::min(slicesPerWorker_, rowCount / workers);
    std::atomic<std::uint64_t> nextSlice{0};

    std::mutex progressMutex;
    std::condition_variable progressChanged;
    unsigned completedRows = 0;
    unsigned activeWorkers = workers;

    const auto renderSlices = [&](std::stop_token workerStop)
    {
        while (!stop.stop_requested() && !workerStop.stop_requested())
        {
            const auto slice = nextSlice.fetch_add(1, std::memory_order_relaxed);
            if (slice >= sliceCount)
                break;

            const int begin = static_cast<int>(slice * rowCount / sliceCount);
            const int end = static_cast<int>((slice + 1) * rowCount / sliceCount);
            int y = begin;
            for (; y < end && !stop.stop_requested() && !workerStop.stop_requested(); ++y)
            {
                const double filmY = (1 - 2 * (y + 0.5) / height) * halfHeight;
                const Vec3 row = forward + up * filmY;
                for (int x = 0; x < width; ++x)
                {
                    const double filmX = (2 * (x + 0.5) / width - 1) * halfWidth;
                    const Vec3 direction = (row + right * filmX).normalized();
                    pixels[static_cast<std::size_t>(y) * width + x] =
                        encodePixel(trace(scene, toLight, camera.position, direction, nullptr, maxGlassBounces_));
                }
            }

            {
                std::lock_guard lock(progressMutex);
                completedRows += y - begin;
            }
            progressChanged.notify_one();
        }

        {
            std::lock_guard lock(progressMutex);
            --activeWorkers;
        }
        progressChanged.notify_one();
    };

    std::vector<std::jthread> threads;
    threads.reserve(workers);
    for (unsigned i = 0; i < workers; ++i)
        threads.emplace_back(renderSlices);

    unsigned reportedRows = 0;
    int lastPercent = 0;
    for (;;)
    {
        std::unique_lock lock(progressMutex);
        progressChanged.wait(lock, [&]
                             { return completedRows != reportedRows || activeWorkers == 0; });
        reportedRows = completedRows;
        const bool finished = activeWorkers == 0;
        lock.unlock();

        // All rows have the same number of pixels. Invoke callbacks on the calling thread.
        const int percent = static_cast<int>(100LL * reportedRows / rowCount);
        if (onProgress && percent > lastPercent && !stop.stop_requested())
        {
            lastPercent = percent;
            onProgress(percent);
        }
        if (finished)
            break;
    }

    threads.clear();
    if (stop.stop_requested())
        return {};
    return pixels;
}
