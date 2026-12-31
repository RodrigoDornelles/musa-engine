#include "musa-engine/domain/physics/world.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

#include <ode/ode.h>

#include "musa-engine/common/math/trig.hpp"
#include "musa-engine/domain/physics/ode_state.hpp"

namespace musa::physics {

namespace {

using math::Vec3;

constexpr unsigned kMaxContacts = 8;
constexpr unsigned kMaxSubsteps = 8;
constexpr unsigned kMaxBodies = 1024;
constexpr float kSleepLinear = 0.03f;
constexpr float kSleepAngular = 0.2f;
constexpr float kSleepSeconds = 0.5f;
constexpr float kBounceVelocity = 0.2f;
constexpr float kDepth2d = 10.0f;
constexpr float kDegrees = 0.017453292519943295f;

static_assert(sizeof(dReal) == sizeof(float));

unsigned worlds = 0;

void acquire() {
    if (worlds++ == 0) {
        dInitODE2(0);
        dAllocateODEDataForThread(dAllocateMaskAll);
    }
}

void release() {
    if (--worlds == 0) dCloseODE();
}

void rotation_matrix(const float* euler, dMatrix3 out) {
    const float sa = math::sin(euler[1]), ca = math::cos(euler[1]);
    const float sb = math::sin(euler[0]), cb = math::cos(euler[0]);
    const float sc = math::sin(euler[2]), cc = math::cos(euler[2]);
    out[0] = ca * cc + sa * sb * sc;
    out[1] = sa * sb * cc - ca * sc;
    out[2] = sa * cb;
    out[3] = 0;
    out[4] = cb * sc;
    out[5] = cb * cc;
    out[6] = -sb;
    out[7] = 0;
    out[8] = ca * sb * sc - sa * cc;
    out[9] = sa * sc + ca * sb * cc;
    out[10] = ca * cb;
    out[11] = 0;
}

Vec3 euler_from(const dReal* r) {
    const float m12 = r[6];
    const float pitch = static_cast<float>(math::asin(static_cast<double>(math::clamp(-m12, -1.0f, 1.0f))));
    if (std::fabs(m12) > 0.99999f) {
        const float yaw = static_cast<float>(math::atan2(static_cast<double>(-r[8]), static_cast<double>(r[0])));
        return {pitch, yaw, 0.0f};
    }
    const float yaw = static_cast<float>(math::atan2(static_cast<double>(r[2]), static_cast<double>(r[10])));
    const float roll = static_cast<float>(math::atan2(static_cast<double>(r[4]), static_cast<double>(r[5])));
    return {pitch, yaw, roll};
}

bool upright(Shape shape) { return shape == Shape::Cylinder || shape == Shape::Capsule; }

const dReal kUpright[12] = {1, 0, 0, 0, 0, 0, 1, 0, 0, -1, 0, 0};

Vec3 vec(const dReal* v) { return {v[0], v[1], v[2]}; }

struct Writer {
    std::vector<std::uint8_t>& out;
    template <class T>
    void put(const T& value) {
        const auto* p = reinterpret_cast<const std::uint8_t*>(&value);
        out.insert(out.end(), p, p + sizeof value);
    }
};

struct Reader {
    std::span<const std::uint8_t> in;
    bool ok = true;
    template <class T>
    T get() {
        T value{};
        if (in.size() < sizeof value) {
            ok = false;
            in = {};
            return value;
        }
        std::memcpy(&value, in.data(), sizeof value);
        in = in.subspan(sizeof value);
        return value;
    }
};

float damping_scale(float per_second, float step) { return per_second * step / (1.0f + per_second * step); }

Result<void> check(const BodyDesc& d, std::uint32_t dimension) {
    const auto positive = [](float v) { return v > 0.0f && v < 1.0e6f; };
    if (static_cast<std::uint32_t>(d.shape) > static_cast<std::uint32_t>(Shape::Capsule)) return failure("unknown shape");
    if (d.shape == Shape::Box && !(positive(d.size[0]) && positive(d.size[1]) && (dimension == 2 || positive(d.size[2])))) return failure("box size must be positive");
    if (d.shape != Shape::Box && !positive(d.radius)) return failure("radius must be positive");
    if (upright(d.shape) && !positive(d.height)) return failure("height must be positive");
    if (dimension == 2 && d.shape == Shape::Cylinder) return failure("cylinder is not available in 2D, use box or capsule");
    if (d.dynamic && !positive(d.mass)) return failure("mass must be positive");
    return {};
}

}

World::World(const Settings& settings) : settings_{settings} {
    acquire();
    world_ = dWorldCreate();
    contacts_ = dJointGroupCreate(0);
    dWorldSetGravity(world_, settings.gravity[0], settings.gravity[1], settings.dimension == 2 ? 0.0f : settings.gravity[2]);
    dWorldSetERP(world_, 0.2f);
    dWorldSetCFM(world_, 1.0e-5f);
    dWorldSetQuickStepNumIterations(world_, static_cast<int>(settings.iterations));
    const dReal none = 0;
    dWorldSetQuickStepDynamicIterationParameters(world_, &none, &none, nullptr);
    dWorldSetContactSurfaceLayer(world_, 0.001f);
    dWorldSetContactMaxCorrectingVel(world_, 3.0f);
    dWorldSetAutoDisableFlag(world_, 0);
}

World::~World() {
    dJointGroupDestroy(contacts_);
    for (Joint& joint : joints_) dJointDestroy(joint.joint);
    for (Body& entry : bodies_) destroy(entry);
    dWorldDestroy(world_);
    release();
}

Result<std::unique_ptr<World>> World::create(const Settings& s) {
    if (s.dimension != 2 && s.dimension != 3) return failure("dimension must be 2 or 3");
    if (!(s.fixed_step >= 1.0f / 1000.0f && s.fixed_step <= 0.1f)) return failure("fixedStep must be between 1/1000 and 0.1");
    if (s.iterations < 1 || s.iterations > 200) return failure("iterations must be between 1 and 200");
    return std::unique_ptr<World>{new World(s)};
}

void World::destroy(Body& entry) {
    if (entry.geom) dGeomDestroy(entry.geom);
    if (entry.body) dBodyDestroy(entry.body);
}

World::Body* World::find(std::uint32_t id) {
    const auto at = std::lower_bound(bodies_.begin(), bodies_.end(), id, [](const Body& b, std::uint32_t v) { return b.desc.id < v; });
    return at != bodies_.end() && at->desc.id == id ? &*at : nullptr;
}

const World::Body* World::find(std::uint32_t id) const { return const_cast<World*>(this)->find(id); }

World::Joint* World::find_joint(std::uint32_t id) {
    for (Joint& joint : joints_) {
        if (joint.id == id) return &joint;
    }
    return nullptr;
}

const World::Joint* World::find_joint(std::uint32_t id) const { return const_cast<World*>(this)->find_joint(id); }

void World::build(Body& entry) {
    const BodyDesc& d = entry.desc;
    const bool flat = settings_.dimension == 2;
    switch (d.shape) {
        case Shape::Box: entry.geom = dCreateBox(nullptr, d.size[0], d.size[1], flat ? kDepth2d : d.size[2]); break;
        case Shape::Sphere: entry.geom = dCreateSphere(nullptr, d.radius); break;
        case Shape::Cylinder: entry.geom = dCreateCylinder(nullptr, d.radius, d.height); break;
        case Shape::Capsule: entry.geom = dCreateCapsule(nullptr, d.radius, d.height); break;
    }
    dGeomSetData(entry.geom, reinterpret_cast<void*>(static_cast<std::uintptr_t>(d.id)));
    if (!d.dynamic) {
        place_static(entry);
        return;
    }
    entry.body = dBodyCreate(world_);
    dMass mass;
    switch (d.shape) {
        case Shape::Box: dMassSetBoxTotal(&mass, d.mass, d.size[0], d.size[1], flat ? std::min(d.size[0], d.size[1]) : d.size[2]); break;
        case Shape::Sphere: dMassSetSphereTotal(&mass, d.mass, d.radius); break;
        case Shape::Cylinder: dMassSetCylinderTotal(&mass, d.mass, 2, d.radius, d.height); break;
        case Shape::Capsule: dMassSetCapsuleTotal(&mass, d.mass, 2, d.radius, d.height); break;
    }
    dBodySetMass(entry.body, &mass);
    dGeomSetBody(entry.geom, entry.body);
    if (upright(d.shape)) dGeomSetOffsetRotation(entry.geom, kUpright);
    dBodySetPosition(entry.body, d.position[0], d.position[1], d.position[2]);
    dMatrix3 r;
    rotation_matrix(d.rotation, r);
    dBodySetRotation(entry.body, r);
    dBodySetDamping(entry.body, damping_scale(d.linear_damping, settings_.fixed_step), damping_scale(d.angular_damping, settings_.fixed_step));
    dBodySetLinearDampingThreshold(entry.body, 0);
    dBodySetAngularDampingThreshold(entry.body, 0);
}

void World::place_static(Body& entry) {
    const BodyDesc& d = entry.desc;
    dMatrix3 r;
    rotation_matrix(d.rotation, r);
    dGeomSetPosition(entry.geom, d.position[0], d.position[1], d.position[2]);
    if (upright(d.shape)) {
        dMatrix3 combined;
        dMultiply0_333(combined, r, kUpright);
        combined[3] = combined[7] = combined[11] = 0;
        dGeomSetRotation(entry.geom, combined);
    } else {
        dGeomSetRotation(entry.geom, r);
    }
}

Result<std::uint32_t> World::add_body(BodyDesc desc, Vec3 velocity) {
    if (auto ok = check(desc, settings_.dimension); !ok) return std::unexpected{ok.error()};
    if (bodies_.size() >= kMaxBodies) return failure("too many bodies");
    desc.id = next_body_++;
    if (settings_.dimension == 2) desc.position[2] = desc.rotation[0] = desc.rotation[1] = 0.0f;
    Body entry;
    entry.desc = desc;
    build(entry);
    if (entry.body) dBodySetLinearVel(entry.body, velocity.x(), velocity.y(), settings_.dimension == 2 ? 0.0f : velocity.z());
    bodies_.push_back(entry);
    return desc.id;
}

bool World::remove_body(std::uint32_t id) {
    Body* entry = find(id);
    if (!entry) return false;
    std::erase_if(joints_, [&](const Joint& joint) {
        if (joint.a != id && joint.b != id) return false;
        dJointDestroy(joint.joint);
        return true;
    });
    destroy(*entry);
    bodies_.erase(bodies_.begin() + (entry - bodies_.data()));
    std::erase_if(touching_, [&](const auto& pair) { return pair.first == id || pair.second == id; });
    wake_all();
    return true;
}

const BodyDesc* World::body(std::uint32_t id) const {
    const Body* entry = find(id);
    return entry ? &entry->desc : nullptr;
}

std::vector<std::uint32_t> World::body_ids() const {
    std::vector<std::uint32_t> ids;
    ids.reserve(bodies_.size());
    for (const Body& entry : bodies_) ids.push_back(entry.desc.id);
    return ids;
}

Vec3 World::position(std::uint32_t id) const {
    const Body* e = find(id);
    if (!e) return {};
    if (!e->body) return {e->desc.position[0], e->desc.position[1], e->desc.position[2]};
    return vec(dBodyGetPosition(e->body));
}

Vec3 World::rotation(std::uint32_t id) const {
    const Body* e = find(id);
    if (!e) return {};
    if (!e->body) return {e->desc.rotation[0], e->desc.rotation[1], e->desc.rotation[2]};
    return euler_from(dBodyGetRotation(e->body));
}

float World::angle(std::uint32_t id) const {
    const Body* e = find(id);
    if (!e) return 0.0f;
    if (!e->body) return e->desc.rotation[2];
    const dReal* r = dBodyGetRotation(e->body);
    return static_cast<float>(math::atan2(static_cast<double>(r[4]), static_cast<double>(r[0])));
}

Vec3 World::up(std::uint32_t id) const {
    const Body* e = find(id);
    if (!e) return {0, 1, 0};
    dMatrix3 local;
    const dReal* r = local;
    if (e->body) r = dBodyGetRotation(e->body);
    else rotation_matrix(e->desc.rotation, local);
    return {r[1], r[5], r[9]};
}

Vec3 World::velocity(std::uint32_t id) const {
    const Body* e = find(id);
    return e && e->body ? vec(dBodyGetLinearVel(e->body)) : Vec3{};
}

Vec3 World::angular_velocity(std::uint32_t id) const {
    const Body* e = find(id);
    return e && e->body ? vec(dBodyGetAngularVel(e->body)) : Vec3{};
}

bool World::sleeping(std::uint32_t id) const {
    const Body* e = find(id);
    return e && e->body && !dBodyIsEnabled(e->body);
}

bool World::settled() const {
    return std::all_of(bodies_.begin(), bodies_.end(), [](const Body& e) { return !e.body || !dBodyIsEnabled(e.body); });
}

void World::wake_all() {
    for (Body& e : bodies_) {
        if (!e.body) continue;
        dBodyEnable(e.body);
        e.quiet = 0;
    }
}

void World::wake(std::uint32_t id) {
    Body* e = find(id);
    if (!e || !e->body) return;
    dBodyEnable(e->body);
    e->quiet = 0;
}

void World::sleep(std::uint32_t id) {
    Body* e = find(id);
    if (!e || !e->body) return;
    dBodySetLinearVel(e->body, 0, 0, 0);
    dBodySetAngularVel(e->body, 0, 0, 0);
    dBodySetForce(e->body, 0, 0, 0);
    dBodySetTorque(e->body, 0, 0, 0);
    dBodyDisable(e->body);
    e->quiet = 0;
}

void World::set_position(std::uint32_t id, Vec3 value) {
    Body* e = find(id);
    if (!e) return;
    const float z = settings_.dimension == 2 ? 0.0f : value.z();
    if (e->body) {
        dBodySetPosition(e->body, value.x(), value.y(), z);
        wake(id);
        return;
    }
    e->desc.position[0] = value.x();
    e->desc.position[1] = value.y();
    e->desc.position[2] = z;
    place_static(*e);
    wake_all();
}

void World::set_rotation(std::uint32_t id, Vec3 euler) {
    Body* e = find(id);
    if (!e) return;
    const float angles[3] = {euler.x(), euler.y(), euler.z()};
    if (e->body) {
        dMatrix3 r;
        rotation_matrix(angles, r);
        dBodySetRotation(e->body, r);
        wake(id);
        return;
    }
    std::memcpy(e->desc.rotation, angles, sizeof angles);
    place_static(*e);
    wake_all();
}

void World::set_velocity(std::uint32_t id, Vec3 value) {
    Body* e = find(id);
    if (!e || !e->body) return;
    wake(id);
    dBodySetLinearVel(e->body, value.x(), value.y(), settings_.dimension == 2 ? 0.0f : value.z());
}

void World::set_angular_velocity(std::uint32_t id, Vec3 value) {
    Body* e = find(id);
    if (!e || !e->body) return;
    wake(id);
    const bool flat = settings_.dimension == 2;
    dBodySetAngularVel(e->body, flat ? 0.0f : value.x(), flat ? 0.0f : value.y(), value.z());
}

void World::apply_force(std::uint32_t id, Vec3 force, const Vec3* point) {
    Body* e = find(id);
    if (!e || !e->body) return;
    wake(id);
    if (point) dBodyAddForceAtPos(e->body, force.x(), force.y(), force.z(), point->x(), point->y(), point->z());
    else dBodyAddForce(e->body, force.x(), force.y(), force.z());
}

void World::apply_impulse(std::uint32_t id, Vec3 impulse, const Vec3* point) {
    Body* e = find(id);
    if (!e || !e->body) return;
    wake(id);
    const Vec3 v = vec(dBodyGetLinearVel(e->body)) + impulse * (1.0f / e->desc.mass);
    dBodySetLinearVel(e->body, v.x(), v.y(), settings_.dimension == 2 ? 0.0f : v.z());
    if (!point) return;
    const Vec3 torque = math::cross(*point - vec(dBodyGetPosition(e->body)), impulse);
    dVector3 local, world;
    dBodyVectorFromWorld(e->body, torque.x(), torque.y(), torque.z(), local);
    dMass mass;
    dBodyGetMass(e->body, &mass);
    const float ix = local[0] / mass.I[0], iy = local[1] / mass.I[5], iz = local[2] / mass.I[10];
    dBodyVectorToWorld(e->body, ix, iy, iz, world);
    const Vec3 w = vec(dBodyGetAngularVel(e->body)) + vec(world);
    set_angular_velocity(id, w);
}

void World::set_category(std::uint32_t id, std::uint32_t value) {
    Body* e = find(id);
    if (!e) return;
    e->desc.category = value;
    if (e->body) wake(id);
    else wake_all();
}

void World::set_mask(std::uint32_t id, std::uint32_t value) {
    Body* e = find(id);
    if (!e) return;
    e->desc.mask = value;
    if (e->body) wake(id);
    else wake_all();
}

Vec3 World::gravity() const { return {settings_.gravity[0], settings_.gravity[1], settings_.gravity[2]}; }

void World::set_gravity(Vec3 value) {
    settings_.gravity[0] = value.x();
    settings_.gravity[1] = value.y();
    settings_.gravity[2] = settings_.dimension == 2 ? 0.0f : value.z();
    dWorldSetGravity(world_, settings_.gravity[0], settings_.gravity[1], settings_.gravity[2]);
    wake_all();
}

void World::attach(Joint& entry) {
    switch (entry.type) {
        case JointType::Ball: entry.joint = dJointCreateBall(world_, nullptr); break;
        case JointType::Hinge: entry.joint = dJointCreateHinge(world_, nullptr); break;
        case JointType::Slider: entry.joint = dJointCreateSlider(world_, nullptr); break;
        case JointType::Fixed: entry.joint = dJointCreateFixed(world_, nullptr); break;
        case JointType::Universal: entry.joint = dJointCreateUniversal(world_, nullptr); break;
        case JointType::Hinge2: entry.joint = dJointCreateHinge2(world_, nullptr); break;
    }
    const Body* a = find(entry.a);
    const Body* b = find(entry.b);
    dJointAttach(entry.joint, a ? a->body : nullptr, b ? b->body : nullptr);
}

Result<std::uint32_t> World::add_joint(JointType type, std::uint32_t a, std::uint32_t b, Vec3 anchor, Vec3 axis, Vec3 axis2) {
    const Body* first = find(a);
    const Body* second = find(b);
    if (!first || !second) return failure("joint needs two bodies of this world");
    if (a == b) return failure("joint needs two different bodies");
    if (!first->body && !second->body) return failure("joint needs at least one dynamic body");
    if (type == JointType::Hinge2 && (!first->body || !second->body)) return failure("hinge2 needs two dynamic bodies");
    if (static_cast<std::uint32_t>(type) > static_cast<std::uint32_t>(JointType::Hinge2)) return failure("unknown joint type");
    if (settings_.dimension == 2) axis = {0, 0, 1};
    if (math::length(axis) == 0.0f || math::length(axis2) == 0.0f) return failure("joint axis cannot be zero");
    Joint entry{next_joint_++, type, a, b, nullptr};
    attach(entry);
    dJointID j = entry.joint;
    const float x = anchor.x(), y = anchor.y(), z = anchor.z();
    switch (type) {
        case JointType::Ball: dJointSetBallAnchor(j, x, y, z); break;
        case JointType::Hinge:
            dJointSetHingeAnchor(j, x, y, z);
            dJointSetHingeAxis(j, axis.x(), axis.y(), axis.z());
            break;
        case JointType::Slider: dJointSetSliderAxis(j, axis.x(), axis.y(), axis.z()); break;
        case JointType::Fixed: dJointSetFixed(j); break;
        case JointType::Universal:
            dJointSetUniversalAnchor(j, x, y, z);
            dJointSetUniversalAxis1(j, axis.x(), axis.y(), axis.z());
            dJointSetUniversalAxis2(j, axis2.x(), axis2.y(), axis2.z());
            break;
        case JointType::Hinge2: {
            dJointSetHinge2Anchor(j, x, y, z);
            const dReal one[3] = {axis.x(), axis.y(), axis.z()};
            const dReal two[3] = {axis2.x(), axis2.y(), axis2.z()};
            dJointSetHinge2Axes(j, one, two);
            break;
        }
    }
    joints_.push_back(entry);
    wake_all();
    return entry.id;
}

bool World::remove_joint(std::uint32_t id) {
    Joint* entry = find_joint(id);
    if (!entry) return false;
    dJointDestroy(entry->joint);
    joints_.erase(joints_.begin() + (entry - joints_.data()));
    wake_all();
    return true;
}

Result<void> World::set_limits(std::uint32_t id, float low, float high) {
    Joint* e = find_joint(id);
    if (!e) return failure("the joint was destroyed");
    if (low > high) return failure("limits need min <= max");
    void (*set)(dJointID, int, dReal) = nullptr;
    float scale = kDegrees;
    switch (e->type) {
        case JointType::Hinge: set = dJointSetHingeParam; break;
        case JointType::Universal: set = dJointSetUniversalParam; break;
        case JointType::Hinge2: set = dJointSetHinge2Param; break;
        case JointType::Slider: set = dJointSetSliderParam, scale = 1.0f; break;
        default: return failure("this joint has no limits");
    }
    set(e->joint, dParamLoStop, low * scale);
    set(e->joint, dParamHiStop, high * scale);
    set(e->joint, dParamLoStop, low * scale);
    wake_all();
    return {};
}

Result<void> World::set_motor(std::uint32_t id, float velocity, float force) {
    Joint* e = find_joint(id);
    if (!e) return failure("the joint was destroyed");
    if (force < 0) return failure("motor force cannot be negative");
    switch (e->type) {
        case JointType::Hinge:
            dJointSetHingeParam(e->joint, dParamVel, velocity * kDegrees);
            dJointSetHingeParam(e->joint, dParamFMax, force);
            break;
        case JointType::Universal:
            dJointSetUniversalParam(e->joint, dParamVel, velocity * kDegrees);
            dJointSetUniversalParam(e->joint, dParamFMax, force);
            break;
        case JointType::Hinge2:
            dJointSetHinge2Param(e->joint, dParamVel2, velocity * kDegrees);
            dJointSetHinge2Param(e->joint, dParamFMax2, force);
            break;
        case JointType::Slider:
            dJointSetSliderParam(e->joint, dParamVel, velocity);
            dJointSetSliderParam(e->joint, dParamFMax, force);
            break;
        default: return failure("this joint has no motor");
    }
    wake_all();
    return {};
}

float World::joint_value(std::uint32_t id) const {
    const Joint* e = find_joint(id);
    if (!e) return 0.0f;
    switch (e->type) {
        case JointType::Hinge: return dJointGetHingeAngle(e->joint) / kDegrees;
        case JointType::Universal: return dJointGetUniversalAngle1(e->joint) / kDegrees;
        case JointType::Hinge2: return dJointGetHinge2Angle1(e->joint) / kDegrees;
        case JointType::Slider: return dJointGetSliderPosition(e->joint);
        default: return 0.0f;
    }
}

bool World::joined(std::uint32_t a, std::uint32_t b) const {
    return std::any_of(joints_.begin(), joints_.end(), [&](const Joint& j) { return (j.a == a && j.b == b) || (j.a == b && j.b == a); });
}

void World::flatten(Body& e) {
    if (settings_.dimension != 2 || !e.body) return;
    const dReal* p = dBodyGetPosition(e.body);
    if (p[2] != 0) dBodySetPosition(e.body, p[0], p[1], 0);
    const dReal* v = dBodyGetLinearVel(e.body);
    dBodySetLinearVel(e.body, v[0], v[1], 0);
    const dReal* w = dBodyGetAngularVel(e.body);
    dBodySetAngularVel(e.body, 0, 0, w[2]);
    const dReal* q = dBodyGetQuaternion(e.body);
    if (q[1] != 0 || q[2] != 0) {
        const dQuaternion flat = {q[0], 0, 0, q[3]};
        dBodySetQuaternion(e.body, flat);
    }
}

void World::collide(std::vector<Contact>& events) {
    std::vector<std::pair<std::uint32_t, std::uint32_t>> now;
    std::vector<dReal> bounds(bodies_.size() * 6);
    for (std::size_t i = 0; i < bodies_.size(); ++i) dGeomGetAABB(bodies_[i].geom, &bounds[i * 6]);
    const auto awake = [](const Body& e) { return e.body && dBodyIsEnabled(e.body); };
    const auto overlapping = [&](std::size_t i, std::size_t j) {
        const Body& a = bodies_[i];
        const Body& b = bodies_[j];
        if (!(a.desc.category & b.desc.mask) || !(b.desc.category & a.desc.mask)) return false;
        const dReal* x = &bounds[i * 6];
        const dReal* y = &bounds[j * 6];
        if (x[0] > y[1] || y[0] > x[1] || x[2] > y[3] || y[2] > x[3] || x[4] > y[5] || y[4] > x[5]) return false;
        return joints_.empty() || !joined(a.desc.id, b.desc.id);
    };
    for (bool woke = true; woke;) {
        woke = false;
        for (std::size_t i = 0; i < bodies_.size(); ++i) {
            for (std::size_t j = i + 1; j < bodies_.size(); ++j) {
                Body& a = bodies_[i];
                Body& b = bodies_[j];
                if (!a.body || !b.body || awake(a) == awake(b) || !overlapping(i, j)) continue;
                dContactGeom probe;
                if (dCollide(a.geom, b.geom, 1, &probe, sizeof probe) == 0) continue;
                Body& sleeper = awake(a) ? b : a;
                dBodyEnable(sleeper.body);
                sleeper.quiet = 0;
                woke = true;
            }
        }
    }
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        for (std::size_t j = i + 1; j < bodies_.size(); ++j) {
            const Body& a = bodies_[i];
            const Body& b = bodies_[j];
            if (!a.body && !b.body) continue;
            if (!(a.desc.category & b.desc.mask) || !(b.desc.category & a.desc.mask)) continue;
            const std::pair<std::uint32_t, std::uint32_t> pair{a.desc.id, b.desc.id};
            const bool before = std::binary_search(touching_.begin(), touching_.end(), pair);
            if (!awake(a) && !awake(b)) {
                if (before) now.push_back(pair);
                continue;
            }
            if (!overlapping(i, j)) continue;
            dContact contact[kMaxContacts] = {};
            const int found = dCollide(a.geom, b.geom, kMaxContacts, &contact[0].geom, sizeof(dContact));
            const float bounce = std::max(a.desc.restitution, b.desc.restitution);
            const float friction = std::sqrt(std::max(0.0f, a.desc.friction * b.desc.friction));
            Contact deepest;
            bool hit = false;
            for (int k = 0; k < found; ++k) {
                dContact& c = contact[k];
                if (settings_.dimension == 2) {
                    const float nx = c.geom.normal[0], ny = c.geom.normal[1];
                    const float len = std::sqrt(nx * nx + ny * ny);
                    if (len < 0.7f) continue;
                    c.geom.normal[0] = nx / len;
                    c.geom.normal[1] = ny / len;
                    c.geom.normal[2] = 0;
                    c.geom.pos[2] = 0;
                }
                c.surface.mode = dContactApprox1;
                c.surface.mu = friction;
                if (bounce > 0.0f) {
                    c.surface.mode |= dContactBounce;
                    c.surface.bounce = bounce;
                    c.surface.bounce_vel = kBounceVelocity;
                }
                if (!hit || c.geom.depth > deepest.depth) {
                    deepest = {pair.first, pair.second, vec(c.geom.pos), vec(c.geom.normal), c.geom.depth, 0.0f};
                    hit = true;
                }
                dJointAttach(dJointCreateContact(world_, contacts_, &c), a.body, b.body);
            }
            if (!hit) continue;
            now.push_back(pair);
            if (before) continue;
            const auto point_velocity = [&](const Body& e) {
                if (!e.body) return Vec3{};
                dVector3 v;
                dBodyGetPointVel(e.body, deepest.position.x(), deepest.position.y(), deepest.position.z(), v);
                return vec(v);
            };
            deepest.speed = std::max(0.0f, math::dot(point_velocity(b) - point_velocity(a), deepest.normal));
            events.push_back(deepest);
        }
    }
    touching_ = std::move(now);
}

void World::step(float dt, std::vector<Contact>& events) {
    for (Body& e : bodies_) flatten(e);
    collide(events);
    dRandSetSeed(seed_);
    dWorldQuickStep(world_, dt);
    seed_ = static_cast<std::uint32_t>(dRandGetSeed());
    dJointGroupEmpty(contacts_);
    const auto quiet_steps = static_cast<std::uint32_t>(kSleepSeconds / dt);
    for (Body& e : bodies_) {
        if (!e.body) continue;
        flatten(e);
        if (!dBodyIsEnabled(e.body)) {
            e.quiet = 0;
            continue;
        }
        const Vec3 v = vec(dBodyGetLinearVel(e.body));
        const Vec3 w = vec(dBodyGetAngularVel(e.body));
        const bool quiet = math::length_squared(v) < kSleepLinear * kSleepLinear && math::length_squared(w) < kSleepAngular * kSleepAngular;
        e.quiet = quiet ? e.quiet + 1 : 0;
        if (settings_.auto_sleep && e.quiet >= quiet_steps) sleep(e.desc.id);
    }
}

void World::update(double dt, std::vector<Contact>& events) {
    accumulator_ += dt;
    const float h = settings_.fixed_step;
    std::vector<std::pair<Vec3, Vec3>> held;
    for (unsigned n = 0; accumulator_ >= static_cast<double>(h) - 1.0e-6; ++n) {
        if (n == kMaxSubsteps) {
            accumulator_ = 0.0;
            break;
        }
        std::size_t k = 0;
        for (const Body& e : bodies_) {
            if (!e.body) continue;
            if (n == 0) held.emplace_back(vec(dBodyGetForce(e.body)), vec(dBodyGetTorque(e.body)));
            else if (dBodyIsEnabled(e.body)) {
                dBodySetForce(e.body, held[k].first.x(), held[k].first.y(), held[k].first.z());
                dBodySetTorque(e.body, held[k].second.x(), held[k].second.y(), held[k].second.z());
            }
            ++k;
        }
        step(h, events);
        accumulator_ -= static_cast<double>(h);
    }
}

void World::save(std::vector<std::uint8_t>& out) const {
    Writer w{out};
    w.put(settings_);
    w.put(accumulator_);
    w.put(seed_);
    w.put(next_body_);
    w.put(next_joint_);
    w.put(static_cast<std::uint32_t>(bodies_.size()));
    for (const Body& e : bodies_) {
        w.put(e.desc);
        if (!e.body) continue;
        float state[kBodyStateFloats];
        read_body(e.body, state);
        w.put(state);
        w.put(e.quiet);
        w.put(static_cast<std::uint32_t>(dBodyIsEnabled(e.body) ? 1 : 0));
    }
    w.put(static_cast<std::uint32_t>(joints_.size()));
    for (const Joint& j : joints_) {
        w.put(j.id);
        w.put(j.type);
        w.put(j.a);
        w.put(j.b);
        const auto size = static_cast<std::uint32_t>(joint_state_size(j.joint));
        w.put(size);
        const std::size_t at = out.size();
        out.resize(at + size);
        read_joint(j.joint, out.data() + at);
    }
    w.put(static_cast<std::uint32_t>(touching_.size()));
    for (const auto& [a, b] : touching_) {
        w.put(a);
        w.put(b);
    }
}

Result<std::unique_ptr<World>> World::restore(std::span<const std::uint8_t> bytes) {
    const auto bad = [] { return failure("physics state is damaged"); };
    Reader r{bytes};
    const auto settings = r.get<Settings>();
    auto made = create(settings);
    if (!made || !r.ok) return bad();
    World& world = **made;
    world.accumulator_ = r.get<double>();
    world.seed_ = r.get<std::uint32_t>();
    world.next_body_ = r.get<std::uint32_t>();
    world.next_joint_ = r.get<std::uint32_t>();
    const auto bodies = r.get<std::uint32_t>();
    if (!r.ok || bodies > kMaxBodies) return bad();
    for (std::uint32_t i = 0; i < bodies; ++i) {
        Body e;
        e.desc = r.get<BodyDesc>();
        const std::uint32_t last = world.bodies_.empty() ? 0 : world.bodies_.back().desc.id;
        if (!r.ok || !check(e.desc, settings.dimension) || e.desc.id <= last) return bad();
        world.build(e);
        if (e.body) {
            struct State { float value[kBodyStateFloats]; };
            const State state = r.get<State>();
            e.quiet = r.get<std::uint32_t>();
            const bool enabled = r.get<std::uint32_t>() != 0;
            if (enabled) dBodyEnable(e.body);
            else dBodyDisable(e.body);
            write_body(e.body, state.value);
        }
        world.bodies_.push_back(e);
        if (!r.ok) return bad();
    }
    const auto joints = r.get<std::uint32_t>();
    if (!r.ok || joints > kMaxBodies) return bad();
    for (std::uint32_t i = 0; i < joints; ++i) {
        Joint j;
        j.id = r.get<std::uint32_t>();
        j.type = r.get<JointType>();
        j.a = r.get<std::uint32_t>();
        j.b = r.get<std::uint32_t>();
        const auto size = r.get<std::uint32_t>();
        if (!r.ok || static_cast<std::uint32_t>(j.type) > static_cast<std::uint32_t>(JointType::Hinge2) || !world.find(j.a) || !world.find(j.b)) return bad();
        world.attach(j);
        world.joints_.push_back(j);
        if (size != joint_state_size(j.joint) || r.in.size() < size) return bad();
        write_joint(j.joint, r.in.data());
        r.in = r.in.subspan(size);
    }
    const auto pairs = r.get<std::uint32_t>();
    if (!r.ok || pairs > r.in.size() / 8) return bad();
    for (std::uint32_t i = 0; i < pairs; ++i) {
        const auto a = r.get<std::uint32_t>();
        const auto b = r.get<std::uint32_t>();
        world.touching_.emplace_back(a, b);
    }
    return std::move(*made);
}

}
