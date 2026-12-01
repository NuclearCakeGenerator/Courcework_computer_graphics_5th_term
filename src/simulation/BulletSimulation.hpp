#pragma once

#include <memory>

struct Scene;

class BulletSimulation
{
public:
    explicit BulletSimulation(Scene scene);
    ~BulletSimulation();

    void advanceFrame();
    const Scene &scene() const;

private:
    struct World;
    std::unique_ptr<World> world_;
};
