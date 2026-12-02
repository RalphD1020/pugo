#ifndef PUGO_CORE_MECHANICS_HPP
#define PUGO_CORE_MECHANICS_HPP

// Established ideal mechanical models (spec MODEL-001): standard formulas
// with Modelica, CMU-mechanisms and Modern Robotics precedents, implemented
// once per family and composed by configuration. Gears are algebraic
// constraints, never simulated tooth contact; a fixed-axis train reduces to
// one generalized coordinate.
//
// See also: docs/reference/core.md (Mechanics), core/tests/test_mechanics.cpp

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace pugo::core {

// Standard unshifted external involute spur gear (module m, z teeth, pressure
// angle alpha): d = m z, base d cos(alpha).
struct SpurGear {
  double module = 0.0;  // meters
  std::int32_t teeth = 0;
};

[[nodiscard]] double ReferenceDiameter(const SpurGear& gear) noexcept;
// a = m (z1 + z2) / 2; meshing requires equal modules.
[[nodiscard]] double CenterDistance(const SpurGear& driver,
                                    const SpurGear& driven) noexcept;
// Ideal mesh ratio omega_driven / omega_driver = -z_driver / z_driven.
[[nodiscard]] double MeshRatio(const SpurGear& driver,
                               const SpurGear& driven) noexcept;

struct Mesh {
  std::size_t first = 0;  // gear indices
  std::size_t second = 0;
};

enum class TrainClass : std::uint8_t { kMobile, kLocked, kDisconnected };

struct TrainReduction {
  TrainClass kind = TrainClass::kMobile;
  std::vector<double>
      ratios;  // r_i: theta_i = r_i q (gear 0 is the generalized coordinate)
  double equivalent_inertia = 0.0;  // J_eq = sum J_i r_i^2
};

// Reduces a fixed-axis external spur train to one coordinate by propagating
// ratios along meshes; a closed loop whose propagated ratio disagrees (e.g.
// an odd loop of external gears) is Locked; unreachable gears Disconnect.
[[nodiscard]] TrainReduction ReduceTrain(std::span<const SpurGear> gears,
                                         std::span<const double> inertias,
                                         std::span<const Mesh> meshes);

// Cam: rise over [0, rise), dwell, return over the last `ret` of a cycle
// (cycloidal profile: zero velocity and acceleration at the ends).
struct CamProfile {
  double lift = 0.0;   // meters
  double rise = 0.0;   // fraction of a cycle
  double dwell = 0.0;  // fraction of a cycle
  double ret = 0.0;    // fraction of a cycle
};

[[nodiscard]] double FollowerDisplacement(const CamProfile& profile,
                                          double phase) noexcept;

// Nonlinear pendulum theta'' = -(g / L) sin(theta), semi-implicit Euler with
// a deterministic sine (fixed Taylor series on a reduced argument).
struct Pendulum {
  double length = 0.0;  // meters
  double angle = 0.0;   // radians
  double rate = 0.0;    // rad/s
};

[[nodiscard]] double DetSin(double angle) noexcept;
[[nodiscard]] Pendulum StepPendulum(const Pendulum& state,
                                    double delta) noexcept;
// Small-angle period 2 pi sqrt(L / g) (an approximation, valid for small
// amplitude).
[[nodiscard]] double SmallAnglePeriod(double length) noexcept;

// Energy helpers (J): m g h, 1/2 m v^2, 1/2 k x^2.
[[nodiscard]] double PotentialEnergy(double mass, double height) noexcept;
[[nodiscard]] double KineticEnergy(double mass, double speed) noexcept;
[[nodiscard]] double SpringEnergy(double stiffness, double extension) noexcept;

}  // namespace pugo::core

#endif  // PUGO_CORE_MECHANICS_HPP
