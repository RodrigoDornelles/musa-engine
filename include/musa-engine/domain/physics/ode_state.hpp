#pragma once

#include <cstddef>
#include <cstdint>

struct dxBody;
struct dxJoint;

namespace musa::physics {

inline constexpr unsigned kBodyStateFloats = 3 + 12 + 4 + 3 + 3 + 3 + 3;

void read_body(const dxBody* body, float* out);
void write_body(dxBody* body, const float* in);
std::size_t joint_state_size(const dxJoint* joint);
void read_joint(const dxJoint* joint, std::uint8_t* out);
void write_joint(dxJoint* joint, const std::uint8_t* in);

}
