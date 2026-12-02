#ifndef PUGO_CORE_WORLD_HPP
#define PUGO_CORE_WORLD_HPP

// Reduced planar rigid-body world (PE §6, §5.8): one fixed-step solver for
// every payload. Semi-implicit Euler, cold-start sequential impulses with a
// fixed iteration count and order, Coulomb friction and restitution from the
// material pair table, length-bounded rolling resistance, speculative contacts
// as bounded continuous collision. The egg carries the two-rotor liquid-lag
// surrogate (shell spin + internal spin, exact analytic coupling) and the two
// fracture criteria (impact work absorbed by the shell, sustained opposed
// load). Nothing here knows about Parts or Devices: the session compiles them.
//
// See also: docs/reference/core.md (Simulation)

#include <cstddef>
#include <cstdint>
#include <vector>

#include "pugo/core/catalog.hpp"
#include "pugo/core/codec.hpp"
#include "pugo/core/collision.hpp"
#include "pugo/core/math.hpp"

namespace pugo::core {

constexpr std::int32_t kTickRate = 60;   // H (PE §6.1 first baseline)
constexpr std::int32_t kSubsteps = 4;    // S
constexpr double kGravity = 9.81;        // m/s², immutable
constexpr double kEggMass = 0.012;       // kg (PE §5.1)
constexpr double kMarbleRadius = 0.012;  // m
constexpr double kMarbleMass = 0.0180955737;
constexpr double kShellFraction =
    0.30;  // shell-effective share of locked inertia
constexpr double kLiquidRelaxation = 0.15;  // s, relative spin relaxation time
constexpr double kPadStiffness = 1000.0;  // N/m, P09 liner (PE §5.8a candidate)
constexpr double kShellStiffness =
    14000.0;  // N/m, series shell proxy (8–20 kN/m)
constexpr double kPinchSeconds = 0.020;

enum class BodyRole : std::uint8_t { kEgg, kMarble };

struct Body {
  std::uint32_t id = 0;
  BodyRole role = BodyRole::kEgg;
  Hull hull;
  Material material = Material::kShell;
  Transform pose;
  Vec2 velocity;
  double spin = 0.0;         // shell angular velocity (rad/s)
  double liquid_spin = 0.0;  // internal contents (egg only)
  double mass = 0.0;
  double shell_inertia = 0.0;
  double liquid_inertia = 0.0;
  // Fracture telemetry (egg only).
  double pinch_seconds = 0.0;
};

struct StaticShape {
  Hull hull;  // world coordinates
  Material material = Material::kStructural;
  std::uint32_t owner = 0;  // placed part id, 0 for board walls
};

enum class FractureCause : std::uint8_t { kNone, kImpact, kPinch };

// A contact episode: an egg loaded against a static (index + 1) or a body
// (id with the top bit set). A key absent last substep marks a new impact.
struct Touch {
  std::uint32_t body = 0;
  std::uint32_t other = 0;
  friend bool operator==(const Touch&, const Touch&) = default;
};

struct Fracture {
  std::uint32_t body = 0;
  FractureCause cause = FractureCause::kNone;
  Transform pose;
};

[[nodiscard]] Body MakeEggBody(std::uint32_t body_id, Vec2 position,
                               Rot rotation);
[[nodiscard]] Body MakeMarbleBody(std::uint32_t body_id, Vec2 position);

// Impact energy (J) at which the shell cracks for a contact normal at the
// given alignment with the egg's long axis: 4 mJ broadside, 3 mJ end-on.
[[nodiscard]] double ImpactThreshold(double axis_alignment) noexcept;
// Opposed load (N) that cracks the shell when sustained: 7 N broadside, 10 N
// end-on.
[[nodiscard]] double PinchThreshold(double axis_alignment) noexcept;
// Share of impact work absorbed by the shell in series with a contact surface.
[[nodiscard]] double ShellShare(Material surface) noexcept;
// Sustained-load clock: grows while the strongest opposed load meets its
// orientation threshold (load_ratio = load / pinch_threshold >= 1) and resets
// the moment it does not (no fatigue, no accumulation from safe rest).
[[nodiscard]] double NextPinchSeconds(double seconds, double load_ratio,
                                      double delta) noexcept;
// One fracture verdict per egg per substep; impact wins a tie (reported first).
[[nodiscard]] FractureCause ClassifyFracture(bool impact,
                                             double pinch_seconds) noexcept;

class World {
 public:
  void AddStatic(const StaticShape& shape);
  void AddBody(const Body& body);
  // Removes a body; returns false when absent.
  bool RemoveBody(std::uint32_t body_id);

  // Advances one tick (kSubsteps substeps). Fractured eggs are removed and
  // reported in the returned list in deterministic (id) order.
  std::vector<Fracture> Step();

  [[nodiscard]] const std::vector<Body>& Bodies() const noexcept {
    return bodies_;
  }
  [[nodiscard]] const std::vector<StaticShape>& Statics() const noexcept {
    return statics_;
  }
  [[nodiscard]] const Body* Find(std::uint32_t body_id) const noexcept;
  [[nodiscard]] std::size_t TouchingCount() const noexcept {
    return touching_.size();
  }

  void Write(ByteWriter& writer) const;
  // Restores dynamic state onto a world rebuilt from the same project.
  void Read(ByteReader& reader);

 private:
  void Substep(double delta, std::vector<Touch>& touching,
               std::vector<Fracture>& fractures);

  std::vector<StaticShape> statics_;
  std::vector<Aabb> static_bounds_;  // computed once; statics never move
  std::vector<Body> bodies_;
  std::vector<Touch> touching_;
};

}  // namespace pugo::core

#endif  // PUGO_CORE_WORLD_HPP
