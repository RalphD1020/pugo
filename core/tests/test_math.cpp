// Planar math against hand-derived expectations and published constants.
//
// See also: core/include/pugo/core/math.hpp

#include <array>
#include <cmath>
#include <numbers>

#include "harness.hpp"
#include "pugo/core/math.hpp"
#include "suites.hpp"

namespace {

using pugo::core::Rot;
using pugo::core::Transform;
using pugo::core::Vec2;
using pugo::test::Case;
using pugo::test::Context;

bool Near(double actual, double expected, double tolerance) {
  return std::abs(actual - expected) <= tolerance;
}

void VectorAlgebra(Context& ctx) {
  const Vec2 first{.x = 3.0, .y = 4.0};
  const Vec2 second{.x = -1.0, .y = 2.0};
  const Vec2 sum = first + second;
  const Vec2 difference = first - second;
  const Vec2 negated = -first;
  const Vec2 scaled = 2.0 * second;
  ctx.Check(sum.x == 2.0 && sum.y == 6.0, "addition");
  ctx.Check(difference.x == 4.0 && difference.y == 2.0, "subtraction");
  ctx.Check(negated.x == -3.0 && negated.y == -4.0, "negation");
  ctx.Check(scaled.x == -2.0 && scaled.y == 4.0, "scaling");
  ctx.Check(pugo::core::Dot(first, second) == 5.0, "dot");
  ctx.Check(pugo::core::Cross(first, second) == 10.0, "cross");
  const Vec2 spun = pugo::core::Cross(2.0, Vec2{.x = 1.0, .y = 0.0});
  ctx.Check(spun.x == 0.0 && spun.y == 2.0,
            "w x r points along +y for +x offset");
  const Vec2 rotated = pugo::core::Perp(first);
  ctx.Check(rotated.x == -4.0 && rotated.y == 3.0,
            "counter-clockwise perpendicular");
  ctx.Check(pugo::core::Length(first) == 5.0, "3-4-5 length");
}

void RotationAndTransform(Context& ctx) {
  const Rot quarter{.c = 0.0, .s = 1.0};
  const Vec2 turned = pugo::core::Rotate(quarter, Vec2{.x = 1.0, .y = 0.0});
  ctx.Check(turned.x == 0.0 && turned.y == 1.0, "quarter turn");
  const Vec2 back = pugo::core::InverseRotate(quarter, turned);
  ctx.Check(back.x == 1.0 && back.y == 0.0, "inverse undoes rotation");
  const Transform pose{.p = {.x = 1.0, .y = 2.0}, .q = quarter};
  const Vec2 world = pugo::core::Apply(pose, Vec2{.x = 1.0, .y = 0.0});
  ctx.Check(world.x == 1.0 && world.y == 3.0, "rotate then translate");

  // 1000 steps of 0.001 rad approximate a 1 rad turn and stay unit length.
  Rot rot;
  for (int step = 0; step < 1000; ++step) {
    rot = pugo::core::Integrate(rot, 0.001);
  }
  ctx.Check(Near((rot.c * rot.c) + (rot.s * rot.s), 1.0, 1e-12),
            "integration stays normalized");
  ctx.Check(Near(std::atan2(rot.s, rot.c), 1.0, 1e-3),
            "integration approximates the angle");
}

void DeterministicExponential(Context& ctx) {
  ctx.Check(Near(pugo::core::DetExp(1.0), std::numbers::e, 1e-12), "e^1");
  ctx.Check(Near(pugo::core::DetExp(-0.5), 0.6065306597126334, 1e-12),
            "e^-0.5");
  ctx.Check(Near(pugo::core::DetExp(-5.0), 0.006737946999085467, 1e-12),
            "e^-5");
  ctx.Check(pugo::core::DetExp(0.0) == 1.0, "e^0 is exactly one");
}

constexpr std::array<Case, 3> kCases = {
    {
        {.name = "vector_algebra", .run = VectorAlgebra},
        {.name = "rotation_and_transform", .run = RotationAndTransform},
        {.name = "deterministic_exponential", .run = DeterministicExponential},
    },
};

}  // namespace

void pugo::tests::RunMath(pugo::test::Totals& totals) {
  pugo::test::RunSuite("Math", kCases, totals);
}
