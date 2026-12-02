// Established mechanical models against reference equations and published
// constants, never against the production functions (MODEL-01).
//
// See also: core/include/pugo/core/mechanics.hpp

#include <array>
#include <cmath>
#include <numbers>

#include "harness.hpp"
#include "pugo/core/mechanics.hpp"
#include "suites.hpp"

namespace {

using pugo::core::CamProfile;
using pugo::core::Mesh;
using pugo::core::SpurGear;
using pugo::core::TrainClass;
using pugo::test::Case;
using pugo::test::Context;

bool Near(double actual, double expected, double tolerance) {
  return std::abs(actual - expected) <= tolerance;
}

void SpurGearGeometry(Context& ctx) {
  const SpurGear pinion{.module = 0.001, .teeth = 20};
  const SpurGear wheel{.module = 0.001, .teeth = 40};
  ctx.Check(Near(pugo::core::ReferenceDiameter(pinion), 0.020, 1e-15),
            "d = m z");
  ctx.Check(Near(pugo::core::CenterDistance(pinion, wheel), 0.030, 1e-15),
            "a = m(z1+z2)/2");
  ctx.Check(pugo::core::MeshRatio(pinion, wheel) == -0.5,
            "external mesh reverses, 20:40");
}

void GearTrainsReduceToOneCoordinate(Context& ctx) {
  // 20 → 40 → 10: r = 1, -1/2, +2; J_eq = J0 + J1/4 + 4 J2.
  const std::array<SpurGear, 3> gears = {
      {
          {.module = 0.001, .teeth = 20},
          {.module = 0.001, .teeth = 40},
          {.module = 0.001, .teeth = 10},
      },
  };
  const std::array<double, 3> inertias = {1.0, 2.0, 3.0};
  const std::array<Mesh, 2> meshes = {
      {{.first = 0, .second = 1}, {.first = 2, .second = 1}}};
  const auto train = pugo::core::ReduceTrain(gears, inertias, meshes);
  ctx.Check(train.kind == TrainClass::kMobile, "a chain is mobile");
  ctx.Check(train.ratios[1] == -0.5 && train.ratios[2] == 2.0,
            "ratios propagate both ways");
  ctx.Check(Near(train.equivalent_inertia, 1.0 + 0.5 + 12.0, 1e-12),
            "J_eq = sum J_i r_i^2");
  // Mesh order is arbitrary: a mesh met before either gear is reached waits a
  // pass.
  const std::array<Mesh, 2> reordered = {
      {{.first = 1, .second = 2}, {.first = 0, .second = 1}}};
  const auto late = pugo::core::ReduceTrain(gears, inertias, reordered);
  ctx.Check(late.kind == TrainClass::kMobile && late.ratios[2] == 2.0,
            "order-independent result");

  // Three external gears in a closed loop cannot turn.
  const std::array<Mesh, 3> loop = {
      {{.first = 0, .second = 1},
       {.first = 1, .second = 2},
       {.first = 2, .second = 0}},
  };
  ctx.Check(pugo::core::ReduceTrain(gears, inertias, loop).kind ==
                TrainClass::kLocked,
            "odd external loop is locked");
  const std::array<Mesh, 1> partial = {{{.first = 0, .second = 1}}};
  ctx.Check(pugo::core::ReduceTrain(gears, inertias, partial).kind ==
                TrainClass::kDisconnected,
            "an unmeshed gear is disconnected");
}

void CamRisesDwellsAndReturns(Context& ctx) {
  const CamProfile cam{.lift = 0.01, .rise = 0.25, .dwell = 0.25, .ret = 0.25};
  ctx.Check(Near(pugo::core::FollowerDisplacement(cam, 0.0), 0.0, 1e-15),
            "starts at rest");
  ctx.Check(Near(pugo::core::FollowerDisplacement(cam, 0.125), 0.005, 1e-15),
            "cycloid midpoint is half the lift");
  ctx.Check(Near(pugo::core::FollowerDisplacement(cam, 0.4), 0.01, 1e-15),
            "dwell at lift");
  ctx.Check(Near(pugo::core::FollowerDisplacement(cam, 0.625), 0.005, 1e-15),
            "return midpoint");
  ctx.Check(pugo::core::FollowerDisplacement(cam, 0.9) == 0.0,
            "rest after return");
  ctx.Check(Near(pugo::core::FollowerDisplacement(cam, 1.4), 0.01, 1e-15),
            "phase wraps");
}

void DeterministicSine(Context& ctx) {
  for (const double angle : {0.3, 1.2, 2.5, -2.9, 7.0, -10.0}) {
    ctx.Check(Near(pugo::core::DetSin(angle), std::sin(angle), 1e-15),
              "matches sin");
  }
}

void PendulumPeriodMatchesSmallAngleLimit(Context& ctx) {
  // L = 0.25 m at 0.05 rad: period ≈ 2π√(L/g) (amplitude correction ~θ²/16).
  pugo::core::Pendulum state{.length = 0.25, .angle = 0.05, .rate = 0.0};
  const double delta = 1.0 / 240.0;
  int steps = 0;
  int crossings = 0;
  double previous = state.angle;
  while (crossings < 2) {
    state = pugo::core::StepPendulum(state, delta);
    ++steps;
    if ((previous > 0.0) != (state.angle > 0.0)) {
      ++crossings;
    }
    previous = state.angle;
  }
  const double half_period =
      2.0 * std::numbers::pi * std::sqrt(0.25 / 9.81) / 2.0;
  ctx.Check(Near(steps * delta, half_period * 1.5, 2.0 * delta),
            "two crossings at 3/4 period");
  ctx.Check(Near(pugo::core::SmallAnglePeriod(0.25), 2.0 * half_period, 1e-15),
            "2π√(L/g)");
}

void EnergyEquations(Context& ctx) {
  // 12 g over 0.3 m ≈ 35.3 mJ (PE §5.12 master boundary example).
  ctx.Check(Near(pugo::core::PotentialEnergy(0.012, 0.3), 0.035316, 1e-12),
            "m g h");
  ctx.Check(pugo::core::KineticEnergy(2.0, 3.0) == 9.0, "1/2 m v^2");
  ctx.Check(pugo::core::SpringEnergy(100.0, 0.1) == 0.5, "1/2 k x^2");
}

constexpr std::array<Case, 6> kCases = {
    {
        {.name = "spur_gear_geometry", .run = SpurGearGeometry},
        {
            .name = "gear_trains_reduce_to_one_coordinate",
            .run = GearTrainsReduceToOneCoordinate,
        },
        {.name = "cam_rises_dwells_and_returns",
         .run = CamRisesDwellsAndReturns},
        {.name = "deterministic_sine", .run = DeterministicSine},
        {
            .name = "pendulum_period_matches_small_angle_limit",
            .run = PendulumPeriodMatchesSmallAngleLimit,
        },
        {.name = "energy_equations", .run = EnergyEquations},
    },
};

}  // namespace

void pugo::tests::RunMechanics(pugo::test::Totals& totals) {
  pugo::test::RunSuite("Mechanics", kCases, totals);
}
