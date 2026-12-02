#include "pugo/core/world.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

#include "pugo/core/catalog.hpp"
#include "pugo/core/codec.hpp"
#include "pugo/core/collision.hpp"
#include "pugo/core/math.hpp"

namespace pugo::core {
namespace {

constexpr double kDelta = 1.0 / (static_cast<double>(kTickRate) * kSubsteps);
constexpr double kMargin = 0.002;       // speculative contact distance (m)
constexpr double kLinearSlop = 0.0005;  // allowed resting penetration (m)
constexpr double kBaumgarte = 0.2;
constexpr double kRestitutionSpeed = 0.05;  // m/s (PE §5.8)
constexpr double kStaticSpeed =
    0.01;  // m/s: below this, static friction applies
constexpr int kIterations = 8;
constexpr std::uint32_t kBodyFlag = 0x80000000U;
constexpr std::size_t kMaxBodies = 64;
// Liquid-lag decay over half a substep: exp(-(h/2)/tau), compiled once.
constexpr double kHalfDecay = DetExp(-(0.5 * kDelta) / kLiquidRelaxation);
constexpr std::size_t kNoBody = std::numeric_limits<std::size_t>::max();

struct SolverPoint {
  Vec2 r_first;
  Vec2 r_second;
  double normal_mass = 0.0;
  double tangent_mass = 0.0;
  double target = 0.0;    // minimum normal velocity after the solve
  double approach = 0.0;  // pre-solve normal velocity (negative = closing)
  double normal_impulse = 0.0;
  double tangent_impulse = 0.0;
};

struct SolverContact {
  std::size_t first = 0;
  std::size_t second = kNoBody;
  std::uint32_t key = 0;
  Material other_material = Material::kStructural;
  Vec2 normal;
  std::array<SolverPoint, 2> points{};
  std::uint8_t count = 0;
  PairCoefficients pair;
  double friction = 0.0;
  double rolling_impulse = 0.0;
};

struct Load {
  Vec2 normal;
  double impulse = 0.0;
};

double Inverse(double value) noexcept {
  return value > 0.0 ? 1.0 / value : 0.0;
}

Vec2 VelocityAt(const Body& body, Vec2 offset) noexcept {
  return body.velocity + Cross(body.spin, offset);
}

void ApplyImpulse(Body& body, Vec2 impulse, Vec2 offset) noexcept {
  body.velocity = body.velocity + (Inverse(body.mass) * impulse);
  body.spin += Inverse(body.shell_inertia) * Cross(offset, impulse);
}

// Exact two-rotor exchange (PE §5.8) over half a substep.
void CoupleLiquid(Body& body) noexcept {
  const double shell = body.shell_inertia;
  const double liquid = body.liquid_inertia;
  const double total = shell + liquid;
  const double mean =
      ((shell * body.spin) + (liquid * body.liquid_spin)) / total;
  const double difference = (body.spin - body.liquid_spin) * kHalfDecay;
  body.spin = mean + ((liquid / total) * difference);
  body.liquid_spin = mean - ((shell / total) * difference);
}

Aabb SweptBounds(const Body& body, double delta) noexcept {
  const Aabb box = WorldBounds(body.hull, body.pose);
  const double reach = (Length(body.velocity) * delta) + kMargin;
  const Vec2 grow{.x = reach, .y = reach};
  return Aabb{.lower = box.lower - grow, .upper = box.upper + grow};
}

SolverContact MakeContact(const Manifold& manifold, const Body& body,
                          const Body* other, Material other_material,
                          std::uint32_t key) {
  SolverContact contact;
  contact.key = key;
  contact.other_material = other_material;
  contact.normal = manifold.normal;
  contact.count = manifold.count;
  for (std::size_t point = 0; point < manifold.count; ++point) {
    contact.points[point].r_first = manifold.points[point].point - body.pose.p;
    contact.points[point].r_second =
        manifold.points[point].point -
        (other == nullptr ? Vec2{} : other->pose.p);
    contact.points[point].target = manifold.points[point].separation;
  }
  contact.pair = GetPairCoefficients(body.material, other_material);
  return contact;
}

// Bodies by index, statics by index, then body pairs (i < j): a stable order
// independent of memory layout.
std::vector<SolverContact> CollectContacts(
    const std::vector<Body>& bodies, const std::vector<StaticShape>& statics,
    const std::vector<Aabb>& static_bounds, double delta) {
  std::vector<SolverContact> contacts;
  for (std::size_t first = 0; first < bodies.size(); ++first) {
    const Body& body = bodies[first];
    const Aabb reach = SweptBounds(body, delta);
    for (std::size_t index = 0; index < statics.size(); ++index) {
      const Manifold manifold =
          core::Overlaps(reach, static_bounds[index])
              ? Collide(body.hull, body.pose, statics[index].hull, Transform{},
                        kMargin)
              : Manifold{};
      if (manifold.count > 0) {
        contacts.push_back(MakeContact(manifold, body, nullptr,
                                       statics[index].material,
                                       static_cast<std::uint32_t>(index + 1)));
        contacts.back().first = first;
      }
    }
    for (std::size_t second = first + 1; second < bodies.size(); ++second) {
      const Body& other = bodies[second];
      const Manifold manifold =
          core::Overlaps(reach, SweptBounds(other, delta))
              ? Collide(body.hull, body.pose, other.hull, other.pose, kMargin)
              : Manifold{};
      if (manifold.count > 0) {
        contacts.push_back(MakeContact(manifold, body, &other, other.material,
                                       kBodyFlag | other.id));
        contacts.back().first = first;
        contacts.back().second = second;
      }
    }
  }
  return contacts;
}

double InverseInertia(const Body* body) noexcept {
  return body == nullptr ? 0.0 : Inverse(body->shell_inertia);
}

// Effective masses, velocity targets and pre-solve approach speeds.
void Prepare(SolverContact& contact, const std::vector<Body>& bodies,
             double delta) {
  const Body& first = bodies[contact.first];
  const Body* const second =
      contact.second == kNoBody ? nullptr : &bodies[contact.second];
  const Vec2 normal = contact.normal;
  const Vec2 tangent{.x = normal.y, .y = -normal.x};
  const double inverse_masses =
      Inverse(first.mass) + (second == nullptr ? 0.0 : Inverse(second->mass));
  double tangent_speed = 0.0;
  for (std::size_t index = 0; index < contact.count; ++index) {
    SolverPoint& point = contact.points[index];
    const double separation = point.target;
    const auto effective = [&](Vec2 axis) {
      const double arm_first = Cross(point.r_first, axis);
      const double arm_second = Cross(point.r_second, axis);
      return 1.0 / (inverse_masses +
                    (Inverse(first.shell_inertia) * arm_first * arm_first) +
                    (InverseInertia(second) * arm_second * arm_second));
    };
    point.normal_mass = effective(normal);
    point.tangent_mass = effective(tangent);
    const Vec2 second_velocity =
        second == nullptr ? Vec2{} : VelocityAt(*second, point.r_second);
    const Vec2 relative = second_velocity - VelocityAt(first, point.r_first);
    point.approach = Dot(relative, normal);
    tangent_speed = std::max(tangent_speed, std::abs(Dot(relative, tangent)));
    // Speculative points may close their gap this substep; penetrating points
    // are pushed apart by a bounded Baumgarte bias.
    point.target =
        separation > 0.0
            ? -separation / delta
            : kBaumgarte * std::max(0.0, -separation - kLinearSlop) / delta;
  }
  contact.friction = tangent_speed < kStaticSpeed ? contact.pair.mu_static
                                                  : contact.pair.mu_kinetic;
}

Vec2 RelativeVelocity(const Body& first, const Body& second,
                      const SolverPoint& point) noexcept {
  return VelocityAt(second, point.r_second) - VelocityAt(first, point.r_first);
}

void Exchange(Body& first, Body& second, const SolverPoint& point,
              Vec2 impulse) noexcept {
  ApplyImpulse(first, -impulse, point.r_first);
  ApplyImpulse(second, impulse, point.r_second);
}

// One sequential-impulse pass over a contact: friction, normal, rolling.
void Solve(SolverContact& contact, std::vector<Body>& bodies) {
  Body& first = bodies[contact.first];
  Body ground;  // static partner: zero mass, never moves
  Body& second = contact.second == kNoBody ? ground : bodies[contact.second];
  const Vec2 normal = contact.normal;
  const Vec2 tangent{.x = normal.y, .y = -normal.x};
  double total_normal = 0.0;
  for (std::size_t index = 0; index < contact.count; ++index) {
    SolverPoint& point = contact.points[index];
    const double limit = contact.friction * point.normal_impulse;
    const double tangent_total =
        std::clamp(point.tangent_impulse -
                       (point.tangent_mass *
                        Dot(RelativeVelocity(first, second, point), tangent)),
                   -limit, limit);
    Exchange(first, second, point,
             (tangent_total - point.tangent_impulse) * tangent);
    point.tangent_impulse = tangent_total;
    const double normal_total = std::max(
        0.0, point.normal_impulse -
                 (point.normal_mass *
                  (Dot(RelativeVelocity(first, second, point), normal) -
                   point.target)));
    Exchange(first, second, point,
             (normal_total - point.normal_impulse) * normal);
    point.normal_impulse = normal_total;
    total_normal += normal_total;
  }
  // Rolling resistance: a dissipative couple bounded by b × normal impulse.
  const double bound = contact.pair.rolling_resistance * total_normal;
  const double rolling_mass =
      1.0 / (Inverse(first.shell_inertia) + Inverse(second.shell_inertia));
  const double rolling_total = std::clamp(
      contact.rolling_impulse - (rolling_mass * (first.spin - second.spin)),
      -bound, bound);
  const double rolling_delta = rolling_total - contact.rolling_impulse;
  contact.rolling_impulse = rolling_total;
  first.spin += Inverse(first.shell_inertia) * rolling_delta;
  second.spin -= Inverse(second.shell_inertia) * rolling_delta;
}

// Restitution once, only for real impacts above the threshold speed.
void Restitute(SolverContact& contact, std::vector<Body>& bodies) {
  Body& first = bodies[contact.first];
  Body ground;
  Body& second = contact.second == kNoBody ? ground : bodies[contact.second];
  for (std::size_t index = 0; index < contact.count; ++index) {
    SolverPoint& point = contact.points[index];
    if (point.approach > -kRestitutionSpeed || point.normal_impulse == 0.0) {
      continue;
    }
    const double wanted = -contact.pair.restitution * point.approach;
    const double total = std::max(
        0.0, point.normal_impulse -
                 (point.normal_mass *
                  (Dot(RelativeVelocity(first, second, point), contact.normal) -
                   wanted)));
    Exchange(first, second, point,
             (total - point.normal_impulse) * contact.normal);
    point.normal_impulse = total;
  }
}

double ContactImpulse(const SolverContact& contact) noexcept {
  double impulse = 0.0;
  for (std::size_t point = 0; point < contact.count; ++point) {
    impulse += contact.points[point].normal_impulse;
  }
  return impulse;
}

struct EggLoads {
  bool cracked = false;
  double pinch_ratio =
      0.0;  // strongest opposed load / its orientation threshold
};

// Impact work for new contact episodes and opposed loads for one egg; records
// the egg's loaded contacts in `now` for the next substep's episode test.
EggLoads ComputeEggLoads(const std::vector<SolverContact>& contacts,
                         const std::vector<Body>& bodies, std::size_t index,
                         const std::vector<Touch>& touching,
                         std::vector<Touch>& now, double delta) {
  const Body& egg = bodies[index];
  const Vec2 axis = Rotate(egg.pose.q, Vec2{.x = 1.0, .y = 0.0});
  EggLoads loads;
  std::vector<Load> loaded;
  for (const SolverContact& contact : contacts) {
    const bool as_first = contact.first == index;
    const double impulse = ContactImpulse(contact);
    if ((!as_first && contact.second != index) || impulse == 0.0) {
      continue;
    }
    const Touch key{
        .body = egg.id,
        .other = as_first ? contact.key : kBodyFlag | bodies[contact.first].id,
    };
    now.push_back(key);
    const double alignment = std::abs(Dot(contact.normal, axis));
    if (std::ranges::find(touching, key) == touching.end()) {
      const SolverPoint& lead = contact.points[0];
      const double restitution = contact.pair.restitution;
      const Material surface =
          as_first ? contact.other_material : bodies[contact.first].material;
      const double work = 0.5 * lead.normal_mass * lead.approach *
                          lead.approach * (1.0 - (restitution * restitution)) *
                          ShellShare(surface);
      if (work >= ImpactThreshold(alignment)) {
        loads.cracked = true;
      }
    }
    for (const Load& previous : loaded) {
      // Opposed normals (> 120° apart) squeeze; the smaller side bounds the
      // load.
      const double squeeze = Dot(previous.normal, contact.normal) < -0.5
                                 ? std::min(previous.impulse, impulse) / delta
                                 : 0.0;
      loads.pinch_ratio =
          std::max(loads.pinch_ratio, squeeze / PinchThreshold(alignment));
    }
    loaded.push_back(Load{.normal = contact.normal, .impulse = impulse});
  }
  return loads;
}

}  // namespace

double ImpactThreshold(double axis_alignment) noexcept {
  return 0.004 - (0.001 * axis_alignment * axis_alignment);
}

double PinchThreshold(double axis_alignment) noexcept {
  return 7.0 + (3.0 * axis_alignment * axis_alignment);
}

double ShellShare(Material surface) noexcept {
  // Series springs carry the same force, so energy splits inversely to
  // stiffness: a compliant liner takes most of the work.
  return surface == Material::kLiner
             ? kPadStiffness / (kPadStiffness + kShellStiffness)
             : 1.0;
}

double NextPinchSeconds(double seconds, double load_ratio,
                        double delta) noexcept {
  return load_ratio >= 1.0 ? seconds + delta : 0.0;
}

FractureCause ClassifyFracture(bool impact, double pinch_seconds) noexcept {
  if (impact) {
    return FractureCause::kImpact;
  }
  return pinch_seconds >= kPinchSeconds ? FractureCause::kPinch
                                        : FractureCause::kNone;
}

Body MakeEggBody(std::uint32_t body_id, Vec2 position, Rot rotation) {
  const Hull outline = MakeEgg();
  const MassProperties properties = PolygonProperties(outline);
  const double locked = kEggMass * properties.polar_moment / properties.area;
  Body body;
  body.id = body_id;
  body.role = BodyRole::kEgg;
  body.hull = Shifted(outline, properties.centroid);
  body.material = Material::kShell;
  body.pose = Transform{.p = position, .q = rotation};
  body.mass = kEggMass;
  body.shell_inertia = kShellFraction * locked;
  body.liquid_inertia = (1.0 - kShellFraction) * locked;
  return body;
}

Body MakeMarbleBody(std::uint32_t body_id, Vec2 position) {
  Body body;
  body.id = body_id;
  body.role = BodyRole::kMarble;
  body.hull = MakeCircle(kMarbleRadius);
  body.material = Material::kGlass;
  body.pose = Transform{.p = position, .q = Rot{}};
  body.mass = kMarbleMass;
  // Ideal homogeneous solid sphere: I = 2/5 m r².
  body.shell_inertia = 0.4 * kMarbleMass * kMarbleRadius * kMarbleRadius;
  return body;
}

void World::AddStatic(const StaticShape& shape) {
  statics_.push_back(shape);
  static_bounds_.push_back(WorldBounds(shape.hull, Transform{}));
}

void World::AddBody(const Body& body) { bodies_.push_back(body); }

bool World::RemoveBody(std::uint32_t body_id) {
  return std::erase_if(bodies_, [body_id](const Body& body) {
           return body.id == body_id;
         }) > 0;
}

const Body* World::Find(std::uint32_t body_id) const noexcept {
  const auto found = std::ranges::find(bodies_, body_id, &Body::id);
  return found == bodies_.end() ? nullptr : &*found;
}

std::vector<Fracture> World::Step() {
  std::vector<Fracture> fractures;
  for (int index = 0; index < kSubsteps; ++index) {
    Substep(kDelta, touching_, fractures);
  }
  return fractures;
}

// PE §6.1 substep order: external forces → contacts → prepare → fixed-count
// velocity solve → restitution → integrate → fracture telemetry.
void World::Substep(double delta, std::vector<Touch>& touching,
                    std::vector<Fracture>& fractures) {
  for (Body& body : bodies_) {
    if (body.role == BodyRole::kEgg) {
      CoupleLiquid(body);
    }
    body.velocity.y -= kGravity * delta;
  }
  std::vector<SolverContact> contacts =
      CollectContacts(bodies_, statics_, static_bounds_, delta);
  for (SolverContact& contact : contacts) {
    Prepare(contact, bodies_, delta);
  }
  for (int iteration = 0; iteration < kIterations; ++iteration) {
    for (SolverContact& contact : contacts) {
      Solve(contact, bodies_);
    }
  }
  for (SolverContact& contact : contacts) {
    Restitute(contact, bodies_);
  }
  for (Body& body : bodies_) {
    body.pose.p = body.pose.p + (delta * body.velocity);
    body.pose.q = Integrate(body.pose.q, body.spin * delta);
    if (body.role == BodyRole::kEgg) {
      CoupleLiquid(body);
    }
  }
  // Fracture telemetry and contact episodes for the next substep.
  std::vector<Touch> now;
  for (std::size_t index = 0; index < bodies_.size(); ++index) {
    Body& egg = bodies_[index];
    if (egg.role != BodyRole::kEgg) {
      continue;
    }
    const EggLoads loads =
        ComputeEggLoads(contacts, bodies_, index, touching, now, delta);
    egg.pinch_seconds =
        NextPinchSeconds(egg.pinch_seconds, loads.pinch_ratio, delta);
    const FractureCause cause =
        ClassifyFracture(loads.cracked, egg.pinch_seconds);
    if (cause != FractureCause::kNone) {
      fractures.push_back(
          Fracture{.body = egg.id, .cause = cause, .pose = egg.pose});
    }
  }
  for (const Fracture& fracture : fractures) {
    RemoveBody(fracture.body);
    std::erase_if(
        now, [&](const Touch& touch) { return touch.body == fracture.body; });
  }
  touching = std::move(now);
}

void World::Write(ByteWriter& writer) const {
  writer.U32(static_cast<std::uint32_t>(bodies_.size()));
  for (const Body& body : bodies_) {
    writer.U32(body.id);
    writer.U8(static_cast<std::uint8_t>(body.role));
    writer.F64(body.pose.p.x);
    writer.F64(body.pose.p.y);
    writer.F64(body.pose.q.c);
    writer.F64(body.pose.q.s);
    writer.F64(body.velocity.x);
    writer.F64(body.velocity.y);
    writer.F64(body.spin);
    writer.F64(body.liquid_spin);
    writer.F64(body.pinch_seconds);
  }
  writer.U32(static_cast<std::uint32_t>(touching_.size()));
  for (const Touch& touch : touching_) {
    writer.U32(touch.body);
    writer.U32(touch.other);
  }
}

void World::Read(ByteReader& reader) {
  bodies_.clear();
  touching_.clear();
  const std::size_t count = reader.Count(kMaxBodies);
  for (std::size_t index = 0; index < count; ++index) {
    const std::uint32_t body_id = reader.U32();
    const std::uint8_t role = reader.U8();
    const Vec2 position{.x = reader.F64(), .y = reader.F64()};
    const Rot rotation{.c = reader.F64(), .s = reader.F64()};
    Body body = role == static_cast<std::uint8_t>(BodyRole::kMarble)
                    ? MakeMarbleBody(body_id, position)
                    : MakeEggBody(body_id, position, rotation);
    if (role > static_cast<std::uint8_t>(BodyRole::kMarble)) {
      reader.Fail();
    }
    body.pose.q = rotation;
    body.velocity = Vec2{.x = reader.F64(), .y = reader.F64()};
    body.spin = reader.F64();
    body.liquid_spin = reader.F64();
    body.pinch_seconds = reader.F64();
    bodies_.push_back(body);
  }
  const std::size_t touches = reader.Count(kMaxBodies * kMaxBodies);
  for (std::size_t index = 0; index < touches; ++index) {
    const std::uint32_t body = reader.U32();
    touching_.push_back(Touch{.body = body, .other = reader.U32()});
  }
}

}  // namespace pugo::core
