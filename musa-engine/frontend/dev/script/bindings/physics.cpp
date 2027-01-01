#include "common.hpp"

namespace musa::script {

namespace {

constexpr unsigned kWorldSlots = 64;
constexpr unsigned kGenerations = 1u << 12;
constexpr unsigned kEpochs = 1u << 6;

std::uint64_t handle_of(const Host& host, std::size_t index) {
    return static_cast<std::uint64_t>((host.physics_epoch % kEpochs * kGenerations + host.physics_generations[index]) * kWorldSlots + index);
}

physics::World* world_at(WrenVM* vm, int slot, bool required = true) {
    double handle = 0;
    if (!require_number(vm, slot, handle)) return nullptr;
    Host& host = vm_of(vm).host();
    if (handle >= 0 && handle < 9.0e15) {
        const auto value = static_cast<std::uint64_t>(handle);
        const auto index = static_cast<std::size_t>(value % kWorldSlots);
        if (index < host.physics.size() && host.physics[index] && value == handle_of(host, index)) return host.physics[index].get();
    }
    if (required) fail(vm, "the physics world was destroyed");
    return nullptr;
}

bool require_id(WrenVM* vm, int slot, std::uint32_t& out) {
    double value = 0;
    if (!require_number(vm, slot, value)) return false;
    out = value >= 0 && value < 4.0e9 ? static_cast<std::uint32_t>(value) : 0;
    return true;
}

constexpr double kWordLimit = 4294967296.0;

bool is_word(double value) { return value >= -kWordLimit / 2 && value <= kWordLimit; }

std::uint32_t word_of(double value) {
    if (!is_word(value)) return 0u;
    if (value == kWordLimit) return UINT32_MAX;
    return static_cast<std::uint32_t>(static_cast<std::int64_t>(value));
}

double number_of(std::uint32_t word) {
    const auto exact = [](double value) { return static_cast<double>(static_cast<float>(value)) == value; };
    const double negative = static_cast<std::int32_t>(word);
    return word == UINT32_MAX || exact(word) || !exact(negative) ? word : negative;
}

bool require_values(WrenVM* vm, int slot, std::vector<double>& out, std::size_t first_word = 0, std::size_t words = 0) {
    wrenEnsureSlots(vm, slot + 2);
    if (!read_numbers(vm, slot, out)) return false;
    for (std::size_t i = 0; i < out.size(); ++i) {
        const double v = out[i];
        const bool word = i >= first_word && i < first_word + words;
        if (word ? !is_word(v) : !(v > -1.0e7 && v < 1.0e7)) {
            fail(vm, word ? "category and mask need a 32 bit word" : "physics values must be finite");
            return false;
        }
    }
    return true;
}

Vec3 vec3_at(const std::vector<double>& v, std::size_t at) { return {static_cast<float>(v[at]), static_cast<float>(v[at + 1]), static_cast<float>(v[at + 2])}; }

physics::World* body_world(WrenVM* vm, std::uint32_t& id) {
    physics::World* world = world_at(vm, 1);
    if (!world || !require_id(vm, 2, id)) return nullptr;
    if (!world->has_body(id)) {
        fail(vm, "the body was destroyed");
        return nullptr;
    }
    return world;
}

void set_vector(WrenVM* vm, const physics::World& world, Vec3 value) {
    make_vec(vm, 0, 1, world.dimension() == 2 ? 2 : 3, value.lanes);
}

void physics_create(WrenVM* vm) {
    std::vector<double> v;
    if (!require_values(vm, 1, v) || v.size() != 7) return;
    Host& host = vm_of(vm).host();
    physics::Settings settings;
    settings.dimension = v[0] == 2 ? 2 : v[0] == 3 ? 3 : 0;
    for (int i = 0; i < 3; ++i) settings.gravity[i] = static_cast<float>(v[1 + static_cast<std::size_t>(i)]);
    settings.fixed_step = static_cast<float>(v[4]);
    settings.iterations = v[5] >= 0 && v[5] < 1000 ? static_cast<std::uint32_t>(v[5]) : 0;
    settings.auto_sleep = v[6] != 0;
    auto world = physics::World::create(settings);
    if (!world) return fail(vm, world.error());
    std::size_t index = 0;
    while (index < host.physics.size() && host.physics[index]) ++index;
    if (index >= kWorldSlots) return fail(vm, "too many physics worlds");
    if (index == host.physics.size()) host.physics.push_back(std::move(*world));
    else host.physics[index] = std::move(*world);
    host.physics_generations.resize(std::max(host.physics_generations.size(), host.physics.size()));
    host.physics_generations[index] = (host.physics_generations[index] + 1) % kGenerations;
    wrenSetSlotDouble(vm, 0, static_cast<double>(handle_of(host, index)));
}

void physics_alive(WrenVM* vm) { wrenSetSlotBool(vm, 0, world_at(vm, 1, false) != nullptr); }

void physics_add(WrenVM* vm) {
    physics::World* world = world_at(vm, 1);
    std::vector<double> v;
    if (!world || !require_values(vm, 2, v, 12, 2) || v.size() != 23) return;
    const auto number = [&](std::size_t i) { return static_cast<float>(v[i]); };
    const auto bits = [&](std::size_t i) { return word_of(v[i]); };
    physics::BodyDesc d;
    d.dynamic = v[0] != 0;
    d.shape = static_cast<physics::Shape>(bits(1));
    for (std::size_t i = 0; i < 3; ++i) d.size[i] = number(2 + i);
    d.radius = number(5);
    d.height = number(6);
    d.mass = number(7);
    d.friction = number(8);
    d.restitution = number(9);
    d.linear_damping = number(10);
    d.angular_damping = number(11);
    d.category = bits(12);
    d.mask = bits(13);
    for (std::size_t i = 0; i < 3; ++i) d.position[i] = number(14 + i);
    for (std::size_t i = 0; i < 3; ++i) d.rotation[i] = number(17 + i);
    auto id = world->add_body(d, vec3_at(v, 20));
    if (!id) return fail(vm, id.error());
    wrenSetSlotDouble(vm, 0, *id);
}

void physics_has(WrenVM* vm) {
    physics::World* world = world_at(vm, 1);
    std::uint32_t id = 0;
    if (!world || wrenGetSlotType(vm, 2) != WREN_TYPE_NUM || !require_id(vm, 2, id)) {
        if (world) wrenSetSlotBool(vm, 0, false);
        return;
    }
    wrenSetSlotBool(vm, 0, world->has_body(id));
}

void physics_get(WrenVM* vm) {
    std::uint32_t id = 0, what = 0;
    physics::World* world = body_world(vm, id);
    if (!world || !require_id(vm, 3, what)) return;
    const physics::BodyDesc& d = *world->body(id);
    const bool flat = world->dimension() == 2;
    switch (what) {
        case 0: return set_vector(vm, *world, world->position(id));
        case 1:
            if (flat) return wrenSetSlotDouble(vm, 0, world->angle(id));
            return set_vector(vm, *world, world->rotation(id));
        case 2: return set_vector(vm, *world, world->velocity(id));
        case 3:
            if (flat) return wrenSetSlotDouble(vm, 0, world->angular_velocity(id).z());
            return set_vector(vm, *world, world->angular_velocity(id));
        case 4: return wrenSetSlotDouble(vm, 0, d.dynamic ? d.mass : 0.0);
        case 5: return set_vector(vm, *world, world->up(id));
        case 6: return wrenSetSlotBool(vm, 0, world->sleeping(id));
        case 7: return wrenSetSlotDouble(vm, 0, number_of(d.category));
        case 8: return wrenSetSlotDouble(vm, 0, number_of(d.mask));
        default: return wrenSetSlotBool(vm, 0, d.dynamic != 0);
    }
}

void physics_set(WrenVM* vm) {
    std::uint32_t id = 0, what = 0;
    std::vector<double> v;
    physics::World* world = body_world(vm, id);
    if (!world || !require_id(vm, 3, what) || !require_values(vm, 4, v, 0, what >= 8 ? 1 : 0)) return;
    const auto word = [&] { return v.empty() ? 0u : word_of(v[0]); };
    if (what <= 5 && v.size() < 3) return;
    const Vec3 value = what <= 5 ? vec3_at(v, 0) : Vec3{};
    const Vec3 point = what <= 5 && v.size() == 6 ? vec3_at(v, 3) : Vec3{};
    const Vec3* at = v.size() == 6 ? &point : nullptr;
    switch (what) {
        case 0: return world->set_position(id, value);
        case 1: return world->set_rotation(id, value);
        case 2: return world->set_velocity(id, value);
        case 3: return world->set_angular_velocity(id, value);
        case 4: return world->apply_force(id, value, at);
        case 5: return world->apply_impulse(id, value, at);
        case 6: return world->sleep(id);
        case 7: return world->wake(id);
        case 8: return world->set_category(id, word());
        default: return world->set_mask(id, word());
    }
}

void physics_remove(WrenVM* vm) {
    physics::World* world = world_at(vm, 1);
    std::uint32_t id = 0;
    if (world && require_id(vm, 2, id)) world->remove_body(id);
}

void physics_ids(WrenVM* vm) {
    physics::World* world = world_at(vm, 1);
    if (!world) return;
    wrenEnsureSlots(vm, 2);
    wrenSetSlotNewList(vm, 0);
    for (const std::uint32_t id : world->body_ids()) {
        wrenSetSlotDouble(vm, 1, id);
        wrenInsertInList(vm, 0, -1, 1);
    }
}

void physics_settled(WrenVM* vm) {
    if (physics::World* world = world_at(vm, 1)) wrenSetSlotBool(vm, 0, world->settled());
}

void physics_gravity(WrenVM* vm) {
    if (physics::World* world = world_at(vm, 1)) set_vector(vm, *world, world->gravity());
}

void physics_set_gravity(WrenVM* vm) {
    physics::World* world = world_at(vm, 1);
    std::vector<double> v;
    if (world && require_values(vm, 2, v) && v.size() == 3) world->set_gravity(vec3_at(v, 0));
}

void deliver(WrenVM* vm, const std::vector<physics::Contact>& events) {
    if (events.empty()) return wrenSetSlotNull(vm, 0);
    wrenEnsureSlots(vm, 2);
    wrenSetSlotNewList(vm, 0);
    for (const physics::Contact& c : events) {
        const double values[10] = {static_cast<double>(c.a), static_cast<double>(c.b), c.position.x(), c.position.y(), c.position.z(),
                                   c.normal.x(), c.normal.y(), c.normal.z(), c.depth, c.speed};
        for (const double value : values) {
            wrenSetSlotDouble(vm, 1, value);
            wrenInsertInList(vm, 0, -1, 1);
        }
    }
}

void physics_step(WrenVM* vm) {
    physics::World* world = world_at(vm, 1);
    double dt = 0;
    if (!world || !require_number(vm, 2, dt)) return;
    if (!(dt > 0.0 && dt <= 0.1)) return fail(vm, "step needs 0 < dt <= 0.1");
    std::vector<physics::Contact> events;
    world->step(static_cast<float>(dt), events);
    deliver(vm, events);
}

void physics_update(WrenVM* vm) {
    physics::World* world = world_at(vm, 1);
    double dt = 0;
    if (!world || !require_number(vm, 2, dt)) return;
    if (!(dt >= 0.0 && dt <= 1.0)) return fail(vm, "update needs 0 <= dt <= 1");
    std::vector<physics::Contact> events;
    world->update(dt, events);
    deliver(vm, events);
}

void physics_joint(WrenVM* vm) {
    physics::World* world = world_at(vm, 1);
    std::uint32_t type = 0, a = 0, b = 0;
    std::vector<double> v;
    if (!world || !require_id(vm, 2, type) || !require_id(vm, 3, a) || !require_id(vm, 4, b) || !require_values(vm, 5, v) || v.size() != 9) return;
    auto id = world->add_joint(static_cast<physics::JointType>(type), a, b, vec3_at(v, 0), vec3_at(v, 3), vec3_at(v, 6));
    if (!id) return fail(vm, id.error());
    wrenSetSlotDouble(vm, 0, *id);
}

void physics_limits(WrenVM* vm) {
    physics::World* world = world_at(vm, 1);
    std::uint32_t id = 0;
    double low = 0, high = 0;
    if (!world || !require_id(vm, 2, id) || !require_number(vm, 3, low) || !require_number(vm, 4, high)) return;
    if (auto ok = world->set_limits(id, static_cast<float>(low), static_cast<float>(high)); !ok) fail(vm, ok.error());
}

void physics_motor(WrenVM* vm) {
    physics::World* world = world_at(vm, 1);
    std::uint32_t id = 0;
    double velocity = 0, force = 0;
    if (!world || !require_id(vm, 2, id) || !require_number(vm, 3, velocity) || !require_number(vm, 4, force)) return;
    if (auto ok = world->set_motor(id, static_cast<float>(velocity), static_cast<float>(force)); !ok) fail(vm, ok.error());
}

void physics_joint_value(WrenVM* vm) {
    physics::World* world = world_at(vm, 1);
    std::uint32_t id = 0;
    if (world && require_id(vm, 2, id)) wrenSetSlotDouble(vm, 0, world->joint_value(id));
}

void physics_remove_joint(WrenVM* vm) {
    physics::World* world = world_at(vm, 1);
    std::uint32_t id = 0;
    if (world && require_id(vm, 2, id)) world->remove_joint(id);
}

void physics_destroy(WrenVM* vm) {
    if (!world_at(vm, 1, false)) return;
    const auto index = static_cast<std::size_t>(static_cast<std::uint64_t>(wrenGetSlotDouble(vm, 1)) % kWorldSlots);
    vm_of(vm).host().physics[index].reset();
}

}

void register_physics(Table& table) {
    table.add(true, "PhysicsWorld", "create_(_)", physics_create);
    table.add(true, "PhysicsWorld", "alive_(_)", physics_alive);
    table.add(true, "PhysicsWorld", "add_(_,_)", physics_add);
    table.add(true, "PhysicsWorld", "has_(_,_)", physics_has);
    table.add(true, "PhysicsWorld", "get_(_,_,_)", physics_get);
    table.add(true, "PhysicsWorld", "set_(_,_,_,_)", physics_set);
    table.add(true, "PhysicsWorld", "remove_(_,_)", physics_remove);
    table.add(true, "PhysicsWorld", "ids_(_)", physics_ids);
    table.add(true, "PhysicsWorld", "settled_(_)", physics_settled);
    table.add(true, "PhysicsWorld", "gravity_(_)", physics_gravity);
    table.add(true, "PhysicsWorld", "setGravity_(_,_)", physics_set_gravity);
    table.add(true, "PhysicsWorld", "step_(_,_)", physics_step);
    table.add(true, "PhysicsWorld", "update_(_,_)", physics_update);
    table.add(true, "PhysicsWorld", "joint_(_,_,_,_,_)", physics_joint);
    table.add(true, "PhysicsWorld", "limits_(_,_,_,_)", physics_limits);
    table.add(true, "PhysicsWorld", "motor_(_,_,_,_)", physics_motor);
    table.add(true, "PhysicsWorld", "jointValue_(_,_)", physics_joint_value);
    table.add(true, "PhysicsWorld", "removeJoint_(_,_)", physics_remove_joint);
    table.add(true, "PhysicsWorld", "destroy_(_)", physics_destroy);
}

}
