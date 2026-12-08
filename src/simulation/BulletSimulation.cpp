#include "BulletSimulation.hpp"

#include "scene/Obstacles.hpp"
#include "scene/Scene.hpp"

#include <btBulletDynamicsCommon.h>

#include <cmath>
#include <numbers>
#include <random>
#include <stdexcept>
#include <unordered_set>
#include <utility>
#include <vector>

namespace
{
    constexpr btScalar timeStep = btScalar(1) / BulletSimulation::stepsPerSecond;

    btVector3 toBullet(Vec3 v)
    {
        return {btScalar(v.x), btScalar(v.y), btScalar(v.z)};
    }

    void addTriangle(btTriangleMesh &mesh, const Triangle &triangle)
    {
        const auto [a, b, c] = triangle.vertices();
        mesh.addTriangle(toBullet(a), toBullet(b), toBullet(c));
    }

    void addPolygon(btTriangleMesh &mesh, const Polygon &polygon)
    {
        for (const auto &triangle : polygon.triangles())
            addTriangle(mesh, triangle);
    }

    struct SpawnContact : btCollisionWorld::ContactResultCallback
    {
        bool touching = false;

        btScalar addSingleResult(btManifoldPoint &point, const btCollisionObjectWrapper *, int, int,
                                 const btCollisionObjectWrapper *, int, int) override
        {
            touching |= point.getDistance() <= 0;
            return 0;
        }
    };

    struct Collider
    {
        Sphere *sphere = nullptr;
        std::unique_ptr<btTriangleMesh> mesh;
        std::unique_ptr<btCollisionShape> shape;
        std::unique_ptr<btRigidBody> body;
    };
}

struct BulletSimulation::World
{
    explicit World(Scene input) : scene(std::move(input))
    {
        dynamics.setGravity({0, btScalar(-9.81), 0});
    }

    ~World()
    {
        for (const auto &collider : colliders)
            dynamics.removeRigidBody(collider.body.get());
    }

    void addObstacle(IObstacle &geometry)
    {
        Collider collider;
        btTransform transform = btTransform::getIdentity();
        btScalar mass = 0;
        btVector3 inertia(0, 0, 0);

        if (auto *sphere = dynamic_cast<Sphere *>(&geometry))
        {
            collider.sphere = sphere;
            const auto radius = btScalar(sphere->radius());
            collider.shape = std::make_unique<btSphereShape>(radius);
            mass = radius * radius * radius;
            collider.shape->calculateLocalInertia(mass, inertia);
            transform.setOrigin(toBullet(sphere->center()));
        }
        else
        {
            collider.mesh = std::make_unique<btTriangleMesh>();
            if (const auto *polyhedron = dynamic_cast<const Polyhedron *>(&geometry))
            {
                for (const auto &face : polyhedron->faces())
                    addPolygon(*collider.mesh, face);
            }
            else if (const auto *polygon = dynamic_cast<const Polygon *>(&geometry))
                addPolygon(*collider.mesh, *polygon);
            else if (const auto *triangle = dynamic_cast<const Triangle *>(&geometry))
                addTriangle(*collider.mesh, *triangle);
            else
                throw std::invalid_argument("Unsupported Bullet collision geometry");

            if (collider.mesh->getNumTriangles() == 0)
                throw std::invalid_argument("Empty Bullet collision mesh");
            collider.shape = std::make_unique<btBvhTriangleMeshShape>(collider.mesh.get(), true);
        }

        btRigidBody::btRigidBodyConstructionInfo info(mass, nullptr, collider.shape.get(), inertia);
        info.m_startWorldTransform = transform;
        info.m_friction = btScalar(0.55);
        info.m_restitution = btScalar(0.5);
        collider.body = std::make_unique<btRigidBody>(info);
        if (collider.sphere)
        {
            const auto radius = btScalar(collider.sphere->radius());
            collider.body->setCcdMotionThreshold(radius * btScalar(0.5));
            collider.body->setCcdSweptSphereRadius(radius * btScalar(0.9));
        }

        colliders.push_back(std::move(collider));
        dynamics.addRigidBody(colliders.back().body.get());
    }

    Scene scene;
    std::mt19937 random{std::random_device{}()};
    btDefaultCollisionConfiguration configuration;
    btCollisionDispatcher dispatcher{&configuration};
    btDbvtBroadphase broadphase;
    btSequentialImpulseConstraintSolver solver;
    btDiscreteDynamicsWorld dynamics{&dispatcher, &broadphase, &solver, &configuration};
    std::vector<Collider> colliders;
};

BulletSimulation::BulletSimulation(Scene scene) : world_(std::make_unique<World>(std::move(scene)))
{
    for (const auto &object : world_->scene.objects)
        world_->addObstacle(*object.geometry);
}

BulletSimulation::~BulletSimulation() = default;

void BulletSimulation::advanceFrame(int steps)
{
    for (int step = 0; step < steps; ++step)
        world_->dynamics.stepSimulation(timeStep, 0); // One externally timed, fixed step.

    const auto &camera = world_->scene.camera;
    const Vec3 forward = (camera.target - camera.position).normalized();
    const Vec3 up = forward.cross(camera.up).normalized().cross(forward);
    const double halfHeight = std::tan(camera.verticalFovDegrees * std::numbers::pi / 360);
    const Vec3 bottomPlane = (up + forward * halfHeight).normalized();
    const double horizontalNormal = std::hypot(bottomPlane.x, bottomPlane.z);
    const double planeOffset = bottomPlane.dot(camera.position - camera.target);

    std::unordered_set<const IObstacle *> fallen;
    std::erase_if(world_->colliders, [&](Collider &collider)
                  {
        if (!collider.sphere)
            return false;

        const auto &position = collider.body->getWorldTransform().getOrigin();
        const Vec3 center{position.x(), position.y(), position.z()};
        collider.sphere->setCenter(center);

        // Use the greatest distance to the lower view plane across the whole orbit.
        const Vec3 offset = center - camera.target;
        const double maxDistance = bottomPlane.y * offset.y
            + horizontalNormal * std::hypot(offset.x, offset.z) - planeOffset;
        if (maxDistance >= -collider.sphere->radius() || collider.body->getLinearVelocity().y() > 0)
            return false;

        fallen.insert(collider.sphere);
        world_->dynamics.removeRigidBody(collider.body.get());
        collider.body.reset();
        return true; });

    if (!fallen.empty())
    {
        std::erase_if(world_->scene.objects, [&](const SceneObject &object)
                      { return fallen.contains(object.geometry.get()); });
    }
}

bool BulletSimulation::trySpawnSphere()
{
    const auto &spawn = world_->scene.sphereSpawn;
    if (spawn.maxRadius <= 0)
        return false;

    std::uniform_real_distribution<double> unit(0, 1);
    auto &random = world_->random;
    const double radius = spawn.maxRadius * (0.5 + 0.5 * unit(random));
    const double angle = 2 * std::numbers::pi * unit(random);
    const double offset = spawn.offsetRadius * std::sqrt(unit(random));
    const Vec3 center{offset * std::cos(angle), spawn.height, offset * std::sin(angle)};

    btSphereShape shape{btScalar(radius)};
    btCollisionObject candidate;
    candidate.setCollisionShape(&shape);
    candidate.setWorldTransform(btTransform(btQuaternion::getIdentity(), toBullet(center)));
    SpawnContact contact;
    world_->dynamics.updateAabbs();
    world_->dynamics.contactTest(&candidate, contact);
    if (contact.touching)
        return false;

    auto material = spawn.material;
    std::uniform_real_distribution<double> color(0.0, 0.95);
    material.albedo = {color(random), color(random), color(random)};
    material.glass = std::bernoulli_distribution(0.5)(random);
    if (material.glass)
    {
        const auto [r, g, b] = material.albedo;
        material.absorption = Vec3{-std::log(r), -std::log(g), -std::log(b)} * (0.5 / radius);
        material.shininess = 80;
    }

    auto &objects = world_->scene.objects;
    objects.push_back({std::make_unique<Sphere>(center, radius), material});
    try
    {
        world_->addObstacle(*objects.back().geometry);
    }
    catch (...)
    {
        objects.pop_back();
        throw;
    }
    return true;
}

const Scene &BulletSimulation::scene() const
{
    return world_->scene;
}
