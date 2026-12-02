#ifndef PUGO_CORE_MATH_HPP
#define PUGO_CORE_MATH_HPP

// Planar math for the deterministic kernel (PE §6, §8.1). Only +, -, *, / and
// sqrt reach authoritative state: IEEE-754 rounds them exactly, so native and
// Wasm agree bit for bit (DET-001). No platform sin/cos/exp in a step; a
// rotation is a unit (cos, sin) pair advanced by renormalized integration, and
// transcendental constants are compiled once per ruleset (`DetExp`).
//
// See also: docs/reference/core.md (Determinism)

#include <cmath>

namespace pugo::core {

struct Vec2 {
  double x = 0.0;
  double y = 0.0;
};

[[nodiscard]] constexpr Vec2 operator+(Vec2 lhs, Vec2 rhs) noexcept {
  return {.x = lhs.x + rhs.x, .y = lhs.y + rhs.y};
}
[[nodiscard]] constexpr Vec2 operator-(Vec2 lhs, Vec2 rhs) noexcept {
  return {.x = lhs.x - rhs.x, .y = lhs.y - rhs.y};
}
[[nodiscard]] constexpr Vec2 operator-(Vec2 value) noexcept {
  return {.x = -value.x, .y = -value.y};
}
[[nodiscard]] constexpr Vec2 operator*(double scale, Vec2 value) noexcept {
  return {.x = scale * value.x, .y = scale * value.y};
}
[[nodiscard]] constexpr double Dot(Vec2 lhs, Vec2 rhs) noexcept {
  return (lhs.x * rhs.x) + (lhs.y * rhs.y);
}
// z component of the 3D cross product.
[[nodiscard]] constexpr double Cross(Vec2 lhs, Vec2 rhs) noexcept {
  return (lhs.x * rhs.y) - (lhs.y * rhs.x);
}
// cross(w ẑ, r): the velocity of a point at offset r on a body spinning at w.
[[nodiscard]] constexpr Vec2 Cross(double spin, Vec2 offset) noexcept {
  return {.x = -spin * offset.y, .y = spin * offset.x};
}
// Counter-clockwise perpendicular.
[[nodiscard]] constexpr Vec2 Perp(Vec2 value) noexcept {
  return {.x = -value.y, .y = value.x};
}
[[nodiscard]] inline double Length(Vec2 value) noexcept {
  return std::sqrt(Dot(value, value));
}

// A unit rotation stored as (cos, sin).
struct Rot {
  double c = 1.0;
  double s = 0.0;
};

[[nodiscard]] constexpr Vec2 Rotate(Rot rot, Vec2 value) noexcept {
  return {.x = (rot.c * value.x) - (rot.s * value.y),
          .y = (rot.s * value.x) + (rot.c * value.y)};
}
[[nodiscard]] constexpr Vec2 InverseRotate(Rot rot, Vec2 value) noexcept {
  return {.x = (rot.c * value.x) + (rot.s * value.y),
          .y = (rot.c * value.y) - (rot.s * value.x)};
}
// Advance by angle `delta` (radians, small) and renormalize: the Box2D v3
// integration that keeps rotation free of platform trigonometry.
[[nodiscard]] inline Rot Integrate(Rot rot, double delta) noexcept {
  const double cosine = rot.c - (delta * rot.s);
  const double sine = rot.s + (delta * rot.c);
  const double magnitude = std::sqrt((cosine * cosine) + (sine * sine));
  return {.c = cosine / magnitude, .s = sine / magnitude};
}

struct Transform {
  Vec2 p;
  Rot q;
};

[[nodiscard]] constexpr Vec2 Apply(Transform transform, Vec2 local) noexcept {
  return Rotate(transform.q, local) + transform.p;
}

// e^x by range reduction and a fixed Taylor series: only +, *, / in a fixed
// order, so every target computes the same bits. For ruleset compilation
// (coupling coefficients are compile-time constants), never inside a step.
[[nodiscard]] constexpr double DetExp(double value) noexcept {
  // e^x = (e^(x/2^12))^(2^12) with |x/2^12| tiny, then 16 Taylor terms.
  constexpr int kHalvings = 12;
  constexpr int kTerms = 16;
  double reduced = value;
  for (int step = 0; step < kHalvings; ++step) {
    reduced *= 0.5;
  }
  double term = 1.0;
  double sum = 1.0;
  for (int order = 1; order <= kTerms; ++order) {
    term = term * reduced / static_cast<double>(order);
    sum += term;
  }
  for (int step = 0; step < kHalvings; ++step) {
    sum *= sum;
  }
  return sum;
}

}  // namespace pugo::core

#endif  // PUGO_CORE_MATH_HPP
