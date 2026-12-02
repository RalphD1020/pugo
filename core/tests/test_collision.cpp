// Narrowphase against hand-derived geometry: circles, rounded segments, boxes
// and the authored egg outline (PE §5.8, §6.3).
//
// See also: core/include/pugo/core/collision.hpp

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

#include "harness.hpp"
#include "pugo/core/collision.hpp"
#include "pugo/core/math.hpp"
#include "suites.hpp"

namespace {

using pugo::core::Hull;
using pugo::core::Manifold;
using pugo::core::Rot;
using pugo::core::Transform;
using pugo::test::Case;
using pugo::test::Context;

constexpr double kMargin = 0.002;

bool Near(double actual, double expected, double tolerance) {
  return std::abs(actual - expected) <= tolerance;
}

Transform At(double x_meters, double y_meters) {
  return Transform{.p = {.x = x_meters, .y = y_meters}, .q = Rot{}};
}

void HullConstruction(Context& ctx) {
  const Hull segment =
      pugo::core::MakeSegment({.x = 0.0, .y = 0.0}, {.x = 2.0, .y = 0.0}, 0.1);
  ctx.Check(segment.count == 2 && segment.radius == 0.1, "segment shape");
  ctx.Check(segment.normals[0].y == -1.0 && segment.normals[1].y == 1.0,
            "segment faces both ways");
  const Hull box = pugo::core::MakeBox(1.0, 0.5);
  ctx.Check(
      box.count == 4 && box.normals[0].y == -1.0 && box.normals[1].x == 1.0,
      "box normals point outward");
  const auto properties =
      pugo::core::PolygonProperties(pugo::core::MakeBox(1.0, 1.0));
  ctx.Check(Near(properties.area, 4.0, 1e-12), "box area");
  ctx.Check(Near(properties.centroid.x, 0.0, 1e-12) &&
                Near(properties.centroid.y, 0.0, 1e-12),
            "box centroid");
  // b h (b² + h²) / 12 for a 2 × 2 square.
  ctx.Check(Near(properties.polar_moment, 16.0 / 6.0, 1e-12),
            "box polar moment");
  const Hull moved = pugo::core::Shifted(box, {.x = 1.0, .y = 0.0});
  ctx.Check(moved.points[0].x == -2.0, "shifted relative to the origin");
}

void EggOutlineMatchesTheReference(Context& ctx) {
  const Hull egg = pugo::core::MakeEgg();
  ctx.Check(egg.count == 16 && egg.radius == 0.0,
            "authored 16-point convex outline");
  const auto box = pugo::core::WorldBounds(egg, Transform{});
  ctx.Check(Near(box.upper.x - box.lower.x, 0.030, 1e-12), "30 mm long");
  ctx.Check(Near(box.upper.y - box.lower.y, 0.024, 1e-12), "24 mm wide");
  const auto properties = pugo::core::PolygonProperties(egg);
  const double ellipse = std::numbers::pi * 0.015 * 0.012;
  ctx.Check(properties.area > 0.95 * ellipse && properties.area < ellipse,
            "inscribed outline area close to the ellipse");
  ctx.Check(properties.centroid.x > 0.0,
            "mass centroid sits toward the blunt end");
}

void BoundsOverlap(Context& ctx) {
  const auto circle =
      pugo::core::WorldBounds(pugo::core::MakeCircle(1.0), At(0.0, 0.0));
  ctx.Check(circle.lower.x == -1.0 && circle.upper.y == 1.0,
            "radius inflates bounds");
  const auto far =
      pugo::core::WorldBounds(pugo::core::MakeCircle(1.0), At(3.0, 0.0));
  ctx.Check(!pugo::core::Overlaps(circle, far), "apart");
  ctx.Check(pugo::core::Overlaps(
                circle, pugo::core::WorldBounds(pugo::core::MakeCircle(1.0),
                                                At(1.5, 1.5))),
            "overlapping");
}

void CirclePairs(Context& ctx) {
  const Hull ball = pugo::core::MakeCircle(0.01);
  const Manifold touching =
      pugo::core::Collide(ball, At(0.0, 0.0), ball, At(0.019, 0.0), kMargin);
  ctx.Check(touching.count == 1 && touching.normal.x == 1.0,
            "one point along the center line");
  ctx.Check(Near(touching.points[0].separation, -0.001, 1e-12), "1 mm overlap");
  ctx.Check(Near(touching.points[0].point.x, 0.0095, 1e-12),
            "midpoint between surfaces");
  ctx.Check(
      pugo::core::Collide(ball, At(0.0, 0.0), ball, At(0.05, 0.0), kMargin)
              .count == 0,
      "beyond the margin");
  const Manifold coincident =
      pugo::core::Collide(ball, At(0.0, 0.0), ball, At(0.0, 0.0), kMargin);
  ctx.Check(coincident.count == 1 && coincident.normal.x == 1.0,
            "coincident centers stay finite");
}

void CircleAgainstSegment(Context& ctx) {
  const Hull floor = pugo::core::MakeSegment({.x = -1.0, .y = 0.0},
                                             {.x = 1.0, .y = 0.0}, 0.0015);
  const Hull ball = pugo::core::MakeCircle(0.012);
  const Manifold resting =
      pugo::core::Collide(ball, At(0.2, 0.0125), floor, Transform{}, kMargin);
  ctx.Check(resting.count == 1 && Near(resting.normal.y, -1.0, 1e-12),
            "normal from ball to floor");
  ctx.Check(Near(resting.points[0].separation, -0.001, 1e-12),
            "rounded segment thickness counts");
  const Manifold end =
      pugo::core::Collide(floor, Transform{}, ball, At(1.01, 0.0), kMargin);
  ctx.Check(end.count == 1 && Near(end.normal.x, 1.0, 1e-12),
            "endpoint contact");
  const Manifold on_line =
      pugo::core::Collide(floor, Transform{}, ball, At(0.0, 0.0), kMargin);
  ctx.Check(on_line.count == 1 && on_line.normal.y == -1.0,
            "on-line center uses the face normal");
}

void CircleAgainstBox(Context& ctx) {
  const Hull box = pugo::core::MakeBox(0.01, 0.01);
  const Hull ball = pugo::core::MakeCircle(0.005);
  const Manifold face =
      pugo::core::Collide(box, Transform{}, ball, At(0.0, 0.014), kMargin);
  ctx.Check(face.count == 1 && Near(face.normal.y, 1.0, 1e-12),
            "outside a face");
  ctx.Check(Near(face.points[0].separation, -0.001, 1e-12), "face separation");
  const Manifold corner =
      pugo::core::Collide(box, Transform{}, ball, At(0.013, 0.013), kMargin);
  ctx.Check(corner.count == 1 && Near(corner.normal.x, std::sqrt(0.5), 1e-12),
            "corner region");
  const Manifold inside =
      pugo::core::Collide(box, Transform{}, ball, At(0.0, 0.008), kMargin);
  ctx.Check(inside.count == 1 && inside.normal.y == 1.0 &&
                Near(inside.points[0].separation, -0.007, 1e-12),
            "center inside pushes out through the shallowest face");
  ctx.Check(pugo::core::Collide(box, Transform{}, ball, At(0.0, 0.03), kMargin)
                    .count == 0,
            "far from the box");
  const Manifold reversed =
      pugo::core::Collide(ball, At(0.0, 0.014), box, Transform{}, kMargin);
  ctx.Check(reversed.count == 1 && Near(reversed.normal.y, -1.0, 1e-12),
            "argument order flips the normal");
}

void PolygonPairs(Context& ctx) {
  const Hull box = pugo::core::MakeBox(0.01, 0.01);
  const Manifold stacked =
      pugo::core::Collide(box, Transform{}, box, At(0.0, 0.0195), kMargin);
  ctx.Check(stacked.count == 2 && Near(stacked.normal.y, 1.0, 1e-12),
            "face contact has 2 points");
  ctx.Check(Near(stacked.points[0].separation, -0.0005, 1e-12),
            "shared penetration depth");
  ctx.Check(pugo::core::Collide(box, Transform{}, box, At(0.0, 0.03), kMargin)
                    .count == 0,
            "separated boxes");
  // A small box offset sideways: its incident face is clipped by the side
  // plane.
  const Hull small = pugo::core::MakeBox(0.005, 0.005);
  const Manifold clipped =
      pugo::core::Collide(box, Transform{}, small, At(0.012, 0.0149), kMargin);
  ctx.Check(clipped.count == 2 && Near(clipped.points[1].point.x, 0.01, 1e-12),
            "clipping keeps the overlap inside the reference face");
  // The second body offers the deeper axis: the reference face flips.
  const Hull wide = pugo::core::MakeBox(0.05, 0.005);
  const Manifold flipped =
      pugo::core::Collide(small, At(0.0, 0.0099), wide, Transform{}, kMargin);
  ctx.Check(flipped.count == 2 && Near(flipped.normal.y, -1.0, 1e-12),
            "flipped reference");
  // A tilted box: the far corner is beyond the margin and dropped.
  const Transform tilted{
      .p = {.x = 0.0, .y = 0.0215},
      .q = Rot{.c = std::cos(0.5), .s = std::sin(0.5)},
  };
  const Manifold leaning =
      pugo::core::Collide(box, Transform{}, box, tilted, kMargin);
  ctx.Check(leaning.count == 1, "only the near corner is a contact");
}

void EggAgainstAGuide(Context& ctx) {
  const Hull egg = pugo::core::MakeEgg();
  const Hull floor = pugo::core::MakeSegment({.x = -1.0, .y = 0.0},
                                             {.x = 1.0, .y = 0.0}, 0.0015);
  // Lying on its side: the lowest points are 12 mm below the center.
  const Manifold lying =
      pugo::core::Collide(egg, At(0.0, 0.0134), floor, Transform{}, kMargin);
  ctx.Check(lying.count >= 1 && Near(lying.normal.y, -1.0, 1e-12),
            "egg rests on the guide");
  ctx.Check(Near(lying.points[0].separation, -0.0001, 1e-9),
            "outline, not a circle");
  const Transform standing{.p = {.x = 0.0, .y = 0.0164},
                           .q = Rot{.c = 0.0, .s = 1.0}};
  const Manifold upright =
      pugo::core::Collide(egg, standing, floor, Transform{}, kMargin);
  double deepest = upright.points[0].separation;
  for (std::size_t index = 1; index < upright.count; ++index) {
    deepest = std::min(deepest, upright.points[index].separation);
  }
  ctx.Check(Near(deepest, -0.0001, 1e-9), "standing on its 15 mm pointed end");
}

constexpr std::array<Case, 8> kCases = {
    {
        {.name = "hull_construction", .run = HullConstruction},
        {.name = "egg_outline_matches_the_reference",
         .run = EggOutlineMatchesTheReference},
        {.name = "bounds_overlap", .run = BoundsOverlap},
        {.name = "circle_pairs", .run = CirclePairs},
        {.name = "circle_against_segment", .run = CircleAgainstSegment},
        {.name = "circle_against_box", .run = CircleAgainstBox},
        {.name = "polygon_pairs", .run = PolygonPairs},
        {.name = "egg_against_a_guide", .run = EggAgainstAGuide},
    },
};

}  // namespace

void pugo::tests::RunCollision(pugo::test::Totals& totals) {
  pugo::test::RunSuite("Collision", kCases, totals);
}
