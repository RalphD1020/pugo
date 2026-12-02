// The reduced solver against independent oracles (PE §5.8 analytic
// references, §5.8a fracture criteria, §6.1 integrator).
//
// See also: core/include/pugo/core/world.hpp

#include <array>
#include <cmath>
#include <numbers>
#include <vector>

#include "harness.hpp"
#include "pugo/core/catalog.hpp"
#include "pugo/core/codec.hpp"
#include "pugo/core/collision.hpp"
#include "pugo/core/math.hpp"
#include "pugo/core/world.hpp"
#include "suites.hpp"

namespace {

using pugo::core::Body;
using pugo::core::FractureCause;
using pugo::core::Material;
using pugo::core::Rot;
using pugo::core::StaticShape;
using pugo::core::Vec2;
using pugo::core::World;
using pugo::test::Case;
using pugo::test::Context;

constexpr double kDelta = 1.0 / 240.0;

bool Near(double actual, double expected, double tolerance) {
  return std::abs(actual - expected) <= tolerance;
}

void AddFloor(World& world, Material material) {
  world.AddStatic(StaticShape{
      .hull = pugo::core::MakeSegment({.x = -1.0, .y = -0.0015},
                                      {.x = 1.0, .y = -0.0015}, 0.0015),
      .material = material,
      .owner = 0,
  });
}

std::vector<pugo::core::Fracture> Run(World& world, int ticks) {
  std::vector<pugo::core::Fracture> all;
  for (int tick = 0; tick < ticks; ++tick) {
    const auto batch = world.Step();
    all.insert(all.end(), batch.begin(), batch.end());
  }
  return all;
}

void FreeFallMatchesTheIntegrator(Context& ctx) {
  World world;
  world.AddBody(pugo::core::MakeMarbleBody(1, {.x = 0.0, .y = 1.0}));
  Run(world, 30);  // 120 substeps
  // Semi-implicit Euler: v_n = -g n h, y_n = y0 - g h² n(n+1)/2.
  const double substeps = 120.0;
  const Body& marble = *world.Find(1);
  ctx.Check(Near(marble.velocity.y, -9.81 * substeps * kDelta, 1e-12),
            "velocity");
  ctx.Check(
      Near(marble.pose.p.y,
           1.0 - (9.81 * kDelta * kDelta * substeps * (substeps + 1) / 2.0),
           1e-12),
      "position");
  // Within one step of the continuous 1/2 g t² at t = 0.5 s.
  ctx.Check(
      Near(marble.pose.p.y, 1.0 - (0.5 * 9.81 * 0.25), 9.81 * 0.5 * kDelta),
      "continuous");
}

void MarbleRollsDownAnIncline(Context& ctx) {
  // 10° incline; no-slip sphere: a = 5/7 g sin θ (μs 0.18 > 2/7 tan θ).
  const double angle = 10.0 * std::numbers::pi / 180.0;
  const Vec2 down{.x = std::cos(angle), .y = -std::sin(angle)};
  const Vec2 normal{.x = std::sin(angle), .y = std::cos(angle)};
  World world;
  world.AddStatic(StaticShape{
      .hull = pugo::core::MakeSegment(-2.0 * down, 2.0 * down, 0.0015),
      .material = Material::kStructural,
      .owner = 0,
  });
  world.AddBody(
      pugo::core::MakeMarbleBody(1, (0.0135 * normal) - (0.5 * down)));
  Run(world, 30);
  const Vec2 start = world.Find(1)->velocity;
  Run(world, 60);
  const double gained = pugo::core::Dot(world.Find(1)->velocity - start, down);
  const double expected = (5.0 / 7.0) * 9.81 * std::sin(angle) * 1.0;
  ctx.Check(Near(gained, expected, 0.05 * expected),
            "rolling acceleration within 5%");
  ctx.Check(world.Find(1)->spin < 0.0, "rolls clockwise down the slope");
}

void EggRestsWithoutDrift(Context& ctx) {
  World world;
  AddFloor(world, Material::kStructural);
  world.AddBody(pugo::core::MakeEggBody(1, {.x = 0.0, .y = 0.0125}, Rot{}));
  const auto fractures = Run(world, 120);
  const Body& egg = *world.Find(1);
  ctx.Check(fractures.empty(), "a resting egg never cracks");
  ctx.Check(pugo::core::Length(egg.velocity) < 0.01, "comes to rest");
  ctx.Check(Near(egg.pose.p.y, 0.012, 0.001), "on the floor, not through it");
  ctx.Check(world.TouchingCount() == 1, "one contact episode");
}

void DropsCrackOrSurvive(Context& ctx) {
  const auto drop = [](Material material, double height) {
    World world;
    AddFloor(world, material);
    world.AddBody(
        pugo::core::MakeEggBody(1, {.x = 0.0, .y = 0.012 + height}, Rot{}));
    return Run(world, 120);
  };
  const auto hard = drop(Material::kStructural, 0.12);
  ctx.Check(hard.size() == 1 && hard[0].cause == FractureCause::kImpact,
            "a 12 cm bare drop cracks");
  ctx.Check(drop(Material::kStructural, 0.004).empty(), "a 4 mm drop is safe");
  ctx.Check(drop(Material::kLiner, 0.12).empty(),
            "padding absorbs the same drop");
}

void BodiesCollideWithEachOther(Context& ctx) {
  World world;
  AddFloor(world, Material::kStructural);
  // The marble is added first, so the egg is the second body of the pair.
  Body marble = pugo::core::MakeMarbleBody(2, {.x = -0.05, .y = 0.012});
  marble.velocity = Vec2{.x = 0.3, .y = 0.0};
  world.AddBody(marble);
  world.AddBody(pugo::core::MakeEggBody(1, {.x = 0.0, .y = 0.012}, Rot{}));
  Run(world, 60);
  const double gap = world.Find(1)->pose.p.x - world.Find(2)->pose.p.x;
  ctx.Check(gap > 0.023,
            "the rolling marble stops at the egg, never through it");
  ctx.Check(world.Find(1)->pose.p.x > 0.0, "and nudges the egg forward");
}

void WedgedEggReportsOpposedLoads(Context& ctx) {
  // A slot narrower than the egg: walls push from both sides, plus a split
  // right wall, so several opposed pairs compete.
  World world;
  AddFloor(world, Material::kStructural);
  world.AddStatic(StaticShape{
      .hull = pugo::core::MakeSegment({.x = -0.0125, .y = 0.0},
                                      {.x = -0.0125, .y = 0.05}, 0.0015),
      .material = Material::kStructural,
      .owner = 0,
  });
  world.AddStatic(StaticShape{
      .hull = pugo::core::MakeSegment({.x = 0.0125, .y = 0.0},
                                      {.x = 0.0125, .y = 0.006}, 0.0015),
      .material = Material::kStructural,
      .owner = 0,
  });
  world.AddStatic(StaticShape{
      .hull = pugo::core::MakeSegment({.x = 0.0125, .y = 0.006},
                                      {.x = 0.0125, .y = 0.05}, 0.0015),
      .material = Material::kStructural,
      .owner = 0,
  });
  world.AddBody(pugo::core::MakeEggBody(1, {.x = 0.0, .y = 0.016},
                                        Rot{.c = 0.0, .s = 1.0}));
  const auto fractures = Run(world, 30);
  ctx.Check(fractures.empty(), "gravity alone cannot pinch an egg");
  ctx.Check(world.TouchingCount() >= 3, "touching both walls and the floor");
}

void EggSettlesInAValley(Context& ctx) {
  // Two 45° faces: both carry load, but their normals are not opposed.
  World world;
  world.AddStatic(StaticShape{
      .hull = pugo::core::MakeSegment({.x = -0.05, .y = 0.05},
                                      {.x = 0.0, .y = 0.0}, 0.0015),
      .material = Material::kStructural,
      .owner = 0,
  });
  world.AddStatic(StaticShape{
      .hull = pugo::core::MakeSegment({.x = 0.0, .y = 0.0},
                                      {.x = 0.05, .y = 0.05}, 0.0015),
      .material = Material::kStructural,
      .owner = 0,
  });
  world.AddBody(pugo::core::MakeEggBody(1, {.x = 0.0, .y = 0.02}, Rot{}));
  const auto fractures = Run(world, 120);
  ctx.Check(fractures.empty() && world.TouchingCount() == 2,
            "rests on both faces");
  ctx.Check(std::abs(world.Find(1)->pose.p.x) < 0.002,
            "centered in the valley");
}

void SeparatingContactsDoNothing(Context& ctx) {
  // Within the speculative margin but moving away: no impulse, no episode.
  World world;
  AddFloor(world, Material::kStructural);
  Body egg = pugo::core::MakeEggBody(1, {.x = 0.0, .y = 0.013}, Rot{});
  egg.velocity = Vec2{.x = 0.0, .y = 0.5};
  world.AddBody(egg);
  world.Step();
  ctx.Check(Near(world.Find(1)->velocity.y, 0.5 - (9.81 / 60.0), 1e-12),
            "only gravity acts: rises freely");
  ctx.Check(world.TouchingCount() == 0, "no contact episode");
}

void LiquidLagConservesAngularMomentum(Context& ctx) {
  World world;
  Body egg = pugo::core::MakeEggBody(1, {.x = 0.0, .y = 10.0}, Rot{});
  egg.spin = 10.0;
  world.AddBody(egg);
  const double momentum = egg.shell_inertia * egg.spin;
  Run(world, 6);
  const Body& spun = *world.Find(1);
  ctx.Check(Near((spun.shell_inertia * spun.spin) +
                     (spun.liquid_inertia * spun.liquid_spin),
                 momentum, 1e-15),
            "total angular momentum conserved");
  ctx.Check(spun.liquid_spin > 0.0 && spun.spin < 10.0,
            "contents spin up, shell slows");
  // After 0.1 s (= 2/3 of the 0.15 s relaxation) the gap shrinks by e^(-2/3).
  ctx.Check(
      Near(spun.spin - spun.liquid_spin, 10.0 * std::exp(-0.1 / 0.15), 1e-9),
      "exact exponential relaxation");
}

void BodiesAndStateRoundTrip(Context& ctx) {
  World world;
  AddFloor(world, Material::kStructural);
  world.AddBody(pugo::core::MakeEggBody(1, {.x = 0.0, .y = 0.014}, Rot{}));
  world.AddBody(pugo::core::MakeMarbleBody(2, {.x = 0.1, .y = 0.05}));
  Run(world, 20);
  ctx.Check(world.Find(1) != nullptr,
            "a gentle 2 mm settle keeps the egg intact");
  pugo::core::ByteWriter writer;
  world.Write(writer);
  World copy;
  AddFloor(copy, Material::kStructural);
  pugo::core::ByteReader reader(writer.Bytes());
  copy.Read(reader);
  ctx.Check(reader.Finished(), "state decodes exactly");
  pugo::core::ByteWriter again;
  copy.Write(again);
  ctx.Check(again.Bytes() == writer.Bytes(), "state re-encodes identically");
  Run(world, 30);
  Run(copy, 30);
  ctx.Check(world.Find(1)->pose.p.y == copy.Find(1)->pose.p.y,
            "restored world continues exactly");
  ctx.Check(copy.RemoveBody(2) && !copy.RemoveBody(2),
            "remove reports presence");
  ctx.Check(copy.Find(2) == nullptr && copy.Statics().size() == 1, "removed");

  pugo::core::ByteWriter too_many;
  too_many.U32(65);
  pugo::core::ByteReader overflow(too_many.Bytes());
  World rejected;
  rejected.Read(overflow);
  ctx.Check(overflow.Failed() && rejected.Bodies().empty(),
            "body count bounded");
  pugo::core::ByteWriter bad_role;
  bad_role.U32(1);
  bad_role.U32(1);
  bad_role.U8(7);
  pugo::core::ByteReader role(bad_role.Bytes());
  World unknown;
  unknown.Read(role);
  ctx.Check(role.Failed(), "unknown body role rejected");
}

void FractureRules(Context& ctx) {
  ctx.Check(Near(pugo::core::ImpactThreshold(0.0), 0.004, 1e-15),
            "4 mJ broadside");
  ctx.Check(Near(pugo::core::ImpactThreshold(1.0), 0.003, 1e-15),
            "3 mJ end-on");
  ctx.Check(Near(pugo::core::PinchThreshold(0.0), 7.0, 1e-12), "7 N broadside");
  ctx.Check(Near(pugo::core::PinchThreshold(1.0), 10.0, 1e-12), "10 N end-on");
  ctx.Check(
      Near(pugo::core::ShellShare(Material::kLiner), 1000.0 / 15000.0, 1e-15),
      "liner takes 14/15 of the work");
  ctx.Check(pugo::core::ShellShare(Material::kStructural) == 1.0,
            "a hard face gives it all");
  ctx.Check(
      pugo::core::NextPinchSeconds(0.01, 8.0 / 7.0, kDelta) == 0.01 + kDelta,
      "sustained load accumulates");
  ctx.Check(pugo::core::NextPinchSeconds(0.01, 6.0 / 7.0, kDelta) == 0.0,
            "relief resets");
  ctx.Check(pugo::core::ClassifyFracture(true, 1.0) == FractureCause::kImpact,
            "impact first");
  ctx.Check(pugo::core::ClassifyFracture(false, 0.02) == FractureCause::kPinch,
            "20 ms pinch");
  ctx.Check(pugo::core::ClassifyFracture(false, 0.019) == FractureCause::kNone,
            "not yet");
}

constexpr std::array<Case, 11> kCases = {
    {
        {.name = "egg_settles_in_a_valley", .run = EggSettlesInAValley},
        {.name = "separating_contacts_do_nothing",
         .run = SeparatingContactsDoNothing},
        {.name = "free_fall_matches_the_integrator",
         .run = FreeFallMatchesTheIntegrator},
        {.name = "marble_rolls_down_an_incline",
         .run = MarbleRollsDownAnIncline},
        {.name = "egg_rests_without_drift", .run = EggRestsWithoutDrift},
        {.name = "drops_crack_or_survive", .run = DropsCrackOrSurvive},
        {.name = "bodies_collide_with_each_other",
         .run = BodiesCollideWithEachOther},
        {.name = "wedged_egg_reports_opposed_loads",
         .run = WedgedEggReportsOpposedLoads},
        {
            .name = "liquid_lag_conserves_angular_momentum",
            .run = LiquidLagConservesAngularMomentum,
        },
        {.name = "bodies_and_state_round_trip", .run = BodiesAndStateRoundTrip},
        {.name = "fracture_rules", .run = FractureRules},
    },
};

}  // namespace

void pugo::tests::RunWorld(pugo::test::Totals& totals) {
  pugo::test::RunSuite("World", kCases, totals);
}
