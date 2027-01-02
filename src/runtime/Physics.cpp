#include "Physics.h"

#include <Box2D/Box2D.h>

#include <algorithm>
#include <cmath>
#include <set>

#include "Runner.h"

namespace gm {

std::vector<PhysicsJoint>& physicsJoints() {
    static std::vector<PhysicsJoint> joints;
    return joints;
}

static void forget(b2Joint* joint) {
    for (PhysicsJoint& j : physicsJoints())
        if (j.joint == joint) j = PhysicsJoint();
}
static void destroyGearsOf(b2World& world, const b2Joint* joint) {
    for (b2Joint* j = world.GetJointList(); j;) {
        b2Joint* next = j->GetNext();
        if (j->GetType() == e_gearJoint) {
            auto* gear = static_cast<b2GearJoint*>(j);
            if (gear->GetJoint1() == joint || gear->GetJoint2() == joint) {
                forget(j);
                world.DestroyJoint(j);
            }
        }
        j = next;
    }
}
void destroyPhysicsJoint(b2Joint* joint) {
    b2World& world = *joint->GetBodyA()->GetWorld();
    destroyGearsOf(world, joint);
    forget(joint);
    world.DestroyJoint(joint);
}

struct PhysicsWorld::Listener : b2ContactListener, b2DestructionListener {
    PhysicsWorld& w;
    explicit Listener(PhysicsWorld& world) : w(world) {}
    // Sensors only report the moment they are touched, other fixtures every step they press.
    void BeginContact(b2Contact* c) override {
        if (c->GetFixtureA()->IsSensor() || c->GetFixtureB()->IsSensor()) w.contact(c);
    }
    void PostSolve(b2Contact* c, const b2ContactImpulse*) override { w.contact(c); }
    using b2ContactListener::BeginContact;
    void SayGoodbye(b2Joint* joint) override { forget(joint); }
    void SayGoodbye(b2Fixture*) override {}
    void SayGoodbye(b2ParticleGroup* group) override {
        for (b2ParticleGroup*& g : w.groups)
            if (g == group) g = nullptr;
    }
    using b2DestructionListener::SayGoodbye;
};

PhysicsWorld::PhysicsWorld(Runner& rt, float pixelScale)
    : scale(pixelScale), updateSpeed(rt.roomSpeed > 0 ? rt.roomSpeed : 60), rt_(rt), listener_(new Listener(*this)),
      world_(new b2World(b2Vec2(0, 10))) {
    world_->SetContactListener(listener_.get());
    world_->SetDestructionListener(listener_.get());
    b2ParticleSystemDef def;
    def.radius = 0.5f;
    particles_ = world_->CreateParticleSystem(&def);
}

PhysicsWorld::~PhysicsWorld() {
    for (b2Body* b = world_->GetBodyList(); b; b = b->GetNext()) {
        auto* inst = static_cast<Instance*>(b->GetUserData());
        if (!inst) continue;
        delete inst->physics;
        inst->physics = nullptr;
    }
    for (PhysicsJoint& j : physicsJoints())
        if (j.world == this) j = PhysicsJoint();
    world_->SetDestructionListener(nullptr);
}

void PhysicsWorld::setGravity(float x, float y) {
    world_->SetGravity(b2Vec2(x, y));
    if (x == 0 && y == 0) return;
    for (b2Body* b = world_->GetBodyList(); b; b = b->GetNext())
        if (b->GetType() == b2_dynamicBody) b->SetAwake(true);
}

// ---------------------------------------------------------------------------------------------
// Which bodies collide: GameMaker lets two objects touch only when one has a collision event with
// the other (or a parent). Box2D has 32 categories for it, handed out as bodies are made.

int PhysicsWorld::categoryOf(int32_t object) const {
    for (int i = 0; i < 32; i++)
        if (categories_[i].object == object) return i;
    return -1;
}

// The objects this one has a collision event with, or that have one with it.
std::vector<int32_t> PhysicsWorld::collisionSet(int32_t object) const {
    std::vector<int32_t> set;
    for (auto& [a, targets] : rt_.collisionPairs)
        for (int32_t b : targets) {
            if (a == object) set.push_back(b);
            else if (b == object) set.push_back(a);
        }
    return set;
}

int PhysicsWorld::assignCategory(int32_t object) {
    if (int c = categoryOf(object); c >= 0) return c;
    auto parentOf = [&](int32_t o) {
        int32_t p = rt_.dw.objects[o].parent;
        return p >= 0 && static_cast<size_t>(p) < rt_.dw.objects.size() && p != o ? p : -1;
    };
    // Without events of its own, an object uses the category of the parent it has them from.
    int32_t owner = object;
    while (owner >= 0 && collisionSet(owner).empty()) owner = parentOf(owner);
    if (owner < 0) return -1;
    int c = categoryOf(owner);
    if (c < 0) {
        c = categoryOf(-1);  // a free one
        if (c < 0) return -1;
        categories_[c] = {owner, 1u << c, 0};
    }
    // Everything it can touch: what it and its parents have events with, and those objects' children.
    std::set<int32_t> set;
    std::vector<int32_t> work;
    for (int32_t o = object; o >= 0; o = parentOf(o))
        for (int32_t t : collisionSet(o)) work.push_back(t);
    while (!work.empty()) {
        int32_t o = work.back();
        work.pop_back();
        if (!set.insert(o).second) continue;
        for (int32_t child : rt_.family[o])
            if (child != o && !collisionSet(child).empty()) work.push_back(child);
    }
    for (Category& t : categories_)
        if (t.object >= 0 && set.count(t.object)) {
            categories_[c].mask |= t.bits;
            t.mask |= categories_[c].bits;
        }
    return c;
}

void PhysicsWorld::updateFilters() {
    for (b2Body* b = world_->GetBodyList(); b; b = b->GetNext()) {
        auto* inst = static_cast<Instance*>(b->GetUserData());
        if (!inst || !inst->physics || inst->physics->category < 0) continue;
        const Category& c = categories_[inst->physics->category];
        for (b2Fixture* f = b->GetFixtureList(); f; f = f->GetNext()) {
            b2Filter filter = f->GetFilterData();
            if (filter.categoryBits == c.bits && filter.maskBits == c.mask) continue;
            filter.categoryBits = c.bits;
            filter.maskBits = c.mask;
            f->SetFilterData(filter);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Bodies

int PhysicsWorld::bind(const PhysicsFixture& f, Instance* inst, double xoffset, double yoffset) {
    // The offset turns with the instance.
    float angle = static_cast<float>(-inst->imageAngle * M_PI / 180.0);
    float ca = std::cos(angle), sa = std::sin(angle), ox = static_cast<float>(xoffset) * scale, oy = static_cast<float>(yoffset) * scale;
    b2Vec2 offset(ox * ca - oy * sa, oy * ca + ox * sa);
    b2CircleShape circle;
    b2PolygonShape polygon;
    b2EdgeShape edge;
    b2ChainShape chain;
    b2Shape* shape = nullptr;
    std::vector<b2Vec2> points;
    for (auto& [x, y] : f.points) points.push_back(b2Vec2(x, y));
    int count = static_cast<int>(points.size());
    switch (f.shape) {
        case PhysicsFixture::Circle:
            circle.m_radius = f.radius;
            circle.m_p = offset;
            shape = &circle;
            break;
        case PhysicsFixture::Box:
            polygon.SetAsBox(f.values[0], f.values[1], offset, 0);
            shape = &polygon;
            break;
        case PhysicsFixture::Edge:
            edge.Set(b2Vec2(f.values[0], f.values[1]) + offset, b2Vec2(f.values[2], f.values[3]) + offset);
            shape = &edge;
            break;
        case PhysicsFixture::Polygon:
            if (count < 3) return -1;
            for (b2Vec2& p : points) p += offset;
            polygon.Set(points.data(), std::min(count, b2_maxPolygonVertices));
            shape = &polygon;
            break;
        case PhysicsFixture::Chain:
            if (count < (f.loop ? 3 : 2)) return -1;
            for (b2Vec2& p : points) p += offset;
            if (f.loop) chain.CreateLoop(points.data(), count);
            else chain.CreateChain(points.data(), count);
            shape = &chain;
            break;
        case PhysicsFixture::None:
            rt_.vm.error("No fixture shape data present for " + std::string(rt_.dw.objects[inst->object].name));
            return -1;
    }
    int category = assignCategory(inst->object);
    b2FixtureDef def;
    def.shape = shape;
    def.density = f.density;
    def.restitution = f.restitution;
    def.friction = f.friction;
    def.isSensor = f.sensor;
    def.filter.groupIndex = static_cast<int16>(f.group);
    def.filter.categoryBits = category < 0 ? 0 : categories_[category].bits;
    def.filter.maskBits = category < 0 ? 0 : categories_[category].mask;
    b2BodyType type = f.density > 0 ? b2_dynamicBody : f.kinematic ? b2_kinematicBody : b2_staticBody;

    bool created = !inst->physics;
    if (created) {
        b2BodyDef bd;
        bd.type = type;
        bd.angle = angle;
        bd.linearDamping = f.linearDamping;
        bd.angularDamping = f.angularDamping;
        bd.awake = f.awake;
        bd.position.Set(static_cast<float>(inst->x) * scale, static_cast<float>(inst->y) * scale);
        bd.userData = inst;
        inst->physics = new PhysicsObject;
        inst->physics->world = this;
        inst->physics->body = world_->CreateBody(&bd);
        inst->physics->category = category;
        inst->physics->xprevious = bd.position.x / scale;
        inst->physics->yprevious = bd.position.y / scale;
    } else if (!inst->physics->body->GetFixtureList()) {
        inst->physics->body->SetType(type);
    }
    b2Fixture* fixture = inst->physics->body->CreateFixture(&def);
    auto& list = inst->physics->fixtures;
    auto free = std::find(list.begin(), list.end(), nullptr);
    int index = static_cast<int>(free - list.begin());
    if (free == list.end()) list.push_back(fixture);
    else *free = fixture;
    if (created) {
        refresh(inst);
        updateFilters();
    }
    return index;
}

void PhysicsWorld::buildBody(Instance* inst) {
    const GameObject& o = rt_.dw.objects[inst->object];
    if (!o.physics || inst->physics || o.phys.points.empty()) return;
    if (inst->sprite < 0 || static_cast<size_t>(inst->sprite) >= rt_.dw.sprites.size()) return;
    const GameObject::Physics& p = o.phys;
    PhysicsFixture f;
    double xoffset = 0, yoffset = 0;
    if (p.shape == 0) {  // a circle: its centre, then its radius
        double s = std::fabs(inst->imageXscale - inst->imageYscale) < 0.0001 ? inst->imageXscale : 1.0;
        xoffset = -p.points[0].first * s;
        yoffset = -p.points[0].second * s;
        f.shape = PhysicsFixture::Circle;
        f.radius = p.points.size() > 1 ? static_cast<float>(p.points[1].first * s) * scale : 0;
    } else {
        f.shape = PhysicsFixture::Polygon;
        for (auto& [x, y] : p.points)
            f.points.push_back({static_cast<float>(x * inst->imageXscale) * scale, static_cast<float>(y * inst->imageYscale) * scale});
        if (inst->imageXscale * inst->imageYscale < 0) std::reverse(f.points.begin(), f.points.end());
    }
    f.density = p.density;
    f.restitution = p.restitution;
    f.friction = p.friction;
    f.linearDamping = p.linearDamping;
    f.angularDamping = p.angularDamping;
    f.group = p.group;
    f.sensor = p.sensor;
    f.awake = p.awake;
    f.kinematic = p.kinematic;
    bind(f, inst, xoffset, yoffset);
}

void PhysicsWorld::destroyBody(Instance* inst) {
    if (!inst->physics) return;
    b2Body* body = inst->physics->body;
    for (b2JointEdge* e = body->GetJointList(); e;) {  // gears go before the joints they turn on
        size_t before = static_cast<size_t>(world_->GetJointCount());
        destroyGearsOf(*world_, e->joint);
        e = static_cast<size_t>(world_->GetJointCount()) == before ? e->next : body->GetJointList();
    }
    touching_.erase(std::remove_if(touching_.begin(), touching_.end(),
                                   [&](const Touching& t) { return t.a->GetBody() == body || t.b->GetBody() == body; }),
                    touching_.end());
    world_->DestroyBody(body);
    delete inst->physics;
    inst->physics = nullptr;
}

void PhysicsWorld::refresh(Instance* inst) {
    const b2Body* b = inst->physics->body;
    inst->x = b->GetPosition().x / scale;
    inst->y = b->GetPosition().y / scale;
    inst->imageAngle = -b->GetAngle() * 180.0f / b2_pi;
}

// ---------------------------------------------------------------------------------------------
// Steps

void PhysicsWorld::followPaths() {
    std::vector<Instance*> all;
    rt_.forEachInstanceOf(-1, [&](Instance* i) {
        if (i->pathIndex >= 0) all.push_back(i);
    });
    for (Instance* i : all) {
        if (!Runner::live(i)) continue;
        if (i->physics && i->physics->body->GetType() == b2_dynamicBody) continue;  // forces move those
        if (rt_.adaptPath(i)) rt_.performEvent(i, EV_OTHER, OTHER_PATH_END);
        if (i->physics)
            i->physics->body->SetTransform(b2Vec2(static_cast<float>(i->x) * scale, static_cast<float>(i->y) * scale),
                                           i->physics->body->GetAngle());
    }
}

void PhysicsWorld::step(double gameSpeed) {
    followPaths();
    if (paused || gameSpeed <= 0 || updateSpeed <= 0) return;
    auto forEachBody = [&](auto f) {
        for (b2Body* b = world_->GetBodyList(); b;) {
            b2Body* next = b->GetNext();
            if (auto* inst = static_cast<Instance*>(b->GetUserData())) f(inst);
            b = next;
        }
    };
    forEachBody([&](Instance* i) {
        refresh(i);
        i->physics->xprevious = i->x;
        i->physics->yprevious = i->y;
    });
    double slice = 1.0 / updateSpeed;
    for (double left = updateSpeed / gameSpeed; left > 0; left -= 1) {
        lastTimeStep = left > 1 ? slice : slice * left;
        world_->Step(static_cast<float>(lastTimeStep), iterations, iterations);
    }
    world_->ClearForces();
    forEachBody([&](Instance* i) {
        if (i->destroyed) destroyBody(i);
        else refresh(i);
    });
    dispatchContacts();
}

void PhysicsWorld::contact(b2Contact* c) {
    b2WorldManifold m;
    c->GetWorldManifold(&m);
    b2Fixture *a = c->GetFixtureA(), *b = c->GetFixtureB();
    auto it = std::find_if(touching_.begin(), touching_.end(),
                           [&](const Touching& t) { return (t.a == a && t.b == b) || (t.a == b && t.b == a); });
    if (it == touching_.end()) it = touching_.insert(it, Touching{a, b, {}});
    for (int i = 0; i < c->GetManifold()->pointCount; i++)
        it->points.push_back({m.points[i].x / scale, m.points[i].y / scale, m.normal.x, m.normal.y});
}

// Both instances get their collision event, once per pair of fixtures that touched in this step.
void PhysicsWorld::dispatchContacts() {
    while (!touching_.empty()) {
        Touching t = std::move(touching_.front());
        touching_.erase(touching_.begin());
        auto* a = static_cast<Instance*>(t.a->GetBody()->GetUserData());
        auto* b = static_cast<Instance*>(t.b->GetBody()->GetUserData());
        if (!a || !b || a->destroyed || b->destroyed || !a->physics || !b->physics) continue;
        // The normal points from the instance to the other one.
        a->physics->contacts = b->physics->contacts = t.points;
        if (!rt_.dw.gen.before2024)  // (the same for both there)
            for (auto& p : b->physics->contacts) p.normalX = -p.normalX, p.normalY = -p.normalY;
        rt_.performEvent(a, EV_COLLISION, static_cast<uint32_t>(b->object), b);
        rt_.performEvent(b, EV_COLLISION, static_cast<uint32_t>(a->object), a);
        if (a->physics) a->physics->contacts.clear();
        if (b->physics) b->physics->contacts.clear();
    }
}

}  // namespace gm
