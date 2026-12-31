#include <ode/ode.h>

#include <string.h>

#include "config.h"
#include "objects.h"
#include "joints/ball.h"
#include "joints/fixed.h"
#include "joints/hinge.h"
#include "joints/hinge2.h"
#include "joints/joint.h"
#include "joints/slider.h"
#include "joints/universal.h"

#include "musa-engine/domain/physics/ode_state.hpp"

namespace musa::physics {

namespace {

template <class Body, class Visit>
void visit_body(Body* body, Visit visit) {
    visit(body->posr.pos, 3);
    visit(body->posr.R, 12);
    visit(body->q, 4);
    visit(body->lvel, 3);
    visit(body->avel, 3);
    visit(body->facc, 3);
    visit(body->tacc, 3);
}

template <class Real, class Integer>
struct Fields {
    Real real;
    Integer integer;

    template <std::size_t N>
    void values(dReal (&list)[N], std::size_t count) {
        for (std::size_t i = 0; i < count; ++i) real(list[i]);
    }

    template <std::size_t N>
    void vector(dReal (&list)[N]) { values(list, 3); }

    void quaternion(dQuaternion& q) { values(q, 4); }

    void motor(dxJointLimitMotor& m) {
        for (dReal* v : {&m.vel, &m.fmax, &m.lostop, &m.histop, &m.fudge_factor, &m.normal_cfm, &m.stop_erp, &m.stop_cfm, &m.bounce, &m.limit_err}) real(*v);
        integer(m.limit);
    }
};

template <class Real, class Integer>
void visit_joint(dxJoint* joint, Real real, Integer integer) {
    Fields<Real, Integer> f{real, integer};
    switch (joint->type()) {
        case dJointTypeBall: {
            auto& j = *static_cast<dxJointBall*>(joint);
            f.vector(j.anchor1), f.vector(j.anchor2), f.real(j.erp), f.real(j.cfm);
            break;
        }
        case dJointTypeHinge: {
            auto& j = *static_cast<dxJointHinge*>(joint);
            f.vector(j.anchor1), f.vector(j.anchor2), f.vector(j.axis1), f.vector(j.axis2), f.quaternion(j.qrel), f.motor(j.limot);
            break;
        }
        case dJointTypeSlider: {
            auto& j = *static_cast<dxJointSlider*>(joint);
            f.vector(j.axis1), f.quaternion(j.qrel), f.vector(j.offset), f.motor(j.limot);
            break;
        }
        case dJointTypeFixed: {
            auto& j = *static_cast<dxJointFixed*>(joint);
            f.quaternion(j.qrel), f.vector(j.offset), f.real(j.erp), f.real(j.cfm);
            break;
        }
        case dJointTypeUniversal: {
            auto& j = *static_cast<dxJointUniversal*>(joint);
            f.vector(j.anchor1), f.vector(j.anchor2), f.vector(j.axis1), f.vector(j.axis2), f.quaternion(j.qrel1), f.quaternion(j.qrel2);
            f.motor(j.limot1), f.motor(j.limot2);
            break;
        }
        case dJointTypeHinge2: {
            auto& j = *static_cast<dxJointHinge2*>(joint);
            f.vector(j.anchor1), f.vector(j.anchor2), f.vector(j.axis1), f.vector(j.axis2), f.real(j.c0), f.real(j.s0);
            f.vector(j.v1), f.vector(j.v2), f.vector(j.w1), f.vector(j.w2), f.motor(j.limot1), f.motor(j.limot2), f.real(j.susp_erp), f.real(j.susp_cfm);
            break;
        }
        default: break;
    }
}

}

void read_body(const dxBody* body, float* out) {
    visit_body(body, [&](const dReal* from, unsigned count) {
        memcpy(out, from, count * sizeof(float));
        out += count;
    });
}

void write_body(dxBody* body, const float* in) {
    visit_body(body, [&](dReal* to, unsigned count) {
        memcpy(to, in, count * sizeof(float));
        in += count;
    });
    for (dxGeom* geom = body->geom; geom; geom = dGeomGetBodyNext(geom)) dGeomMoved(geom);
}

std::size_t joint_state_size(const dxJoint* joint) {
    std::size_t count = 0;
    visit_joint(const_cast<dxJoint*>(joint), [&](dReal&) { ++count; }, [&](int&) { ++count; });
    return count * sizeof(float);
}

void read_joint(const dxJoint* joint, std::uint8_t* out) {
    const auto put = [&](const auto& value) {
        static_assert(sizeof value == sizeof(float));
        memcpy(out, &value, sizeof value);
        out += sizeof value;
    };
    visit_joint(const_cast<dxJoint*>(joint), [&](dReal& v) { put(v); }, [&](int& v) { put(v); });
}

void write_joint(dxJoint* joint, const std::uint8_t* in) {
    const auto get = [&](auto& value) {
        memcpy(&value, in, sizeof value);
        in += sizeof value;
    };
    visit_joint(joint, [&](dReal& v) { get(v); }, [&](int& v) { get(v); });
}

}
