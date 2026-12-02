#include "pugo/core/mechanics.hpp"

#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <vector>

namespace pugo::core {
namespace {

constexpr double kGravityAcceleration = 9.81;
// Relative tolerance for agreeing ratios around a closed loop (ratios of
// integer tooth counts, so disagreement is never a rounding artifact).
constexpr double kRatioTolerance = 1e-12;

}  // namespace

double ReferenceDiameter(const SpurGear& gear) noexcept {
  return gear.module * gear.teeth;
}

double CenterDistance(const SpurGear& driver, const SpurGear& driven) noexcept {
  return 0.5 * driver.module * (driver.teeth + driven.teeth);
}

double MeshRatio(const SpurGear& driver, const SpurGear& driven) noexcept {
  return -static_cast<double>(driver.teeth) / static_cast<double>(driven.teeth);
}

TrainReduction ReduceTrain(std::span<const SpurGear> gears,
                           std::span<const double> inertias,
                           std::span<const Mesh> meshes) {
  TrainReduction result;
  result.ratios.assign(gears.size(), 0.0);
  std::vector<bool> reached(gears.size(), false);
  result.ratios[0] = 1.0;
  reached[0] = true;
  // Propagate to a fixpoint in mesh order: deterministic and bounded by the
  // mesh count per pass.
  bool changed = true;
  while (changed) {
    changed = false;
    for (const Mesh& mesh : meshes) {
      const double forward = MeshRatio(gears[mesh.first], gears[mesh.second]);
      if (reached[mesh.first] && !reached[mesh.second]) {
        result.ratios[mesh.second] = result.ratios[mesh.first] * forward;
        reached[mesh.second] = true;
        changed = true;
      } else if (reached[mesh.second] && !reached[mesh.first]) {
        result.ratios[mesh.first] = result.ratios[mesh.second] / forward;
        reached[mesh.first] = true;
        changed = true;
      }
    }
  }
  for (const Mesh& mesh : meshes) {
    const double expected = result.ratios[mesh.first] *
                            MeshRatio(gears[mesh.first], gears[mesh.second]);
    const double actual = result.ratios[mesh.second];
    if (std::abs(actual - expected) > kRatioTolerance * std::abs(expected)) {
      result.kind = TrainClass::kLocked;
    }
  }
  for (std::size_t index = 0; index < gears.size(); ++index) {
    if (!reached[index]) {
      result.kind = TrainClass::kDisconnected;
    }
    result.equivalent_inertia +=
        inertias[index] * result.ratios[index] * result.ratios[index];
  }
  return result;
}

double DetSin(double angle) noexcept {
  constexpr double kPi = std::numbers::pi;
  // Reduce to [-pi, pi], then to [-pi/2, pi/2] by sin(pi - x) = sin(x).
  double reduced =
      angle - ((2.0 * kPi) * std::floor((angle + kPi) / (2.0 * kPi)));
  if (reduced > 0.5 * kPi) {
    reduced = kPi - reduced;
  } else if (reduced < -0.5 * kPi) {
    reduced = -kPi - reduced;
  }
  // Odd Taylor terms through x^21: error below 3e-16 on the reduced range.
  const double square = reduced * reduced;
  double term = reduced;
  double sum = reduced;
  for (int order = 3; order <= 21; order += 2) {
    term = -term * square / static_cast<double>((order - 1) * order);
    sum += term;
  }
  return sum;
}

double FollowerDisplacement(const CamProfile& profile, double phase) noexcept {
  const double cycle = phase - std::floor(phase);
  const auto cycloid = [](double fraction) {
    return fraction - (DetSin(2.0 * std::numbers::pi * fraction) /
                       (2.0 * std::numbers::pi));
  };
  if (cycle < profile.rise) {
    return profile.lift * cycloid(cycle / profile.rise);
  }
  if (cycle < profile.rise + profile.dwell) {
    return profile.lift;
  }
  const double returning = cycle - profile.rise - profile.dwell;
  if (returning < profile.ret) {
    return profile.lift * (1.0 - cycloid(returning / profile.ret));
  }
  return 0.0;
}

Pendulum StepPendulum(const Pendulum& state, double delta) noexcept {
  const double rate =
      state.rate -
      (delta * (kGravityAcceleration / state.length) * DetSin(state.angle));
  return Pendulum{.length = state.length,
                  .angle = state.angle + (delta * rate),
                  .rate = rate};
}

double SmallAnglePeriod(double length) noexcept {
  return 2.0 * std::numbers::pi * std::sqrt(length / kGravityAcceleration);
}

double PotentialEnergy(double mass, double height) noexcept {
  return mass * kGravityAcceleration * height;
}

double KineticEnergy(double mass, double speed) noexcept {
  return 0.5 * mass * speed * speed;
}

double SpringEnergy(double stiffness, double extension) noexcept {
  return 0.5 * stiffness * extension * extension;
}

}  // namespace pugo::core
