// physics_*: worlds, fixtures, joints, forces and liquid particles, over runtime/Physics.h.
#include <Box2D/Box2D.h>

#include <algorithm>
#include <cmath>

#include "runtime/Builtins.h"
#include "runtime/Graphics.h"
#include "runtime/Physics.h"
#include "runtime/Stores.h"

namespace gm {

#define G (*rt.gfx)

static float F(double v) { return static_cast<float>(v); }
static float radians(double degrees) { return F(degrees) * b2_pi / 180.0f; }
static Value num(double v) { return Value(v); }

// The room's world; without one GameMaker stops the game, so say what is wrong.
static PhysicsWorld* world(Runner& rt) {
    if (!rt.physics) rt.vm.error("The current room does not have a physics world representation");
    return rt.physics.get();
}
#define WORLD                      \
    PhysicsWorld* w = world(rt);   \
    if (!w) return Value()

// ---- the world

GMFN(physics_world_create) {  // (metres per pixel): also changes the scale of the one there is
    if (rt.physics) {
        rt.physics->scale = F(D(0));
        rt.physics->updateSpeed = rt.dw.gen.gms2 ? rt.gameSpeed : rt.roomSpeed;
    } else {
        rt.physics = std::make_shared<PhysicsWorld>(rt, F(D(0)));
    }
    return Value();
}
GMFN(physics_world_gravity) { WORLD; w->setGravity(F(D(0)), F(D(1))); return Value(); }
GMFN(physics_world_update_speed) { WORLD; w->updateSpeed = I(0); return Value(); }
GMFN(physics_world_update_iterations) { WORLD; w->iterations = I(0); return Value(); }
GMFN(physics_pause_enable) { WORLD; w->paused = B(0); return Value(); }

// Draws the outlines of shapes and joints (phy_debug_render_*).
namespace {
struct Outlines : b2Draw {
    Runner& rt;
    float pixels;
    bool ownColour;  // physics_draw_debug: in the drawing colour
    Outlines(Runner& r, float scale, bool own) : rt(r), pixels(1 / scale), ownColour(own) {}
    uint32_t colour(const b2Color& c) const {
        if (ownColour) return G.color;
        auto part = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.f, 1.f) * 255); };
        return part(c.r) | part(c.g) << 8 | part(c.b) << 16;
    }
    void line(const b2Vec2& a, const b2Vec2& b, uint32_t c) {
        G.drawLine(a.x * pixels, a.y * pixels, b.x * pixels, b.y * pixels, 1, c, c, G.alpha);
    }
    void DrawPolygon(const b2Vec2* v, int32 n, const b2Color& c) override {
        for (int i = 0; i < n; i++) line(v[i], v[(i + 1) % n], colour(c));
    }
    void DrawSolidPolygon(const b2Vec2* v, int32 n, const b2Color& c) override { DrawPolygon(v, n, c); }
    void DrawCircle(const b2Vec2& p, float32 r, const b2Color& c) override {
        G.drawEllipse((p.x - r) * pixels, (p.y - r) * pixels, (p.x + r) * pixels, (p.y + r) * pixels, true, colour(c), colour(c), G.alpha);
    }
    void DrawSolidCircle(const b2Vec2& p, float32 r, const b2Vec2& axis, const b2Color& c) override {
        DrawCircle(p, r, c);
        if (!ownColour) line(p, p + r * axis, colour(c));
    }
    void DrawParticles(const b2Vec2* p, float32 r, const b2ParticleColor*, int32 n) override {
        for (int i = 0; i < n; i++) DrawCircle(p[i], r, b2Color(1, 1, 1));
    }
    void DrawSegment(const b2Vec2& a, const b2Vec2& b, const b2Color& c) override { line(a, b, colour(c)); }
    void DrawTransform(const b2Transform& t) override {
        line(t.p, t.p + 0.4f * t.q.GetXAxis(), 0x0000FF);
        line(t.p, t.p + 0.4f * t.q.GetYAxis(), 0x00FF00);
    }
};
}  // namespace
GMFN(physics_world_draw_debug) {
    WORLD;
    enum { SHAPES = 1, JOINTS = 2, CENTRES = 4, BOXES = 8, PAIRS = 64 };
    int f = I(0);
    Outlines d(rt, w->scale, false);
    d.SetFlags((f & SHAPES ? b2Draw::e_shapeBit : 0u) | (f & JOINTS ? b2Draw::e_jointBit : 0u) |
               (f & CENTRES ? b2Draw::e_centerOfMassBit : 0u) | (f & BOXES ? b2Draw::e_aabbBit : 0u) |
               (f & PAIRS ? b2Draw::e_pairBit : 0u));
    w->world().SetDebugDraw(&d);
    w->world().DrawDebugData();
    w->world().SetDebugDraw(nullptr);
    return Value();
}
GMFN(physics_draw_debug) {  // the calling instance's shapes and joints
    if (!self || !self->physics) return Value();
    Outlines d(rt, self->physics->world->scale, true);
    const b2Body& b = *self->physics->body;
    const b2Color c(1, 1, 1);
    for (const b2Fixture* f = b.GetFixtureList(); f; f = f->GetNext()) {
        const b2Transform& t = b.GetTransform();
        if (f->GetType() == b2Shape::e_circle) {
            auto* s = static_cast<const b2CircleShape*>(f->GetShape());
            d.DrawCircle(b2Mul(t, s->m_p), s->m_radius, c);
        } else if (f->GetType() == b2Shape::e_polygon) {
            auto* s = static_cast<const b2PolygonShape*>(f->GetShape());
            b2Vec2 v[b2_maxPolygonVertices];
            for (int i = 0; i < s->m_count; i++) v[i] = b2Mul(t, s->m_vertices[i]);
            d.DrawPolygon(v, s->m_count, c);
        }
    }
    for (const b2JointEdge* e = b.GetJointList(); e; e = e->next)
        if (e->joint->GetType() != e_gearJoint) d.DrawSegment(e->joint->GetAnchorA(), e->joint->GetAnchorB(), c);
    return Value();
}

// ---- fixtures

static std::vector<std::unique_ptr<PhysicsFixture>> g_fixtures;
static PhysicsFixture* fixture(Runner& rt, int id) {
    if (id >= 0 && static_cast<size_t>(id) < g_fixtures.size() && g_fixtures[id]) return g_fixtures[id].get();
    rt.vm.error("A fixture does not exist");
    return nullptr;
}
GMFN(physics_fixture_create) {
    auto free = std::find(g_fixtures.begin(), g_fixtures.end(), nullptr);
    if (free == g_fixtures.end()) free = g_fixtures.insert(free, nullptr);
    *free = std::make_unique<PhysicsFixture>();
    return num(static_cast<double>(free - g_fixtures.begin()));
}
GMFN(physics_fixture_delete) {
    if (fixture(rt, I(0))) g_fixtures[I(0)].reset();
    return Value();
}
#define FIXTURE(name, what) \
    GMFN(physics_fixture_##name) { if (PhysicsFixture* f = fixture(rt, I(0))) { what; } return Value(); }
FIXTURE(set_kinematic, f->kinematic = true)
FIXTURE(set_density, f->density = F(D(1)))
FIXTURE(set_restitution, f->restitution = F(D(1)))
FIXTURE(set_friction, f->friction = F(D(1)))
FIXTURE(set_collision_group, f->group = I(1))
FIXTURE(set_sensor, f->sensor = B(1))
FIXTURE(set_linear_damping, f->linearDamping = F(D(1)))
FIXTURE(set_angular_damping, f->angularDamping = F(D(1)))
FIXTURE(set_awake, f->awake = B(1))
#undef FIXTURE
// The shapes, given in pixels.
static PhysicsFixture* shaped(Runner& rt, int id, PhysicsFixture::Shape shape) {
    PhysicsFixture* f = world(rt) ? fixture(rt, id) : nullptr;
    if (f) {
        f->shape = shape;
        f->points.clear();
    }
    return f;
}
GMFN(physics_fixture_set_circle_shape) {
    if (auto* f = shaped(rt, I(0), PhysicsFixture::Circle)) f->radius = F(D(1)) * rt.physics->scale;
    return Value();
}
GMFN(physics_fixture_set_box_shape) {  // (fixture, half width, half height)
    if (auto* f = shaped(rt, I(0), PhysicsFixture::Box))
        for (int i = 0; i < 2; i++) f->values[i] = F(D(i + 1)) * rt.physics->scale;
    return Value();
}
GMFN(physics_fixture_set_edge_shape) {  // (fixture, x1, y1, x2, y2)
    if (auto* f = shaped(rt, I(0), PhysicsFixture::Edge))
        for (int i = 0; i < 4; i++) f->values[i] = F(D(i + 1)) * rt.physics->scale;
    return Value();
}
GMFN(physics_fixture_set_polygon_shape) { shaped(rt, I(0), PhysicsFixture::Polygon); return Value(); }
GMFN(physics_fixture_set_chain_shape) {
    if (auto* f = shaped(rt, I(0), PhysicsFixture::Chain)) f->loop = B(1);
    return Value();
}
GMFN(physics_fixture_add_point) {
    WORLD;
    if (PhysicsFixture* f = fixture(rt, I(0))) f->points.push_back({F(D(1)) * w->scale, F(D(2)) * w->scale});
    return Value();
}
GMFN(physics_fixture_bind) {  // (fixture, target, [xoffset, yoffset]): the index of the last one bound
    PhysicsFixture* f = world(rt) ? fixture(rt, I(0)) : nullptr;
    int index = -1;
    if (!f) return num(index);
    std::vector<Instance*> targets;
    rt.collectTargets(I(1), self, other, targets);
    for (Instance* i : targets) index = rt.physics->bind(*f, i, D(2), D(3));
    return num(index);
}
GMFN(physics_remove_fixture) {  // (target, index)
    std::vector<Instance*> targets;
    rt.collectTargets(I(0), self, other, targets);
    for (Instance* i : targets) {
        if (!i->physics || I(1) < 0 || static_cast<size_t>(I(1)) >= i->physics->fixtures.size()) continue;
        b2Fixture*& f = i->physics->fixtures[I(1)];
        if (f) i->physics->body->DestroyFixture(f);
        f = nullptr;
    }
    return Value();
}
static b2Fixture* boundFixture(Instance* self, int index) {
    bool known = self && self->physics && index >= 0 && static_cast<size_t>(index) < self->physics->fixtures.size();
    return known ? self->physics->fixtures[index] : nullptr;
}
GMFN(physics_get_friction) { auto* f = boundFixture(self, I(0)); return num(f ? f->GetFriction() : 0); }
GMFN(physics_get_density) { auto* f = boundFixture(self, I(0)); return num(f ? f->GetDensity() : 0); }
GMFN(physics_get_restitution) { auto* f = boundFixture(self, I(0)); return num(f ? f->GetRestitution() : 0); }
GMFN(physics_set_friction) { if (auto* f = boundFixture(self, I(0))) f->SetFriction(F(D(1))); return Value(); }
GMFN(physics_set_restitution) { if (auto* f = boundFixture(self, I(0))) f->SetRestitution(F(D(1))); return Value(); }
GMFN(physics_set_density) {
    if (auto* f = boundFixture(self, I(0))) {
        f->SetDensity(F(D(1)));
        f->GetBody()->ResetMassData();
    }
    return Value();
}

// ---- forces on the calling instance: a position in pixels, the force in newtons

static b2Body* bodyOf(Runner& rt, Instance* self) {
    if (self && self->physics) return self->physics->body;
    rt.vm.error("The instance does not have an associated physics representation");
    return nullptr;
}
static b2Vec2 metres(Instance* self, double x, double y) {
    float s = self->physics->world->scale;
    return b2Vec2(F(x) * s, F(y) * s);
}
GMFN(physics_apply_force) {
    if (b2Body* b = bodyOf(rt, self)) b->ApplyForce(b2Vec2(F(D(2)), F(D(3))), metres(self, D(0), D(1)), true);
    return Value();
}
GMFN(physics_apply_impulse) {
    if (b2Body* b = bodyOf(rt, self)) b->ApplyLinearImpulse(b2Vec2(F(D(2)), F(D(3))), metres(self, D(0), D(1)), true);
    return Value();
}
GMFN(physics_apply_local_force) {
    if (b2Body* b = bodyOf(rt, self))
        b->ApplyForce(b->GetWorldVector(b2Vec2(F(D(2)), F(D(3)))), b->GetWorldPoint(metres(self, D(0), D(1))), true);
    return Value();
}
GMFN(physics_apply_local_impulse) {
    if (b2Body* b = bodyOf(rt, self))
        b->ApplyLinearImpulse(b->GetWorldVector(b2Vec2(F(D(2)), F(D(3)))), b->GetWorldPoint(metres(self, D(0), D(1))), true);
    return Value();
}
GMFN(physics_apply_angular_impulse) { if (b2Body* b = bodyOf(rt, self)) b->ApplyAngularImpulse(F(D(0)), true); return Value(); }
GMFN(physics_apply_torque) { if (b2Body* b = bodyOf(rt, self)) b->ApplyTorque(F(D(0)), true); return Value(); }
GMFN(physics_mass_properties) {  // (mass, x, y of its centre, inertia)
    if (b2Body* b = bodyOf(rt, self)) {
        b2MassData m;
        m.mass = F(D(0));
        m.center = metres(self, D(1), D(2));
        m.I = F(D(3));
        b->SetMassData(&m);
    }
    return Value();
}

// ---- questions

GMFN(physics_test_overlap) {  // (x, y, angle, target): would the calling instance touch it there?
    if (!self || !self->physics) return boolV(false);
    b2Transform there(metres(self, D(0), D(1)), b2Rot(radians(D(2))));
    std::vector<Instance*> targets;
    rt.collectTargets(I(3), self, other, targets);
    for (Instance* i : targets) {
        if (!i->physics) continue;
        for (b2Fixture* a = self->physics->body->GetFixtureList(); a; a = a->GetNext())
            for (b2Fixture* b = i->physics->body->GetFixtureList(); b; b = b->GetNext())
                if (b2TestOverlap(a->GetShape(), 0, b->GetShape(), 0, there, i->physics->body->GetTransform()))
                    return boolV(true);
    }
    return boolV(false);
}
// (x1, y1, x2, y2, target or array of targets, [all hits], [max fraction]): an array of structs - the
// nearest hit, or one per instance - or undefined.
GMFN(physics_raycast) {
    WORLD;
    b2RayCastInput ray;
    ray.p1.Set(F(D(0)) * w->scale, F(D(1)) * w->scale);
    ray.p2.Set(F(D(2)) * w->scale, F(D(3)) * w->scale);
    ray.maxFraction = argc > 6 && !ARG(6).isUndefined() ? F(D(6)) : 1;
    std::vector<Instance*> targets;
    if (const GMArray* a = ARG(4).arr()) {
        if (!a->rows.empty())
            for (const Value& v : a->rows[0]) rt.collectTargets(v.toInt(), self, other, targets);
    } else {
        rt.collectTargets(I(4), self, other, targets);
    }
    std::vector<Value> hits;
    double nearest = 2;
    for (Instance* i : targets) {
        if (!i->physics) continue;
        b2RayCastOutput best, out;
        best.fraction = b2_maxFloat;
        for (b2Fixture* f = i->physics->body->GetFixtureList(); f; f = f->GetNext())
            if (f->RayCast(&out, ray, 0) && out.fraction < best.fraction) best = out;
        if (best.fraction == b2_maxFloat || (!B(5) && best.fraction >= nearest)) continue;
        Value st = rt.vm.newStruct(nullptr);
        std::pair<const char*, Value> fields[] = {
            {"normalX", num(best.normal.x)}, {"normalY", num(best.normal.y)}, {"fraction", num(best.fraction)},
            {"hitpointX", num(D(0) + best.fraction * (D(2) - D(0)))}, {"hitpointY", num(D(1) + best.fraction * (D(3) - D(1)))},
            {"instance", refV(RefKind::Instance, i->id)}};
        for (auto& [name, v] : fields) rt.vm.setInstanceVar(st.obj()->inst, rt.vm.varIdForName(name), v);
        if (!B(5)) hits.clear();
        nearest = best.fraction;
        hits.push_back(st);
    }
    if (hits.empty()) return Value();
    Value arr = Value::newArray();
    arr.writableArray()->rows.push_back(std::move(hits));
    return arr;
}

// ---- joints: two instances, points of the room in pixels

// Fills in the bodies and makes the joint; `set` gets the definition and the two bodies.
template <typename Def, typename Set> static Value makeJoint(Runner& rt, Value* args, int argc, int collide, Set set) {
    PhysicsWorld* w = world(rt);
    Instance *a = rt.findById(I(0)), *b = rt.findById(I(1));
    if (!w) return num(-1);
    if (!a || !b || !a->physics || !b->physics) {
        rt.vm.error("A joint needs two instances with a physics representation");
        return num(-1);
    }
    b2Body *ba = a->physics->body, *bb = b->physics->body;
    ba->SetAwake(true);
    bb->SetAwake(true);
    Def def;
    def.bodyA = ba;
    def.bodyB = bb;
    set(def, ba, bb);
    if (collide >= 0) def.collideConnected = B(collide);
    auto& joints = physicsJoints();
    auto free = std::find_if(joints.begin(), joints.end(), [](const PhysicsJoint& j) { return !j.joint; });
    if (free == joints.end()) free = joints.insert(free, PhysicsJoint());
    *free = {w, w->world().CreateJoint(&def)};
    return num(static_cast<double>(free - joints.begin()));
}
#define POINT(i) b2Vec2(F(D(i)) * rt.physics->scale, F(D((i) + 1)) * rt.physics->scale)
GMFN(physics_joint_distance_create) {
    return makeJoint<b2DistanceJointDef>(rt, args, argc, 6, [&](auto& d, b2Body* a, b2Body* b) { d.Initialize(a, b, POINT(2), POINT(4)); });
}
GMFN(physics_joint_rope_create) {
    return makeJoint<b2RopeJointDef>(rt, args, argc, 7, [&](auto& d, b2Body* a, b2Body* b) {
        d.localAnchorA = a->GetLocalPoint(POINT(2));
        d.localAnchorB = b->GetLocalPoint(POINT(4));
        d.maxLength = F(D(6)) * rt.physics->scale;
    });
}
GMFN(physics_joint_revolute_create) {
    return makeJoint<b2RevoluteJointDef>(rt, args, argc, 10, [&](auto& d, b2Body* a, b2Body* b) {
        d.Initialize(a, b, POINT(2));
        d.lowerAngle = radians(D(4));
        d.upperAngle = radians(D(5));
        d.enableLimit = B(6);
        d.maxMotorTorque = F(D(7));
        d.motorSpeed = F(D(8));
        d.enableMotor = B(9);
    });
}
GMFN(physics_joint_prismatic_create) {
    return makeJoint<b2PrismaticJointDef>(rt, args, argc, 12, [&](auto& d, b2Body* a, b2Body* b) {
        d.Initialize(a, b, POINT(2), b2Vec2(F(D(4)), F(D(5))));
        d.lowerTranslation = F(D(6)) * rt.physics->scale;
        d.upperTranslation = F(D(7)) * rt.physics->scale;
        d.enableLimit = B(8);
        d.maxMotorForce = F(D(9));
        d.motorSpeed = F(D(10));
        d.enableMotor = B(11);
    });
}
GMFN(physics_joint_pulley_create) {
    // The points on the instances count from the instances, and GameMaker takes them for metres.
    return makeJoint<b2PulleyJointDef>(rt, args, argc, 11, [&](auto& d, b2Body* a, b2Body* b) {
        d.Initialize(a, b, POINT(2), POINT(4), a->GetWorldPoint(b2Vec2(F(D(6)), F(D(7)))), b->GetWorldPoint(b2Vec2(F(D(8)), F(D(9)))),
                     F(D(10)));
    });
}
GMFN(physics_joint_wheel_create) {
    return makeJoint<b2WheelJointDef>(rt, args, argc, 11, [&](auto& d, b2Body* a, b2Body* b) {
        d.Initialize(a, b, POINT(2), b2Vec2(F(D(4)), F(D(5))));
        d.enableMotor = B(6);
        d.maxMotorTorque = F(D(7));
        d.motorSpeed = F(D(8));
        d.frequencyHz = F(D(9));
        d.dampingRatio = F(D(10));
    });
}
GMFN(physics_joint_weld_create) {
    return makeJoint<b2WeldJointDef>(rt, args, argc, 7, [&](auto& d, b2Body* a, b2Body* b) {
        d.Initialize(a, b, POINT(2));
        d.referenceAngle = -radians(D(4));
        d.frequencyHz = F(D(5));
        d.dampingRatio = F(D(6));
    });
}
GMFN(physics_joint_friction_create) {
    return makeJoint<b2FrictionJointDef>(rt, args, argc, 6, [&](auto& d, b2Body* a, b2Body* b) {
        d.Initialize(a, b, POINT(2));
        d.maxForce = F(D(4));
        d.maxTorque = F(D(5));
    });
}
#undef POINT
static b2Joint* joint(Runner& rt, int id) {
    auto& joints = physicsJoints();
    if (id >= 0 && static_cast<size_t>(id) < joints.size() && joints[id].joint) return joints[id].joint;
    rt.vm.error("A joint does not exist");
    return nullptr;
}
GMFN(physics_joint_gear_create) {  // (instances, revolute or prismatic joints, ratio)
    b2Joint *a = joint(rt, I(2)), *b = a ? joint(rt, I(3)) : nullptr;
    auto turns = [](b2Joint* j) { return j->GetType() == e_revoluteJoint || j->GetType() == e_prismaticJoint; };
    if (!a || !b || !turns(a) || !turns(b)) return num(-1);
    return makeJoint<b2GearJointDef>(rt, args, argc, -1, [&](auto& d, b2Body*, b2Body*) {
        d.joint1 = a;
        d.joint2 = b;
        d.ratio = F(D(4));
    });
}
GMFN(physics_joint_delete) {
    if (b2Joint* j = joint(rt, I(0))) destroyPhysicsJoint(j);
    return Value();
}
GMFN(physics_joint_enable_motor) {
    b2Joint* j = joint(rt, I(0));
    if (!j) return Value();
    j->GetBodyA()->SetAwake(true);
    j->GetBodyB()->SetAwake(true);
    if (j->GetType() == e_revoluteJoint) static_cast<b2RevoluteJoint*>(j)->EnableMotor(B(1));
    if (j->GetType() == e_prismaticJoint) static_cast<b2PrismaticJoint*>(j)->EnableMotor(B(1));
    if (j->GetType() == e_wheelJoint) static_cast<b2WheelJoint*>(j)->EnableMotor(B(1));
    return Value();
}

enum JointField {  // phy_joint_*
    JF_ANCHOR_1_X, JF_ANCHOR_1_Y, JF_ANCHOR_2_X, JF_ANCHOR_2_Y, JF_REACTION_FORCE_X, JF_REACTION_FORCE_Y,
    JF_REACTION_TORQUE, JF_MOTOR_SPEED, JF_ANGLE, JF_MOTOR_TORQUE, JF_MAX_MOTOR_TORQUE, JF_TRANSLATION, JF_SPEED,
    JF_MOTOR_FORCE, JF_MAX_MOTOR_FORCE, JF_LENGTH_1, JF_LENGTH_2, JF_DAMPING_RATIO, JF_FREQUENCY, JF_LOWER_ANGLE,
    JF_UPPER_ANGLE, JF_ANGLE_LIMITS, JF_MAX_LENGTH, JF_MAX_TORQUE, JF_MAX_FORCE
};
// A field a joint doesn't have reads as 0. Places and lengths are read in pixels (but set in metres).
static double jointValue(b2Joint* j, int field, float perSecond, float scale) {
    auto degrees = [](float r) { return r * 180.0f / b2_pi; };
    switch (field) {
        case JF_ANCHOR_1_X: return j->GetAnchorA().x / scale;
        case JF_ANCHOR_1_Y: return j->GetAnchorA().y / scale;
        case JF_ANCHOR_2_X: return j->GetAnchorB().x / scale;
        case JF_ANCHOR_2_Y: return j->GetAnchorB().y / scale;
        case JF_REACTION_FORCE_X: return j->GetReactionForce(perSecond).x;
        case JF_REACTION_FORCE_Y: return j->GetReactionForce(perSecond).y;
        case JF_REACTION_TORQUE: return j->GetReactionTorque(perSecond);
        default: break;
    }
    switch (j->GetType()) {
        case e_revoluteJoint: {
            auto* r = static_cast<b2RevoluteJoint*>(j);
            switch (field) {
                case JF_MOTOR_SPEED: return r->GetMotorSpeed();
                case JF_ANGLE: return r->GetJointAngle();
                case JF_MOTOR_TORQUE: return r->GetMotorTorque(perSecond);
                case JF_MAX_MOTOR_TORQUE: return r->GetMaxMotorTorque();
                case JF_LOWER_ANGLE: return degrees(r->GetLowerLimit());
                case JF_UPPER_ANGLE: return degrees(r->GetUpperLimit());
                case JF_ANGLE_LIMITS: return r->IsLimitEnabled();
                default: return 0;
            }
        }
        case e_prismaticJoint: {
            auto* p = static_cast<b2PrismaticJoint*>(j);
            switch (field) {
                case JF_MOTOR_SPEED: return p->GetMotorSpeed();
                case JF_TRANSLATION: return p->GetJointTranslation() / scale;
                case JF_SPEED: return p->GetJointSpeed();
                case JF_MOTOR_FORCE: return p->GetMotorForce(perSecond);
                case JF_MAX_MOTOR_FORCE: return p->GetMaxMotorForce();
                default: return 0;
            }
        }
        case e_wheelJoint: {
            auto* l = static_cast<b2WheelJoint*>(j);
            switch (field) {
                case JF_MOTOR_SPEED: return l->GetMotorSpeed();
                case JF_MOTOR_TORQUE: return l->GetMotorTorque(perSecond);
                case JF_MAX_MOTOR_TORQUE: return l->GetMaxMotorTorque();
                case JF_TRANSLATION: return l->GetJointTranslation() / scale;
                case JF_SPEED: return l->GetJointSpeed();
                case JF_DAMPING_RATIO: return l->GetSpringDampingRatio();
                case JF_FREQUENCY: return l->GetSpringFrequencyHz();
                default: return 0;
            }
        }
        case e_weldJoint: {
            auto* l = static_cast<b2WeldJoint*>(j);
            return field == JF_ANGLE           ? l->GetReferenceAngle()
                   : field == JF_DAMPING_RATIO ? l->GetDampingRatio()
                   : field == JF_FREQUENCY     ? l->GetFrequency()
                                               : 0;
        }
        case e_distanceJoint: {
            auto* l = static_cast<b2DistanceJoint*>(j);
            return field == JF_LENGTH_1        ? l->GetLength() / scale
                   : field == JF_DAMPING_RATIO ? l->GetDampingRatio()
                   : field == JF_FREQUENCY     ? l->GetFrequency()
                                               : 0;
        }
        case e_pulleyJoint: {
            auto* l = static_cast<b2PulleyJoint*>(j);
            return field == JF_LENGTH_1 ? l->GetLengthA() / scale : field == JF_LENGTH_2 ? l->GetLengthB() / scale : 0;
        }
        case e_ropeJoint: return field == JF_MAX_LENGTH ? static_cast<b2RopeJoint*>(j)->GetMaxLength() / scale : 0;
        case e_frictionJoint: {
            auto* l = static_cast<b2FrictionJoint*>(j);
            return field == JF_MAX_TORQUE ? l->GetMaxTorque() : field == JF_MAX_FORCE ? l->GetMaxForce() : 0;
        }
        default: return 0;
    }
}
GMFN(physics_joint_get_value) {
    b2Joint* j = joint(rt, I(0));
    return j ? num(jointValue(j, I(1), F(1.0 / physicsJoints()[I(0)].world->lastTimeStep),
                               physicsJoints()[I(0)].world->scale)) : Value();
}
GMFN(physics_joint_set_value) {
    b2Joint* j = joint(rt, I(0));
    if (!j) return Value();
    const float v = F(D(2));
    auto wake = [&] {
        j->GetBodyA()->SetAwake(true);
        j->GetBodyB()->SetAwake(true);
    };
    switch (j->GetType()) {
        case e_revoluteJoint: {
            auto* r = static_cast<b2RevoluteJoint*>(j);
            if (I(1) == JF_MOTOR_SPEED) wake(), r->SetMotorSpeed(v);
            if (I(1) == JF_MAX_MOTOR_TORQUE) wake(), r->SetMaxMotorTorque(v);
            if (I(1) == JF_LOWER_ANGLE) r->SetLimits(radians(v), r->GetUpperLimit());
            if (I(1) == JF_UPPER_ANGLE) r->SetLimits(r->GetLowerLimit(), radians(v));
            if (I(1) == JF_ANGLE_LIMITS) r->EnableLimit(v > 0.5f);
            break;
        }
        case e_prismaticJoint: {
            auto* p = static_cast<b2PrismaticJoint*>(j);
            if (I(1) == JF_MOTOR_SPEED) wake(), p->SetMotorSpeed(v);
            if (I(1) == JF_MAX_MOTOR_FORCE) p->SetMaxMotorForce(v);
            break;
        }
        case e_wheelJoint: {
            auto* l = static_cast<b2WheelJoint*>(j);
            if (I(1) == JF_MOTOR_SPEED) wake(), l->SetMotorSpeed(v);
            if (I(1) == JF_MAX_MOTOR_TORQUE) wake(), l->SetMaxMotorTorque(v);
            if (I(1) == JF_DAMPING_RATIO) l->SetSpringDampingRatio(v);
            if (I(1) == JF_FREQUENCY) l->SetSpringFrequencyHz(v);
            break;
        }
        case e_weldJoint: {
            auto* l = static_cast<b2WeldJoint*>(j);
            if (I(1) == JF_DAMPING_RATIO) l->SetDampingRatio(v);
            if (I(1) == JF_FREQUENCY) l->SetFrequency(v);
            break;
        }
        case e_distanceJoint: {
            auto* l = static_cast<b2DistanceJoint*>(j);
            if (I(1) == JF_LENGTH_1) l->SetLength(v);
            if (I(1) == JF_DAMPING_RATIO) l->SetDampingRatio(v);
            if (I(1) == JF_FREQUENCY) l->SetFrequency(v);
            break;
        }
        case e_ropeJoint:
            if (I(1) == JF_MAX_LENGTH) static_cast<b2RopeJoint*>(j)->SetMaxLength(v);
            break;
        case e_frictionJoint: {
            auto* l = static_cast<b2FrictionJoint*>(j);
            if (I(1) == JF_MAX_TORQUE) l->SetMaxTorque(v);
            if (I(1) == JF_MAX_FORCE) l->SetMaxForce(v);
            break;
        }
        default: break;
    }
    return Value();
}

// ---- particles

static b2ParticleColor particleColour(uint32_t c, double alpha) {
    return b2ParticleColor(static_cast<uint8>(c), static_cast<uint8>(c >> 8), static_cast<uint8>(c >> 16),
                           static_cast<uint8>(std::clamp(alpha, 0.0, 1.0) * 255));
}
static void* asData(int category) { return reinterpret_cast<void*>(static_cast<intptr_t>(category)); }
static int categoryAt(b2ParticleSystem& p, int i) {
    void* const* data = static_cast<const b2ParticleSystem&>(p).GetUserDataBuffer();
    return data ? static_cast<int>(reinterpret_cast<intptr_t>(data[i])) : 0;
}

GMFN(physics_particle_create) {  // (flags, x, y, hspeed, vspeed, colour, alpha, category)
    WORLD;
    b2ParticleDef d;
    d.flags = static_cast<uint32>(I(0));
    d.position.Set(F(D(1)) * w->scale, F(D(2)) * w->scale);
    d.velocity.Set(F(D(3)) * w->scale, F(D(4)) * w->scale);
    d.color = particleColour(C(5), D(6));
    d.userData = asData(I(7));
    return num(w->particles().CreateParticle(d));
}
GMFN(physics_particle_delete) {
    WORLD;
    if (I(0) >= 0 && I(0) < w->particles().GetParticleCount()) w->particles().DestroyParticle(I(0));
    return Value();
}
static void deleteInShape(PhysicsWorld* w, const b2Shape& shape, double x, double y) {
    w->particles().DestroyParticlesInShape(shape, b2Transform(b2Vec2(F(x) * w->scale, F(y) * w->scale), b2Rot(0)));
}
GMFN(physics_particle_delete_region_circle) {
    WORLD;
    b2CircleShape s;
    s.m_radius = F(D(2)) * w->scale;
    deleteInShape(w, s, D(0), D(1));
    return Value();
}
GMFN(physics_particle_delete_region_box) {
    WORLD;
    b2PolygonShape s;
    s.SetAsBox(F(D(2)) * w->scale, F(D(3)) * w->scale);
    deleteInShape(w, s, D(0), D(1));
    return Value();
}
GMFN(physics_particle_delete_region_poly) {  // (ds_list of x, y, x, y, ...)
    WORLD;
    auto* list = rt.ds->lists.get(I(0));
    if (!list) return Value();
    std::vector<b2Vec2> points;
    for (size_t i = 0; i + 1 < (*list).size() && points.size() < b2_maxPolygonVertices; i += 2)
        points.push_back(b2Vec2(F((*list)[i].num()) * w->scale, F((*list)[i + 1].num()) * w->scale));
    if (points.size() < 3) return Value();
    b2PolygonShape s;
    s.Set(points.data(), static_cast<int>(points.size()));
    deleteInShape(w, s, 0, 0);
    return Value();
}

static struct {
    b2ParticleGroupDef def;
    b2CircleShape circle;
    b2PolygonShape polygon;
    std::vector<b2Vec2> points;
} g_group;  // between physics_particle_group_begin and _end
GMFN(physics_particle_group_begin) {
    // (flags, group flags, x, y, angle, hspeed, vspeed, turn, colour, alpha, strength, category)
    WORLD;
    b2ParticleGroupDef& d = g_group.def;
    d.flags = static_cast<uint32>(I(0));
    d.groupFlags = static_cast<uint32>(I(1));
    d.position.Set(F(D(2)) * w->scale, F(D(3)) * w->scale);
    d.angle = -radians(D(4));
    d.linearVelocity.Set(F(D(5)) * w->scale, F(D(6)) * w->scale);
    d.angularVelocity = radians(D(7));
    d.color = particleColour(C(8), D(9));
    d.strength = F(D(10));
    d.userData = asData(I(11));
    return Value();
}
GMFN(physics_particle_group_circle) {
    WORLD;
    g_group.circle.m_radius = std::fabs(F(D(0)) * w->scale);
    g_group.def.shape = &g_group.circle;
    return Value();
}
GMFN(physics_particle_group_box) {
    WORLD;
    g_group.points.clear();
    g_group.polygon.SetAsBox(F(D(0) != 0 ? D(0) : 1) * w->scale, F(D(1) != 0 ? D(1) : 1) * w->scale);
    g_group.def.shape = &g_group.polygon;
    return Value();
}
GMFN(physics_particle_group_polygon) {
    WORLD;
    g_group.points.clear();
    g_group.polygon.m_count = 0;
    g_group.def.shape = &g_group.polygon;
    return Value();
}
GMFN(physics_particle_group_add_point) {
    WORLD;
    if (g_group.points.size() < b2_maxPolygonVertices)
        g_group.points.push_back(b2Vec2(F(D(0)) * w->scale, F(D(1)) * w->scale));
    return Value();
}
GMFN(physics_particle_group_end) {
    WORLD;
    if (g_group.def.shape == &g_group.polygon && g_group.points.size() >= 3)
        g_group.polygon.Set(g_group.points.data(), static_cast<int>(g_group.points.size()));
    if (!g_group.def.shape || (g_group.def.shape == &g_group.polygon && g_group.polygon.m_count < 3)) return num(-1);
    b2ParticleGroup* group = w->particles().CreateParticleGroup(g_group.def);
    auto free = std::find(w->groups.begin(), w->groups.end(), nullptr);
    if (free == w->groups.end()) free = w->groups.insert(free, nullptr);
    *free = group;
    return num(static_cast<double>(free - w->groups.begin()));
}
static b2ParticleGroup* group(PhysicsWorld* w, int i) {
    return i >= 0 && static_cast<size_t>(i) < w->groups.size() ? w->groups[i] : nullptr;
}
GMFN(physics_particle_group_join) {  // (to, from)
    WORLD;
    b2ParticleGroup *to = group(w, I(0)), *from = group(w, I(1));
    if (to && from && to != from) {
        w->particles().JoinParticleGroups(to, from);
        w->groups[I(1)] = nullptr;
    }
    return Value();
}
GMFN(physics_particle_group_delete) {
    WORLD;
    if (b2ParticleGroup* g = group(w, I(0))) {
        g->DestroyParticles(false);
        w->groups[I(0)] = nullptr;
    }
    return Value();
}
#define GROUP_VALUE(name, expression)                                          \
    GMFN(physics_particle_group_##name) {                                      \
        WORLD;                                                                 \
        const b2ParticleGroup* g = group(w, I(0));                             \
        return num(g && g->GetParticleCount() > 0 ? static_cast<double>(expression) : 0.0); \
    }
GROUP_VALUE(count, g->GetParticleCount())
GROUP_VALUE(get_mass, g->GetMass())
GROUP_VALUE(get_inertia, g->GetInertia())
GROUP_VALUE(get_centre_x, g->GetCenter().x / w->scale)
GROUP_VALUE(get_centre_y, g->GetCenter().y / w->scale)
GROUP_VALUE(get_vel_x, g->GetLinearVelocity().x / w->scale)
GROUP_VALUE(get_vel_y, g->GetLinearVelocity().y / w->scale)
GROUP_VALUE(get_ang_vel, g->GetAngularVelocity() * 180.0f / b2_pi)
GROUP_VALUE(get_x, g->GetPosition().x / w->scale)
GROUP_VALUE(get_y, g->GetPosition().y / w->scale)
GROUP_VALUE(get_angle, g->GetAngle() * 180.0f / b2_pi)
#undef GROUP_VALUE

// Calls f(index) for the particles a draw call picks.
template <typename Fn> static void eachDrawn(PhysicsWorld* w, int types, int category, Fn f) {
    b2ParticleSystem& p = w->particles();
    const uint32* flags = p.GetFlagsBuffer();
    for (int i = 0; i < p.GetParticleCount(); i++)
        if ((flags[i] == 0 || (flags[i] & static_cast<uint32>(types))) && (category == 0 || categoryAt(p, i) == category)) f(i);
}
GMFN(physics_particle_draw) {  // (types, category, sprite, subimg): in each particle's own colour
    WORLD;
    b2ParticleSystem& p = w->particles();
    if (p.GetParticleCount() == 0) return Value();
    const b2ParticleColor* colours = p.GetColorBuffer();
    eachDrawn(w, I(0), I(1), [&](int i) {
        const b2ParticleColor& c = colours[i];
        G.drawSprite(I(2), D(3), p.GetPositionBuffer()[i].x / w->scale, p.GetPositionBuffer()[i].y / w->scale, 1, 1, 0,
                     static_cast<uint32_t>(c.r | c.g << 8 | c.b << 16), c.a / 255.0);
    });
    return Value();
}
GMFN(physics_particle_draw_ext) {  // (..., xscale, yscale, angle, colour, alpha)
    WORLD;
    b2ParticleSystem& p = w->particles();
    eachDrawn(w, I(0), I(1), [&](int i) {
        G.drawSprite(I(2), D(3), p.GetPositionBuffer()[i].x / w->scale, p.GetPositionBuffer()[i].y / w->scale, D(4), D(5), D(6),
                     C(7), D(8));
    });
    return Value();
}

// Writes what is known about particles [from, to) to the start of a buffer: phy_particle_data_flag_*.
static void particleData(Runner& rt, PhysicsWorld* w, const Value& buffer, int fields, int from, int to) {
    std::vector<uint8_t>* out = bufferBytes(buffer.toInt());
    b2ParticleSystem& p = w->particles();
    if (!out || from < 0 || from >= p.GetParticleCount() || to > p.GetParticleCount()) return;
    std::vector<uint8_t> bytes;
    auto put = [&](auto v) {
        auto* b = reinterpret_cast<const uint8_t*>(&v);
        bytes.insert(bytes.end(), b, b + 4);
    };
    for (int i = from; i < to; i++) {
        if (fields & 1) put(p.GetFlagsBuffer()[i]);
        if (fields & 2) put(p.GetPositionBuffer()[i].x / w->scale), put(p.GetPositionBuffer()[i].y / w->scale);
        if (fields & 4) put(p.GetVelocityBuffer()[i].x / w->scale), put(p.GetVelocityBuffer()[i].y / w->scale);
        if (fields & 8) {
            const b2ParticleColor c = p.GetColorBuffer()[i];
            put(static_cast<uint32_t>(c.a) << 24 | static_cast<uint32_t>(c.r) << 16 | static_cast<uint32_t>(c.g) << 8 | c.b);
        }
        if (fields & 16) put(static_cast<int32_t>(categoryAt(p, i)));
    }
    if (out->size() < bytes.size()) out->resize(bytes.size());
    std::copy(bytes.begin(), bytes.end(), out->begin());
    (void)rt;
}
GMFN(physics_particle_get_data) { WORLD; particleData(rt, w, ARG(0), I(1), 0, w->particles().GetParticleCount()); return Value(); }
GMFN(physics_particle_get_data_particle) { WORLD; particleData(rt, w, ARG(1), I(2), I(0), I(0) + 1); return Value(); }
GMFN(physics_particle_group_get_data) {
    WORLD;
    if (b2ParticleGroup* g = group(w, I(0)))
        particleData(rt, w, ARG(1), I(2), g->GetBufferIndex(), g->GetBufferIndex() + g->GetParticleCount());
    return Value();
}

GMFN(physics_particle_count) { WORLD; return num(w->particles().GetParticleCount()); }
GMFN(physics_particle_get_max_count) { WORLD; return num(w->particles().GetMaxParticleCount()); }
GMFN(physics_particle_get_radius) { WORLD; return num(w->particles().GetRadius() / w->scale); }
GMFN(physics_particle_get_density) { WORLD; return num(w->particles().GetDensity()); }
GMFN(physics_particle_get_damping) { WORLD; return num(w->particles().GetDamping()); }
GMFN(physics_particle_get_gravity_scale) { WORLD; return num(w->particles().GetGravityScale()); }
GMFN(physics_particle_set_max_count) { WORLD; w->particles().SetMaxParticleCount(I(0)); return Value(); }
GMFN(physics_particle_set_radius) { WORLD; w->particles().SetRadius(F(D(0)) * w->scale); return Value(); }
GMFN(physics_particle_set_density) { WORLD; w->particles().SetDensity(F(D(0))); return Value(); }
GMFN(physics_particle_set_damping) { WORLD; w->particles().SetDamping(F(D(0))); return Value(); }
GMFN(physics_particle_set_gravity_scale) { WORLD; w->particles().SetGravityScale(F(D(0))); return Value(); }
GMFN(physics_particle_set_flags) {
    WORLD;
    if (I(0) >= 0 && I(0) < w->particles().GetParticleCount()) w->particles().SetParticleFlags(I(0), static_cast<uint32>(I(1)));
    return Value();
}
GMFN(physics_particle_set_category_flags) {
    WORLD;
    for (int i = 0; i < w->particles().GetParticleCount(); i++)
        if (I(0) == 0 || categoryAt(w->particles(), i) == I(0)) w->particles().SetParticleFlags(i, static_cast<uint32>(I(1)));
    return Value();
}
GMFN(physics_particle_set_group_flags) {
    WORLD;
    if (b2ParticleGroup* g = group(w, I(0))) g->SetGroupFlags(static_cast<uint32>(I(1)));
    return Value();
}
GMFN(physics_particle_get_group_flags) {
    WORLD;
    b2ParticleGroup* g = group(w, I(0));
    return num(g ? g->GetGroupFlags() : 0);
}
GMFN(physics_debug) { GM_UNUSED_FN_ARGS; return Value(); }

void registerPhysicsBuiltins(Runner& rt) {
    g_fixtures.clear();
    g_group = {};
    GMREG(physics_world_create); GMREG(physics_world_gravity); GMREG(physics_world_update_speed);
    GMREG(physics_world_update_iterations); GMREG(physics_world_draw_debug); GMREG(physics_pause_enable);
    GMREG(physics_draw_debug); GMREG(physics_debug);
    GMREG(physics_fixture_create); GMREG(physics_fixture_delete); GMREG(physics_fixture_set_kinematic);
    GMREG(physics_fixture_set_density); GMREG(physics_fixture_set_restitution); GMREG(physics_fixture_set_friction);
    GMREG(physics_fixture_set_collision_group); GMREG(physics_fixture_set_sensor); GMREG(physics_fixture_set_awake);
    GMREG(physics_fixture_set_linear_damping); GMREG(physics_fixture_set_angular_damping);
    GMREG(physics_fixture_set_circle_shape); GMREG(physics_fixture_set_box_shape); GMREG(physics_fixture_set_edge_shape);
    GMREG(physics_fixture_set_polygon_shape); GMREG(physics_fixture_set_chain_shape); GMREG(physics_fixture_add_point);
    GMREG(physics_fixture_bind); GMALIAS(physics_fixture_bind_ext, physics_fixture_bind); GMREG(physics_remove_fixture);
    GMREG(physics_get_friction); GMREG(physics_get_density); GMREG(physics_get_restitution);
    GMREG(physics_set_friction); GMREG(physics_set_density); GMREG(physics_set_restitution);
    GMREG(physics_apply_force); GMREG(physics_apply_impulse); GMREG(physics_apply_local_force);
    GMREG(physics_apply_local_impulse); GMREG(physics_apply_angular_impulse); GMREG(physics_apply_torque);
    GMREG(physics_mass_properties); GMREG(physics_test_overlap); GMREG(physics_raycast);
    GMREG(physics_joint_distance_create); GMREG(physics_joint_rope_create); GMREG(physics_joint_revolute_create);
    GMREG(physics_joint_prismatic_create); GMREG(physics_joint_pulley_create); GMREG(physics_joint_wheel_create);
    GMREG(physics_joint_weld_create); GMREG(physics_joint_friction_create); GMREG(physics_joint_gear_create);
    GMREG(physics_joint_delete); GMREG(physics_joint_enable_motor); GMREG(physics_joint_get_value);
    GMREG(physics_joint_set_value);
    GMREG(physics_particle_create); GMREG(physics_particle_delete); GMREG(physics_particle_delete_region_circle);
    GMREG(physics_particle_delete_region_box); GMREG(physics_particle_delete_region_poly);
    GMREG(physics_particle_group_begin); GMREG(physics_particle_group_circle); GMREG(physics_particle_group_box);
    GMREG(physics_particle_group_polygon); GMREG(physics_particle_group_add_point); GMREG(physics_particle_group_end);
    GMREG(physics_particle_group_join); GMREG(physics_particle_group_delete); GMREG(physics_particle_group_count);
    GMREG(physics_particle_group_get_mass); GMREG(physics_particle_group_get_inertia);
    GMREG(physics_particle_group_get_centre_x); GMREG(physics_particle_group_get_centre_y);
    GMREG(physics_particle_group_get_vel_x); GMREG(physics_particle_group_get_vel_y);
    GMREG(physics_particle_group_get_ang_vel); GMREG(physics_particle_group_get_x); GMREG(physics_particle_group_get_y);
    GMREG(physics_particle_group_get_angle); GMREG(physics_particle_group_get_data); GMREG(physics_particle_draw);
    GMREG(physics_particle_draw_ext); GMREG(physics_particle_get_data); GMREG(physics_particle_get_data_particle);
    GMREG(physics_particle_count); GMREG(physics_particle_get_max_count); GMREG(physics_particle_get_radius);
    GMREG(physics_particle_get_density); GMREG(physics_particle_get_damping); GMREG(physics_particle_get_gravity_scale);
    GMREG(physics_particle_set_max_count); GMREG(physics_particle_set_radius); GMREG(physics_particle_set_density);
    GMREG(physics_particle_set_damping); GMREG(physics_particle_set_gravity_scale); GMREG(physics_particle_set_flags);
    GMREG(physics_particle_set_category_flags); GMREG(physics_particle_set_group_flags);
    GMREG(physics_particle_get_group_flags);
}

}  // namespace gm
