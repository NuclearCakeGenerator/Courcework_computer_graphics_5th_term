#include "BulletSimulation.hpp"

#include "scene/Obstacles.hpp"
#include "scene/Scene.hpp"

#include <btBulletDynamicsCommon.h>

#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
    constexpr btScalar timeStep = btScalar(1) / 120;
    constexpr int stepsPerFrame = 4;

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
        info.m_restitution = btScalar(0.35);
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

void BulletSimulation::advanceFrame()
{
    for (int step = 0; step < stepsPerFrame; ++step)
        world_->dynamics.stepSimulation(timeStep, 0); // One externally timed, fixed step.

    for (const auto &collider : world_->colliders)
    {
        if (collider.sphere)
        {
            const auto &position = collider.body->getWorldTransform().getOrigin();
            collider.sphere->setCenter({position.x(), position.y(), position.z()});
        }
    }
}

const Scene &BulletSimulation::scene() const
{
    return world_->scene;
}
