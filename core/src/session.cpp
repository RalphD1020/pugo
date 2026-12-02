#include "pugo/core/session.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "pugo/core/catalog.hpp"
#include "pugo/core/codec.hpp"
#include "pugo/core/collision.hpp"
#include "pugo/core/math.hpp"
#include "pugo/core/project.hpp"
#include "pugo/core/sha256.hpp"
#include "pugo/core/world.hpp"

namespace pugo::core {
namespace {

constexpr std::uint32_t kCheckpointMagic = 0x4B434750U;  // "PGCK"
constexpr std::uint16_t kCheckpointVersion = 6;
constexpr double kCell = kFineCellMeters;
constexpr double kHalfCell = 0.5 * kFineCellMeters;
constexpr double kRestSpeed = 0.05;  // m/s: catcher acceptance requires rest
constexpr double kRestSpin = 1.0;    // rad/s
constexpr std::uint64_t kWorkingTicks = 30;
// Decoder bounds for untrusted checkpoints (signals per tick are bounded by
// commands × links by construction).
constexpr std::size_t kMaxSignals = kCommandsPerTick * kMaxLinks;
constexpr std::size_t kMaxSpills = 64;

bool AtRest(const Body& body) noexcept {
  return Length(body.velocity) < kRestSpeed && std::abs(body.spin) < kRestSpin;
}

Vec2 CellPosition(double column, double row) noexcept {
  return Vec2{.x = column * kCell, .y = row * kCell};
}

Material Surface(const PlacedPart& part) noexcept {
  return part.params.padded ? Material::kLiner : Material::kStructural;
}

void AddSegment(World& world, Vec2 first, Vec2 last, Material material,
                EntityId owner) {
  world.AddStatic(StaticShape{
      .hull = MakeSegment(first, last, kHalfCell),
      .material = material,
      .owner = owner,
  });
}

// The ramp's top surface is the thickness band's upper edge (PE §4: ramps
// render and collide with the same compiled surface).
void CompileRamp(World& world, const PlacedPart& part) {
  const double run = part.params.length_macros * kFinePerMacro;
  const double rise = part.params.length_macros * part.params.drop;
  const double high = part.y + rise + 0.5;
  const double low = part.y + 0.5;
  const double start = part.params.mirrored ? low : high;
  const double end = part.params.mirrored ? high : low;
  AddSegment(world, CellPosition(part.x, start),
             CellPosition(part.x + run, end), Surface(part), part.id);
}

// An open-topped cup: base and two walls, all eligible catch faces.
void CompileCatcher(World& world, const PlacedPart& part) {
  const double left = part.x + 0.5;
  const double right = part.x + (2.0 * kFinePerMacro) - 0.5;
  const double base = part.y + 0.5;
  const double top = part.y + kFinePerMacro;
  const Material material = Surface(part);
  AddSegment(world, CellPosition(left, base), CellPosition(right, base),
             material, part.id);
  AddSegment(world, CellPosition(left, base), CellPosition(left, top), material,
             part.id);
  AddSegment(world, CellPosition(right, base), CellPosition(right, top),
             material, part.id);
}

// A housed Component's fixed physical enclosure: one solid, indestructible box
// compiled once per Component, with ordinary (optionally padded) contact. The
// organizational housing drawn around it adds no geometry (HOUSING-001).
void CompilePanel(World& world, const PlacedPart& part) {
  const Rect box = Bounds(part.kind, part.params);
  const Vec2 lower = CellPosition(part.x, part.y);
  const Vec2 upper = CellPosition(part.x + box.w, part.y + box.h);
  const std::array<Vec2, 4> corners = {
      {
          {.x = lower.x, .y = lower.y},
          {.x = upper.x, .y = lower.y},
          {.x = upper.x, .y = upper.y},
          {.x = lower.x, .y = upper.y},
      },
  };
  world.AddStatic(StaticShape{
      .hull = MakePolygon(corners, 0.0),
      .material = Surface(part),
      .owner = part.id,
  });
}

void CompilePart(World& world, const PlacedPart& part) {
  switch (part.kind) {
    case PartKind::kRamp:
      CompileRamp(world, part);
      break;
    case PartKind::kCatcher:
      CompileCatcher(world, part);
      break;
    case PartKind::kDropper:
      break;  // the mouth is open space; Pugo sits above the ledge
    default:
      CompilePanel(world, part);
      break;
  }
}

void CompileBoard(World& world, const ProjectDocument& document) {
  const double width = document.board_width * kFinePerMacro;
  const double floor = FloorLine(document);
  const double ledge = LedgeLine(document);
  AddSegment(world, CellPosition(0.0, floor - 0.5),
             CellPosition(width, floor - 0.5), Material::kStructural, 0);
  AddSegment(world, CellPosition(-0.5, floor), CellPosition(-0.5, ledge),
             Material::kStructural, 0);
  AddSegment(world, CellPosition(width + 0.5, floor),
             CellPosition(width + 0.5, ledge), Material::kStructural, 0);
}

void WriteTransform(ByteWriter& writer, const Transform& pose) {
  writer.F64(pose.p.x);
  writer.F64(pose.p.y);
  writer.F64(pose.q.c);
  writer.F64(pose.q.s);
}

Transform ReadTransform(ByteReader& reader) {
  const Vec2 position{.x = reader.F64(), .y = reader.F64()};
  const Rot rotation{.c = reader.F64(), .s = reader.F64()};
  return Transform{.p = position, .q = rotation};
}

}  // namespace

// Canonical simulation order comes from the construction's geometry, never
// from the order Parts and Links were added: parts by anchor (row, column,
// kind, then id as the final tie-breaker), links by their source
// then target part in that order. Contact resolution, part updates and
// simultaneous signal delivery all follow it (SIM-001).
Session::Session(ProjectDocument document)
    : document_(std::move(document)), links_(document_.links) {
  project_digest_ = Digest(document_);
  for (const Device& device : document_.devices) {
    device_stats_.push_back(DeviceStats{.device = device.id});
  }
  std::vector<const PlacedPart*> placed;
  placed.reserve(document_.parts.size());
  parts_.reserve(document_.parts.size());
  for (const PlacedPart& part : document_.parts) {
    placed.push_back(&part);
  }
  // The id is only the last tie-breaker of a total order (overlap rules keep
  // anchors unique today); it never decides a physical or allocation outcome.
  const auto anchor = [](const PlacedPart* part) {
    return std::tuple(part->y, part->x, static_cast<std::uint8_t>(part->kind),
                      part->id);
  };
  std::ranges::sort(placed, {}, anchor);
  CompileBoard(world_, document_);
  for (const PlacedPart* const part : placed) {
    CompilePart(world_, *part);
    Runtime runtime;
    runtime.id = part->id;
    runtime.kind = part->kind;
    parts_.push_back(std::move(runtime));
  }
  const auto rank = [&](EntityId part) {
    return std::ranges::find(parts_, part, &Runtime::id) - parts_.begin();
  };
  std::ranges::sort(links_, {}, [&](const Link& link) {
    return std::tuple(
        rank(link.from.part), static_cast<std::uint8_t>(link.from.port),
        rank(link.to.part), static_cast<std::uint8_t>(link.to.port));
  });
}

std::optional<Session> Session::Create(const ProjectDocument& document) {
  if (Validate(document) != Reason::kOk) {
    return std::nullopt;
  }
  return Session(document);
}

// Session parts mirror the validated document one to one, so a lookup by a
// document id always succeeds.
Session::Runtime* Session::FindRuntime(EntityId part_id) noexcept {
  return &*std::ranges::find(parts_, part_id, &Runtime::id);
}

const Session::Runtime* Session::FindRuntime(EntityId part_id) const noexcept {
  return &*std::ranges::find(parts_, part_id, &Runtime::id);
}

Admission Session::Submit(const Command& command) {
  const PlacedPart* const part = FindPart(document_, command.part);
  if (part == nullptr) {
    return Admission::kUnknownPart;
  }
  // A port the kind lacks reports a default, non-manual spec.
  if (!GetPortSpec(part->kind, command.port).manual) {
    return Admission::kNotManual;
  }
  if (commands_.size() >= kCommandsPerTick) {
    return Admission::kInputLimit;
  }
  commands_.push_back(command);
  return Admission::kAccepted;
}

void Session::Emit(EventKind kind, EntityId part, std::uint64_t value,
                   Origin origin) {
  if (events_.size() == kEventCapacity) {
    events_.erase(events_.begin());
    ++dropped_events_;
  }
  events_.push_back(Event{.tick = tick_,
                          .kind = kind,
                          .part = part,
                          .value = value,
                          .origin = origin});
}

void Session::Send(EntityId source, Port port, Origin origin) {
  for (const Link& link : links_) {
    if (link.from == PortRef{.part = source, .port = port}) {
      signals_.push_back(
          Signal{.part = link.to.part, .port = link.to.port, .origin = origin});
    }
  }
}

Aabb Session::Mouth(const Runtime& dropper) const noexcept {
  const PlacedPart& part = *FindPart(document_, dropper.id);
  return Aabb{
      .lower = CellPosition(part.x, part.y),
      .upper = CellPosition(part.x + kFinePerMacro, part.y + kFinePerMacro),
  };
}

void Session::Release(Runtime& dropper, Origin origin, EventKind kind) {
  const Aabb box = Mouth(dropper);
  const std::uint32_t egg = next_body_++;
  // Long axis vertical, blunt end up, centered in the mouth.
  world_.AddBody(
      MakeEggBody(egg, 0.5 * (box.lower + box.upper), Rot{.c = 0.0, .s = 1.0}));
  dropper.source = SourceState::kInFlight;
  dropper.payload = egg;
  dropper.release_origin = origin;
  ++dropper.value;
  ++stats_.releases;
  dropper.last_active = tick_;
  dropper.active = true;
  Emit(kind, dropper.id, egg, origin);
  Send(dropper.id, Port::kReleased, origin);
}

void Session::Receive(Runtime& part, Port port, Origin origin) {
  part.last_active = tick_;
  part.active = true;
  switch (port) {
    case Port::kPressed:
      ++part.value;
      Emit(EventKind::kPressed, part.id, part.value, origin);
      Send(part.id, Port::kPressed, origin);
      return;
    case Port::kIncrement:
      if (origin == Origin::kMachine && PowerSource(part.id) == nullptr) {
        Emit(EventKind::kUnpowered, part.id, 0, origin);
        return;
      }
      if (part.pending.size() == kCounterBuffer) {
        Emit(EventKind::kCounterBusy, part.id, part.pending.size(), origin);
        return;
      }
      part.pending.push_back(origin);
      Emit(EventKind::kCountAdmitted, part.id, part.pending.size(), origin);
      return;
    case Port::kReset:
      // A rotary reset turn: merged into any requested or running stroke, so a
      // second turn never queues a second zeroing.
      part.zero_requested = part.zero_until == 0;
      Emit(EventKind::kResetAdmitted, part.id, part.pending.size(), origin);
      return;
    default:  // Port::kRelease: only a holding dropper can let go (no queued
              // releases).
      if (part.source != SourceState::kHolding) {
        Emit(EventKind::kReleaseRefused, part.id, 0, origin);
        return;
      }
      Release(part, origin, EventKind::kReleased);
      return;
  }
}

void Session::RunDropper(Runtime& dropper) {
  const PlacedPart& part = *FindPart(document_, dropper.id);
  // With one master payload the mouth is always clear while Pugo holds.
  if (dropper.source == SourceState::kHolding && part.params.auto_release) {
    Release(dropper, Origin::kMachine, EventKind::kReleased);
    return;
  }
  const bool waiting = dropper.source == SourceState::kReturning ||
                       dropper.source == SourceState::kRecovering;
  if (!waiting || tick_ < dropper.timer) {
    return;
  }
  // Pugo holds the next egg; a cycling source releases it on the next tick.
  if (dropper.source == SourceState::kRecovering) {
    Emit(EventKind::kReplaced, dropper.id, 0, Origin::kMachine);
  }
  dropper.source = SourceState::kHolding;
}

Session::Runtime* Session::PowerSource(EntityId counter) noexcept {
  for (const Link& link : links_) {
    if (link.to == PortRef{.part = counter, .port = Port::kPower}) {
      return FindRuntime(link.from.part);
    }
  }
  return nullptr;
}

void Session::Index(Runtime& counter, std::size_t slot) {
  const Origin origin = counter.pending[slot];
  counter.pending.erase(counter.pending.begin() +
                        static_cast<std::ptrdiff_t>(slot));
  const auto step =
      static_cast<std::uint64_t>(FindPart(document_, counter.id)->params.step);
  counter.value += step;
  counter.lifetime += step;
  (origin == Origin::kManual ? counter.manual : counter.machine) += step;
  Earn(counter.id, DeviceFunction::kCounter, kCountReward * step, origin);
  counter.next_index = tick_ + kIndexTicks;
  counter.last_active = tick_;
  Emit(EventKind::kCounted, counter.id, counter.value, origin);
}

// Ratchet and pawl (MODEL-01): one activation per certified rearm. A machine
// activation advances `step` teeth and draws `step` indexing work from its
// reserve; while that reserve is short, the oldest manual activation indexes
// instead, so the player's clicks never wait behind starved automation.
// Register zeroing with an interlock: a requested reset starts only when the
// in-flight index stroke has finished (the next safe boundary), runs its
// stroke, then commits zero. Counts admitted meanwhile stay pending and index
// afterwards; nothing accepted is cleared. Returns true while it holds the
// register. Same-tick count and reset: the reset takes the next boundary.
bool Session::RunZeroing(Runtime& counter) {
  if (counter.zero_until != 0) {
    if (tick_ < counter.zero_until) {
      return true;
    }
    counter.zero_until = 0;
    counter.value = 0;
    counter.manual = 0;
    counter.machine = 0;
    counter.last_active = tick_;
    Emit(EventKind::kCounterReset, counter.id, counter.pending.size(),
         Origin::kMachine);
    return true;
  }
  if (!counter.zero_requested || tick_ < counter.next_index) {
    return false;
  }
  counter.zero_requested = false;
  counter.zero_until = tick_ + kZeroTicks;
  counter.last_active = tick_;
  counter.active = true;
  return true;
}

void Session::RunCounter(Runtime& counter) {
  if (RunZeroing(counter) || counter.pending.empty() ||
      tick_ < counter.next_index) {
    return;
  }
  if (counter.pending.front() == Origin::kManual) {
    Index(counter, 0);
    return;
  }
  Runtime& reserve = *PowerSource(counter.id);
  const std::uint64_t work =
      kIndexWork *
      static_cast<std::uint64_t>(FindPart(document_, counter.id)->params.step);
  if (reserve.value >= work) {
    reserve.value -= work;
    reserve.machine += work;
    stats_.delivered += work;
    Index(counter, 0);
    return;
  }
  const auto manual = std::ranges::find(counter.pending, Origin::kManual);
  if (manual != counter.pending.end()) {
    Index(counter, static_cast<std::size_t>(manual - counter.pending.begin()));
  }
}

void Session::RunCatcher(Runtime& catcher) {
  const PlacedPart& part = *FindPart(document_, catcher.id);
  const Aabb cup{
      .lower = CellPosition(part.x + 1.0, part.y + 0.5),
      .upper = CellPosition(part.x + (2.0 * kFinePerMacro) - 1.0,
                            part.y + kFinePerMacro),
  };
  std::optional<Body> resting;
  for (const Body& body : world_.Bodies()) {
    const bool inside =
        Overlaps(Aabb{.lower = body.pose.p, .upper = body.pose.p}, cup);
    if (inside && AtRest(body)) {
      resting = body;
      break;
    }
  }
  if (!resting) {
    catcher.dwell = 0;
    return;
  }
  if (++catcher.dwell < kAcceptTicks) {
    return;
  }
  // Explicit acceptance boundary: the payload leaves the world and its source
  // takes a fresh egg (K40/K41 source contract).
  catcher.dwell = 0;
  const Body payload = *resting;
  world_.RemoveBody(payload.id);
  ++catcher.value;
  catcher.last_active = tick_;
  catcher.active = true;
  // Every payload came from the one dropper, which still records it and who
  // released it. The journey's outcome carries that provenance; the catcher's
  // signal to linked machinery stays mechanical.
  Runtime& dropper = *std::ranges::find(parts_, payload.id, &Runtime::payload);
  Emit(EventKind::kAccepted, catcher.id, catcher.value, dropper.release_origin);
  Send(catcher.id, Port::kAccepted, Origin::kMachine);
  Harvest(catcher, payload);
  Earn(catcher.id, DeviceFunction::kJourney, kCatchReward,
       dropper.release_origin);
  dropper.source = SourceState::kReturning;
  dropper.payload = 0;
  dropper.timer = tick_ + kReturnTicks;
  ++stats_.journeys;
}

// T_fail = T0 * (1 + alpha * min(d / H, cap)), never less than T0 + the minimum
// extra (PE §5.12). d: failure position to catcher center; H: release height.
std::uint64_t Session::RecoveryDelay(const Transform& pose) const {
  const PlacedPart& catcher =
      *FindPart(document_, FindPartOfKind(document_, PartKind::kCatcher));
  const PlacedPart& dropper =
      *FindPart(document_, FindPartOfKind(document_, PartKind::kDropper));
  const Vec2 target = CellPosition(catcher.x + kFinePerMacro,
                                   catcher.y + (0.5 * kFinePerMacro));
  const double height =
      std::max(static_cast<double>(kFinePerMacro),
               dropper.y + (0.5 * kFinePerMacro) - catcher.y) *
      kCell;
  const double ratio = std::min(Length(pose.p - target) / height, kRecoveryCap);
  const double extra =
      std::max(kRecoveryPenalty * ratio * static_cast<double>(kReturnTicks),
               static_cast<double>(kMinExtraTicks));
  return kReturnTicks + static_cast<std::uint64_t>(std::ceil(extra));
}

// A committed outcome earns only if `part` belongs to a Device whose function
// it fulfils. Membership is exclusive, so one completion earns at most once;
// the u64 lifetime cannot overflow within any supported run (1e6 Eggbucks a
// second for half a million years).
void Session::Earn(EntityId part, DeviceFunction function, std::uint64_t amount,
                   Origin origin) {
  const auto device =
      std::ranges::find_if(document_.devices, [&](const Device& entry) {
        return entry.function == function &&
               std::ranges::find(entry.members, part) != entry.members.end();
      });
  if (device == document_.devices.end()) {
    return;
  }
  economy_.balance += amount;
  economy_.earned += amount;
  DeviceStats& tally = device_stats_[static_cast<std::size_t>(
      device - document_.devices.begin())];
  const bool manual = origin == Origin::kManual;
  (manual ? tally.manual_outcomes : tally.automatic_outcomes) += 1;
  (manual ? tally.manual_eggbucks : tally.automatic_eggbucks) += amount;
  Emit(EventKind::kEggbucksEarned, device->id, amount, origin);
}

// Every failed master journey costs the distance-sensitive recovery delay.
void Session::FailMaster(Runtime& dropper, const Transform& pose) {
  const std::uint64_t delay = RecoveryDelay(pose);
  dropper.source = SourceState::kRecovering;
  dropper.payload = 0;
  dropper.dwell = 0;
  dropper.timer = tick_ + delay;
  stats_.recovery_ticks += delay;
}

void Session::OnFracture(const Fracture& fracture) {
  Emit(EventKind::kFractured, 0, static_cast<std::uint64_t>(fracture.cause),
       Origin::kMachine);
  spills_.push_back(Spill{.egg = fracture.body,
                          .pose = fracture.pose,
                          .expires = tick_ + kSpillTicks});
  FailMaster(*std::ranges::find(parts_, fracture.body, &Runtime::payload),
             fracture.pose);
  ++stats_.fractures;
}

// An in-flight master payload that stays at rest outside every catcher (a
// catcher accepts long before kTrapTicks) is trapped: it leaves the world and
// Pugo recovers a fresh one under the failure penalty.
void Session::WatchMaster(Runtime& dropper) {
  if (dropper.source != SourceState::kInFlight) {
    return;
  }
  const Body& payload =
      *std::ranges::find(world_.Bodies(), dropper.payload, &Body::id);
  dropper.dwell = AtRest(payload) ? dropper.dwell + 1 : 0;
  if (dropper.dwell < kTrapTicks) {
    return;
  }
  const Transform pose = payload.pose;
  Emit(EventKind::kTrapped, dropper.id, payload.id, Origin::kMachine);
  world_.RemoveBody(dropper.payload);
  FailMaster(dropper, pose);
  ++stats_.trapped;
}

// The harvester captures the accepted payload's actual descent from its
// release point. Linked stores share it in proportion to their free capacity,
// so no store claims energy another received, link order decides nothing, and
// what no store can hold (including integer remainders) is dissipated.
void Session::Harvest(const Runtime& catcher, const Body& payload) {
  const PlacedPart& dropper =
      *FindPart(document_, FindPartOfKind(document_, PartKind::kDropper));
  const double release = (dropper.y + (0.5 * kFinePerMacro)) * kCell;
  const double descent = std::max(0.0, release - payload.pose.p.y);
  const auto available = static_cast<std::uint64_t>(
      kHarvestEfficiency * payload.mass * kGravity * descent * 1.0e6);
  std::vector<Runtime*> stores;
  std::uint64_t free = 0;
  for (const Link& link : links_) {
    if (link.from == PortRef{.part = catcher.id, .port = Port::kHarvest}) {
      Runtime* const store = FindRuntime(link.to.part);
      stores.push_back(store);
      free += kReservoirCapacity - store->value;
    }
  }
  if (free == 0) {
    return;
  }
  const std::uint64_t transfer = std::min(available, free);
  for (Runtime* const store : stores) {
    const std::uint64_t accepted =
        transfer * (kReservoirCapacity - store->value) / free;
    store->value += accepted;
    store->manual += accepted;
    store->last_active = tick_;
    store->active = true;
    stats_.harvested += accepted;
    Emit(EventKind::kCharged, store->id, store->value, Origin::kMachine);
  }
}

void Session::AdmitInputs() {
  const std::vector<Command> commands = std::exchange(commands_, {});
  const std::vector<Signal> signals = std::exchange(signals_, {});
  for (const Command& command : commands) {
    Receive(*FindRuntime(command.part), command.port, Origin::kManual);
  }
  for (const Signal& signal : signals) {
    Receive(*FindRuntime(signal.part), signal.port, signal.origin);
  }
}

void Session::Settle() {
  for (Runtime& part : parts_) {
    if (part.kind == PartKind::kCatcher) {
      RunCatcher(part);
    }
  }
  for (Runtime& part : parts_) {
    if (part.kind == PartKind::kDropper) {
      WatchMaster(part);
    }
  }
  std::erase_if(spills_, [&](const Spill& spill) {
    const bool expired = tick_ >= spill.expires;
    if (expired) {
      Emit(EventKind::kSpillExpired, 0, spill.egg, Origin::kMachine);
    }
    return expired;
  });
}

void Session::Step(std::uint32_t ticks) {
  for (std::uint32_t index = 0; index < ticks; ++index) {
    AdmitInputs();
    for (Runtime& part : parts_) {
      if (part.kind == PartKind::kDropper) {
        RunDropper(part);
      } else if (part.kind == PartKind::kCounter) {
        RunCounter(part);
      }
    }
    for (const Fracture& fracture : world_.Step()) {
      OnFracture(fracture);
    }
    Settle();
    ++tick_;
  }
}

std::uint8_t Session::Status(const Runtime& part) const noexcept {
  std::uint8_t flags = kBuilt;
  const auto links_into = [&](Port port) {
    return std::ranges::any_of(links_, [&](const Link& link) {
      return link.to == PortRef{.part = part.id, .port = port};
    });
  };
  const auto links_from = [&](Port port) {
    return std::ranges::any_of(links_, [&](const Link& link) {
      return link.from == PortRef{.part = part.id, .port = port};
    });
  };
  const bool linked =
      part.kind == PartKind::kDisplay
          ? links_into(Port::kValue)
          : std::ranges::any_of(Ports(part.kind), [&](const PortSpec& spec) {
              return spec.direction == PortDirection::kOut
                         ? links_from(spec.port)
                         : links_into(spec.port);
            });
  if (linked) {
    flags |= kLinked;
  }
  if (part.source != SourceState::kReturning &&
      part.source != SourceState::kRecovering) {
    flags |= kReady;
  }
  if (part.active && tick_ - part.last_active <= kWorkingTicks) {
    flags |= kWorking;
  }
  if (part.value > 0) {
    flags |= kAlive;
  }
  if (part.source == SourceState::kInFlight && part.dwell >= kSuspectTicks) {
    flags |= kSuspected;
  }
  return flags;
}

Snapshot Session::GetSnapshot() const {
  Snapshot view;
  view.tick = tick_;
  view.stats = stats_;
  view.economy = economy_;
  view.devices = device_stats_;
  for (const Body& body : world_.Bodies()) {
    view.bodies.push_back(
        BodyView{.id = body.id, .role = body.role, .pose = body.pose});
  }
  for (const Runtime& part : parts_) {
    PartView entry{
        .id = part.id,
        .kind = part.kind,
        .value = part.value,
        .manual = part.manual,
        .machine = part.machine,
        .pending = static_cast<std::uint32_t>(part.pending.size()),
        .source = part.source,
        .status = Status(part),
        .rearm = part.next_index > tick_ ? part.next_index - tick_ : 0,
        .since_active = part.active ? tick_ - part.last_active : kNeverActive,
        .zeroing = part.zero_until > tick_ ? part.zero_until - tick_ : 0,
        .lifetime = part.lifetime,
    };
    if (part.kind == PartKind::kDisplay) {
      // A display projects its linked committed value; it never stores one.
      for (const Link& link : links_) {
        if (link.to.part == part.id) {
          const Runtime& source = *FindRuntime(link.from.part);
          entry.value = source.value;
          entry.manual = source.manual;
          entry.machine = source.machine;
        }
      }
      entry.status = static_cast<std::uint8_t>(
          entry.value > 0 ? entry.status | kAlive : entry.status);
    }
    view.parts.push_back(entry);
  }
  for (const Spill& spill : spills_) {
    view.spills.push_back(SpillView{.egg = spill.egg,
                                    .pose = spill.pose,
                                    .remaining = spill.expires - tick_});
  }
  return view;
}

std::vector<Event> Session::DrainEvents() { return std::exchange(events_, {}); }

void Session::WriteState(ByteWriter& writer) const {
  writer.U32(kCheckpointMagic);
  writer.U16(kCheckpointVersion);
  for (const std::uint8_t byte : project_digest_) {
    writer.U8(byte);
  }
  writer.U64(tick_);
  writer.U32(next_body_);
  for (const std::uint64_t value : {
           stats_.releases,
           stats_.journeys,
           stats_.fractures,
           stats_.harvested,
           stats_.delivered,
           stats_.recovery_ticks,
           stats_.trapped,
           economy_.balance,
           economy_.earned,
           economy_.spent,
           economy_.refunded,
       }) {
    writer.U64(value);
  }
  world_.Write(writer);
  for (const Runtime& part : parts_) {
    writer.U64(part.value);
    writer.U64(part.manual);
    writer.U64(part.machine);
    writer.U32(static_cast<std::uint32_t>(part.pending.size()));
    for (const Origin origin : part.pending) {
      writer.U8(static_cast<std::uint8_t>(origin));
    }
    writer.U64(part.next_index);
    writer.U8(static_cast<std::uint8_t>(part.source));
    writer.U32(part.payload);
    writer.U64(part.timer);
    writer.U32(part.dwell);
    writer.U64(part.last_active);
    writer.Boolean(part.active);
    writer.Boolean(part.zero_requested);
    writer.U64(part.zero_until);
    writer.U64(part.lifetime);
    writer.U8(static_cast<std::uint8_t>(part.release_origin));
  }
  for (const DeviceStats& tally : device_stats_) {
    for (const std::uint64_t value : {
             tally.manual_outcomes,
             tally.automatic_outcomes,
             tally.manual_eggbucks,
             tally.automatic_eggbucks,
         }) {
      writer.U64(value);
    }
  }
  writer.U32(static_cast<std::uint32_t>(commands_.size()));
  for (const Command& command : commands_) {
    writer.U32(command.part);
    writer.U8(static_cast<std::uint8_t>(command.port));
  }
  writer.U32(static_cast<std::uint32_t>(signals_.size()));
  for (const Signal& signal : signals_) {
    writer.U32(signal.part);
    writer.U8(static_cast<std::uint8_t>(signal.port));
    writer.U8(static_cast<std::uint8_t>(signal.origin));
  }
  writer.U32(static_cast<std::uint32_t>(spills_.size()));
  for (const Spill& spill : spills_) {
    writer.U32(spill.egg);
    WriteTransform(writer, spill.pose);
    writer.U64(spill.expires);
  }
}

std::size_t Session::Adopt(const Session& previous) {
  tick_ = previous.tick_;
  next_body_ = previous.next_body_;
  stats_ = previous.stats_;
  economy_ = previous.economy_;
  for (DeviceStats& tally : device_stats_) {
    const auto old = std::ranges::find(previous.device_stats_, tally.device,
                                       &DeviceStats::device);
    if (old != previous.device_stats_.end()) {
      tally = *old;
    }
  }
  std::size_t kept = 0;
  for (Runtime& part : parts_) {
    const auto old = std::ranges::find(previous.parts_, part.id, &Runtime::id);
    if (old == previous.parts_.end() || old->kind != part.kind) {
      continue;
    }
    part = *old;
    part.payload = 0;
    part.dwell = 0;
    if (part.kind == PartKind::kDropper) {
      part.source = SourceState::kHolding;
    }
    ++kept;
  }
  return kept;
}

std::vector<std::uint8_t> Session::Checkpoint() const {
  ByteWriter writer;
  WriteState(writer);
  return writer.Take();
}

Sha256Digest Session::StateDigest() const { return Sha256(Checkpoint()); }

bool Session::Restore(std::span<const std::uint8_t> bytes) {
  // Decode into a copy so a malformed checkpoint leaves this session untouched.
  Session next(document_);
  ByteReader reader(bytes);
  bool same_project =
      reader.U32() == kCheckpointMagic && reader.U16() == kCheckpointVersion;
  for (const std::uint8_t byte : project_digest_) {
    same_project = reader.U8() == byte && same_project;
  }
  if (!same_project) {
    return false;
  }
  next.tick_ = reader.U64();
  next.next_body_ = reader.U32();
  for (std::uint64_t* value : {
           &next.stats_.releases,
           &next.stats_.journeys,
           &next.stats_.fractures,
           &next.stats_.harvested,
           &next.stats_.delivered,
           &next.stats_.recovery_ticks,
           &next.stats_.trapped,
           &next.economy_.balance,
           &next.economy_.earned,
           &next.economy_.spent,
           &next.economy_.refunded,
       }) {
    *value = reader.U64();
  }
  // Semantic validation: a ledger that does not balance is corrupt, however
  // canonical its bytes (never repaired by clamping).
  const Economy& ledger = next.economy_;
  if (ledger.spent > ledger.earned + ledger.refunded ||
      ledger.balance != ledger.earned + ledger.refunded - ledger.spent) {
    return false;
  }
  next.world_.Read(reader);
  for (Runtime& part : next.parts_) {
    part.value = reader.U64();
    part.manual = reader.U64();
    part.machine = reader.U64();
    const std::size_t pending = reader.Count(kCounterBuffer);
    for (std::size_t index = 0; index < pending; ++index) {
      part.pending.push_back(static_cast<Origin>(reader.U8() & 1U));
    }
    part.next_index = reader.U64();
    // Masked into range; the canonical re-encode check rejects any other byte.
    part.source = static_cast<SourceState>(reader.U8() & 3U);
    part.payload = reader.U32();
    part.timer = reader.U64();
    part.dwell = reader.U32();
    part.last_active = reader.U64();
    part.active = reader.Boolean();
    part.zero_requested = reader.Boolean();
    part.zero_until = reader.U64();
    part.lifetime = reader.U64();
    part.release_origin = static_cast<Origin>(reader.U8() & 1U);
    // Stored work is bounded by the store: a save can never hold more energy
    // than the mechanism can (no energy injected by editing bytes).
    if (part.kind == PartKind::kReservoir && part.value > kReservoirCapacity) {
      return false;
    }
  }
  std::uint64_t attributed = 0;
  for (DeviceStats& tally : next.device_stats_) {
    for (std::uint64_t* value : {
             &tally.manual_outcomes,
             &tally.automatic_outcomes,
             &tally.manual_eggbucks,
             &tally.automatic_eggbucks,
         }) {
      *value = reader.U64();
    }
    attributed += tally.manual_eggbucks + tally.automatic_eggbucks;
  }
  // Devices can only have earned what the ledger credited.
  if (attributed > ledger.earned) {
    return false;
  }
  const std::size_t commands = reader.Count(kCommandsPerTick);
  for (std::size_t index = 0; index < commands; ++index) {
    const EntityId part = reader.U32();
    const std::uint8_t port = reader.U8();
    next.commands_.push_back(
        Command{.part = part, .port = static_cast<Port>(port & 15U)});
  }
  const std::size_t signals = reader.Count(kMaxSignals);
  for (std::size_t index = 0; index < signals; ++index) {
    const EntityId part = reader.U32();
    const std::uint8_t port = reader.U8();
    const std::uint8_t origin = reader.U8();
    next.signals_.push_back(Signal{
        .part = part,
        .port = static_cast<Port>(port & 15U),
        .origin = static_cast<Origin>(origin & 1U),
    });
  }
  const std::size_t spills = reader.Count(kMaxSpills);
  for (std::size_t index = 0; index < spills; ++index) {
    const std::uint32_t egg = reader.U32();
    const Transform pose = ReadTransform(reader);
    next.spills_.push_back(
        Spill{.egg = egg, .pose = pose, .expires = reader.U64()});
  }
  if (!reader.Finished()) {
    return false;
  }
  // Queued work must address parts and ports that exist in this Project.
  const auto addressable = [&](EntityId part, Port port) {
    const PlacedPart* const placed = FindPart(document_, part);
    return placed != nullptr && HasPort(placed->kind, port);
  };
  const bool queued_valid =
      std::ranges::all_of(next.commands_,
                          [&](const Command& command) {
                            return addressable(command.part, command.port);
                          }) &&
      std::ranges::all_of(next.signals_, [&](const Signal& signal) {
        return addressable(signal.part, signal.port);
      });
  // Re-encoding must reproduce the input exactly: a canonical checkpoint has
  // one byte form, so any field outside its domain is rejected here.
  if (!queued_valid || next.Checkpoint() != std::vector<std::uint8_t>(
                                                bytes.begin(), bytes.end())) {
    return false;
  }
  *this = std::move(next);
  return true;
}

}  // namespace pugo::core
