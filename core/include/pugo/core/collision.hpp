#ifndef PUGO_CORE_COLLISION_HPP
#define PUGO_CORE_COLLISION_HPP

// Generic narrowphase (PE §6.3): every shape is a convex hull of up to 16
// points inflated by a radius. A circle is one point with a radius, a rounded
// segment two points, the egg its authored convex outline (PE §5.8: never a
// sphere substitute). Polygon pairs use the separating axis with reference-face
// clipping; anything involving a single point uses the closest feature.
// Manifolds include speculative points up to `margin` apart, which the solver
// uses as bounded continuous collision (no tunneling through thin guides).
//
// See also: docs/reference/core.md (Simulation)

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "pugo/core/math.hpp"

namespace pugo::core {

constexpr std::size_t kMaxHullPoints = 16;

struct Hull {
  std::array<Vec2, kMaxHullPoints> points{};
  std::array<Vec2, kMaxHullPoints>
      normals{};  // normals[i] faces edge points[i] → points[i+1]
  std::uint8_t count = 0;
  double radius = 0.0;
};

[[nodiscard]] Hull MakeCircle(double radius) noexcept;
[[nodiscard]] Hull MakeSegment(Vec2 first, Vec2 last, double radius) noexcept;
// Counter-clockwise convex points (3..16); the caller guarantees convexity.
[[nodiscard]] Hull MakePolygon(std::span<const Vec2> points,
                               double radius) noexcept;
[[nodiscard]] Hull MakeBox(double half_width, double half_height) noexcept;
// The authored 30 mm × 24 mm quail egg outline, long axis on local x, blunt
// end toward +x (meters).
[[nodiscard]] Hull MakeEgg() noexcept;

struct MassProperties {
  double area = 0.0;
  Vec2 centroid;
  double polar_moment = 0.0;  // second moment of area about the centroid (m^4)
};

// Area properties of a polygon hull (count >= 3), ignoring the radius.
[[nodiscard]] MassProperties PolygonProperties(const Hull& hull) noexcept;
// Re-expresses the hull relative to `origin` (used to center a body on its
// COM).
[[nodiscard]] Hull Shifted(const Hull& hull, Vec2 origin) noexcept;

struct Aabb {
  Vec2 lower;
  Vec2 upper;
};

[[nodiscard]] Aabb WorldBounds(const Hull& hull, Transform pose) noexcept;
[[nodiscard]] bool Overlaps(const Aabb& lhs, const Aabb& rhs) noexcept;

struct ContactPoint {
  Vec2 point;               // world point midway between the surfaces
  double separation = 0.0;  // negative when penetrating
};

struct Manifold {
  Vec2 normal;  // unit, from A toward B
  std::array<ContactPoint, 2> points{};
  std::uint8_t count = 0;
};

[[nodiscard]] Manifold Collide(const Hull& first, Transform first_pose,
                               const Hull& second, Transform second_pose,
                               double margin) noexcept;

}  // namespace pugo::core

#endif  // PUGO_CORE_COLLISION_HPP
