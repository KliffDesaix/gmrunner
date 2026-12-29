// GameMaker's physics (physics_*, phy_*): a LiquidFun (Box2D) world per room.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

class b2Body;
class b2Contact;
class b2Fixture;
class b2Joint;
class b2ParticleGroup;
class b2ParticleSystem;
class b2World;

namespace gm {

class Runner;
struct GameObject;
struct Instance;

// physics_fixture_create: a shape and the settings of the body it makes. In metres.
struct PhysicsFixture {
    enum Shape { None, Circle, Box, Edge, Polygon, Chain } shape = None;
    float radius = 0;               // circle
    float values[4] = {0, 0, 0, 0};  // half width and height; or the ends of the edge
    bool loop = false;              // chain
    std::vector<std::pair<float, float>> points;  // polygon, chain
    float density = 0, restitution = 0, friction = 0.2f, linearDamping = 0, angularDamping = 0;
    int group = 0;
    bool sensor = false, kinematic = false, awake = true;
};

// The physics side of an instance (Instance::physics).
struct PhysicsObject {
    class PhysicsWorld* world = nullptr;
    b2Body* body = nullptr;
    int category = -1;                 // its slot in PhysicsWorld's categories
    std::vector<b2Fixture*> fixtures;  // by the index physics_fixture_bind returned; null once removed
    double xprevious = 0, yprevious = 0;
    // During a collision event: where the two touch, in pixels, and the direction.
    struct Point {
        double x, y, normalX, normalY;
    };
    std::vector<Point> contacts;
};

class PhysicsWorld {
public:
    PhysicsWorld(Runner& rt, float scale);
    ~PhysicsWorld();

    float scale;  // metres per pixel
    int iterations = 10;
    double updateSpeed;  // steps per second
    bool paused = false;
    double lastTimeStep = 1.0 / 60;
    b2World& world() { return *world_; }
    b2ParticleSystem& particles() { return *particles_; }

    void setGravity(float x, float y);
    // One game step: paths, the simulation, then the collision events.
    void step(double gameSpeed);

    // Adds the fixture to the instance, giving it a body if it has none; its index, or -1.
    int bind(const PhysicsFixture& f, Instance* inst, double xoffset, double yoffset);
    // The body an object's own physics properties describe (when it has any).
    void buildBody(Instance* inst);
    void destroyBody(Instance* inst);
    void refresh(Instance* inst);  // body -> x, y, image_angle
    void contact(b2Contact* c);    // called by the contact listener

    std::vector<b2ParticleGroup*> groups;  // by physics_particle_group_end's index; null once gone

private:
    struct Category {
        int32_t object = -1;
        uint32_t bits = 0, mask = 0;
    };
    struct Touching {
        b2Fixture *a, *b;
        std::vector<PhysicsObject::Point> points;
    };
    int categoryOf(int32_t object) const;
    int assignCategory(int32_t object);
    std::vector<int32_t> collisionSet(int32_t object) const;
    void updateFilters();
    void followPaths();
    void dispatchContacts();
    Runner& rt_;
    struct Listener;
    std::unique_ptr<Listener> listener_;
    std::unique_ptr<b2World> world_;
    b2ParticleSystem* particles_ = nullptr;
    Category categories_[32];
    std::vector<Touching> touching_;
};

// physics_joint_*: ids stay the same between rooms; a joint is gone (null) once its bodies are.
struct PhysicsJoint {
    PhysicsWorld* world = nullptr;
    b2Joint* joint = nullptr;
};
std::vector<PhysicsJoint>& physicsJoints();
void destroyPhysicsJoint(b2Joint* joint);  // and the gears that need it

}  // namespace gm
