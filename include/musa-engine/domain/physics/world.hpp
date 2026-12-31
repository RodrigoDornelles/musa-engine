#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "musa-engine/common/math/vec.hpp"
#include "musa-engine/common/result/result.hpp"

struct dxWorld;
struct dxBody;
struct dxGeom;
struct dxJoint;
struct dxJointGroup;

namespace musa::physics {

enum class Shape : std::uint32_t { Box, Sphere, Cylinder, Capsule };
enum class JointType : std::uint32_t { Ball, Hinge, Slider, Fixed, Universal, Hinge2 };

struct Settings {
    std::uint32_t dimension = 3;
    float gravity[3] = {0.0f, -9.81f, 0.0f};
    float fixed_step = 1.0f / 60.0f;
    std::uint32_t iterations = 20;
    std::uint32_t auto_sleep = 1;
};

struct BodyDesc {
    std::uint32_t id = 0;
    std::uint32_t dynamic = 1;
    Shape shape = Shape::Box;
    float size[3] = {1.0f, 1.0f, 1.0f};
    float radius = 0.5f;
    float height = 1.0f;
    float mass = 1.0f;
    float friction = 0.5f;
    float restitution = 0.0f;
    float linear_damping = 0.0f;
    float angular_damping = 0.0f;
    std::uint32_t category = 1;
    std::uint32_t mask = 0xffffffu;
    float position[3] = {};
    float rotation[3] = {};
};

struct Contact {
    std::uint32_t a = 0;
    std::uint32_t b = 0;
    math::Vec3 position;
    math::Vec3 normal;
    float depth = 0.0f;
    float speed = 0.0f;
};

class World {
public:
    static Result<std::unique_ptr<World>> create(const Settings& settings);
    static Result<std::unique_ptr<World>> restore(std::span<const std::uint8_t> bytes);
    ~World();
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    void save(std::vector<std::uint8_t>& out) const;

    Result<std::uint32_t> add_body(BodyDesc desc, math::Vec3 velocity);
    bool remove_body(std::uint32_t id);
    bool has_body(std::uint32_t id) const { return find(id) != nullptr; }
    const BodyDesc* body(std::uint32_t id) const;
    std::vector<std::uint32_t> body_ids() const;

    math::Vec3 position(std::uint32_t id) const;
    math::Vec3 rotation(std::uint32_t id) const;
    float angle(std::uint32_t id) const;
    math::Vec3 up(std::uint32_t id) const;
    math::Vec3 velocity(std::uint32_t id) const;
    math::Vec3 angular_velocity(std::uint32_t id) const;
    bool sleeping(std::uint32_t id) const;
    bool settled() const;

    void set_position(std::uint32_t id, math::Vec3 value);
    void set_rotation(std::uint32_t id, math::Vec3 euler);
    void set_velocity(std::uint32_t id, math::Vec3 value);
    void set_angular_velocity(std::uint32_t id, math::Vec3 value);
    void apply_force(std::uint32_t id, math::Vec3 force, const math::Vec3* point);
    void apply_impulse(std::uint32_t id, math::Vec3 impulse, const math::Vec3* point);
    void sleep(std::uint32_t id);
    void wake(std::uint32_t id);
    void set_category(std::uint32_t id, std::uint32_t value);
    void set_mask(std::uint32_t id, std::uint32_t value);

    Result<std::uint32_t> add_joint(JointType type, std::uint32_t a, std::uint32_t b, math::Vec3 anchor, math::Vec3 axis, math::Vec3 axis2);
    bool remove_joint(std::uint32_t id);
    Result<void> set_limits(std::uint32_t id, float low, float high);
    Result<void> set_motor(std::uint32_t id, float velocity, float force);
    float joint_value(std::uint32_t id) const;

    void step(float dt, std::vector<Contact>& events);
    void update(double dt, std::vector<Contact>& events);

    math::Vec3 gravity() const;
    void set_gravity(math::Vec3 value);
    std::uint32_t dimension() const { return settings_.dimension; }

private:
    struct Body {
        BodyDesc desc;
        dxBody* body = nullptr;
        dxGeom* geom = nullptr;
        std::uint32_t quiet = 0;
    };

    struct Joint {
        std::uint32_t id = 0;
        JointType type = JointType::Ball;
        std::uint32_t a = 0;
        std::uint32_t b = 0;
        dxJoint* joint = nullptr;
    };

    explicit World(const Settings& settings);

    Body* find(std::uint32_t id);
    const Body* find(std::uint32_t id) const;
    Joint* find_joint(std::uint32_t id);
    const Joint* find_joint(std::uint32_t id) const;
    void build(Body& entry);
    void attach(Joint& entry);
    void destroy(Body& entry);
    void place_static(Body& entry);
    void flatten(Body& entry);
    void wake_all();
    void collide(std::vector<Contact>& events);
    bool joined(std::uint32_t a, std::uint32_t b) const;

    Settings settings_;
    dxWorld* world_ = nullptr;
    dxJointGroup* contacts_ = nullptr;
    std::vector<Body> bodies_;
    std::vector<Joint> joints_;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> touching_;
    double accumulator_ = 0.0;
    std::uint32_t seed_ = 0;
    std::uint32_t next_body_ = 1;
    std::uint32_t next_joint_ = 1;
};

}
