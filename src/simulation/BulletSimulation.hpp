#pragma once

#include <memory>

struct Scene;

class BulletSimulation
{
public:
    explicit BulletSimulation(Scene scene);
    ~BulletSimulation();

    static constexpr int stepsPerSecond = 120;
    void advanceFrame(int steps = 4);
    bool trySpawnSphere();
    const Scene &scene() const;

private:
    struct World;
    std::unique_ptr<World> world_;
};
