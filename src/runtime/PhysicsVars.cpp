// The phy_* variables: what an instance's body is doing, in pixels and degrees.
#include <Box2D/Box2D.h>

#include <cmath>

#include "Builtins.h"
#include "BuiltinVars.h"
#include "Physics.h"
#include "Runner.h"

namespace gm {

static double speedOfGame(Runner& rt) {
    double s = rt.dw.gen.gms2 ? rt.gameSpeed : rt.roomSpeed;
    return s > 0 ? s : 60;
}
static double degrees(float radians) { return radians * 180.0f / b2_pi; }

Value getPhysicsVar(Runner& rt, Instance* self, int16_t id, int64_t index) {
    PhysicsObject* o = self->physics;
    if (!o) return id == BV_phy_collision_points ? Value(0.0) : Value();
    const b2Body& b = *o->body;
    const float scale = o->world->scale;
    const b2Vec2 v = b.GetLinearVelocity();
    auto contact = [&]() -> const PhysicsObject::Point* {
        size_t i = index > 0 ? static_cast<size_t>(index) : 0;
        return i < o->contacts.size() ? &o->contacts[i] : nullptr;
    };
    switch (id) {
        case BV_phy_active: return boolV(b.IsActive());
        case BV_phy_angular_damping: return Value(static_cast<double>(b.GetAngularDamping()));
        case BV_phy_angular_velocity: return Value(degrees(b.GetAngularVelocity()));
        case BV_phy_bullet: return boolV(b.IsBullet());
        case BV_phy_col_normal_x: return contact() ? Value(contact()->normalX) : Value();
        case BV_phy_col_normal_y: return contact() ? Value(contact()->normalY) : Value();
        case BV_phy_collision_points: return Value(static_cast<double>(o->contacts.size()));
        case BV_phy_collision_x: return contact() ? Value(contact()->x) : Value();
        case BV_phy_collision_y: return contact() ? Value(contact()->y) : Value();
        case BV_phy_com_x: return Value(static_cast<double>(b.GetWorldCenter().x / scale));
        case BV_phy_com_y: return Value(static_cast<double>(b.GetWorldCenter().y / scale));
        case BV_phy_dynamic: return boolV(b.GetType() == b2_dynamicBody);
        case BV_phy_fixed_rotation: return boolV(b.IsFixedRotation());
        case BV_phy_inertia: return Value(static_cast<double>(b.GetInertia()));
        case BV_phy_kinematic: return boolV(b.GetType() == b2_kinematicBody);
        case BV_phy_linear_damping: return Value(static_cast<double>(b.GetLinearDamping()));
        case BV_phy_linear_velocity_x: return Value(static_cast<double>(v.x / scale));
        case BV_phy_linear_velocity_y: return Value(static_cast<double>(v.y / scale));
        case BV_phy_mass: return Value(static_cast<double>(b.GetMass()));
        case BV_phy_position_x: return Value(static_cast<double>(b.GetPosition().x / scale));
        case BV_phy_position_y: return Value(static_cast<double>(b.GetPosition().y / scale));
        case BV_phy_position_xprevious: return Value(o->xprevious);
        case BV_phy_position_yprevious: return Value(o->yprevious);
        case BV_phy_rotation: return Value(degrees(b.GetAngle()));
        case BV_phy_sleeping: return boolV(!b.IsAwake());
        case BV_phy_speed: return Value(static_cast<double>(v.Length() / scale / static_cast<float>(speedOfGame(rt))));
        case BV_phy_speed_x: return Value(v.x / scale / speedOfGame(rt));
        case BV_phy_speed_y: return Value(v.y / scale / speedOfGame(rt));
        default: return Value();
    }
}

void setPhysicsVar(Runner& rt, Instance* self, int16_t id, const Value& value) {
    PhysicsObject* o = self->physics;
    if (!o) return;
    b2Body& b = *o->body;
    const float d = static_cast<float>(value.num()), scale = o->world->scale;
    b2Vec2 p = b.GetPosition(), v = b.GetLinearVelocity();
    bool moved = false, turned = false;
    switch (id) {
        case BV_phy_active: b.SetActive(value.truthy()); return;
        case BV_phy_angular_damping: b.SetAngularDamping(d); return;
        case BV_phy_linear_damping: b.SetLinearDamping(d); return;
        case BV_phy_bullet: b.SetBullet(value.truthy()); return;
        case BV_phy_fixed_rotation: b.SetFixedRotation(value.truthy()); return;
        case BV_phy_position_xprevious: o->xprevious = value.num(); return;
        case BV_phy_position_yprevious: o->yprevious = value.num(); return;
        case BV_phy_angular_velocity: b.SetAngularVelocity(d * b2_pi / 180.0f); break;
        case BV_phy_linear_velocity_x: v.x = d * scale; moved = true; break;
        case BV_phy_linear_velocity_y: v.y = d * scale; moved = true; break;
        case BV_phy_speed_x: v.x = static_cast<float>(value.num() * scale * speedOfGame(rt)); moved = true; break;
        case BV_phy_speed_y: v.y = static_cast<float>(value.num() * scale * speedOfGame(rt)); moved = true; break;
        case BV_phy_position_x: p.x = d * scale; turned = true; break;
        case BV_phy_position_y: p.y = d * scale; turned = true; break;
        case BV_phy_rotation: b.SetTransform(p, d * b2_pi / 180.0f); break;
        default: return;  // the others can only be read
    }
    // x, y and image_angle follow after the next physics step.
    if (moved) b.SetLinearVelocity(v);
    if (turned) b.SetTransform(p, b.GetAngle());
    b.SetAwake(true);
}

}  // namespace gm
