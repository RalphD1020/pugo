#ifndef PUGO_CORE_SESSION_HPP
#define PUGO_CORE_SESSION_HPP

// One running Project (spec SIM-001, INPUT-001, ENERGY-001, RECOVERY-001). The
// session compiles a validated ProjectDocument into world geometry and
// functional part state, then advances one canonical tick at a time:
//
//   1. admit queued player commands (captured → admitted, in submission order)
//   2. deliver signals emitted last tick along typed Links (boundary delivery)
//   3. run the dropper cycle (release, reaction after a fracture, release
//   slots)
//   4. index counters at their certified throughput from a bounded buffer
//   5. step physics; commit fractures and safe catcher acceptance (with its
//      harvest transfer in the same tick)
//   6. recover a master payload that came to rest outside every catcher
//
// Manual and automatic inputs drive the same operations: a counter does not
// care whether an increment came from a finger or a journey, but it remembers
// the origin for the optional breakdown. An accepted increment is never lost;
// a full buffer refuses the new arrival explicitly (CounterBusy) and never
// fabricates a count. Everything a later tick depends on is in the
// checkpoint, so restore + step equals stepping straight through.
//
// See also: docs/reference/core.md (Session), game/native/src/pugo_session.cpp

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "pugo/core/catalog.hpp"
#include "pugo/core/codec.hpp"
#include "pugo/core/math.hpp"
#include "pugo/core/project.hpp"
#include "pugo/core/sha256.hpp"
#include "pugo/core/world.hpp"

namespace pugo::core {

constexpr std::size_t kCounterBuffer =
    32;                                   // pending unit operations (INPUT-01a)
constexpr std::uint64_t kIndexTicks = 5;  // one index per 5 ticks = 12/s
constexpr std::size_t kCommandsPerTick = 64;  // admitted per boundary
// Master recovery (PE §5.12, EGG-REC-01): a catch returns after T0; a failure
// waits T0 * (1 + alpha * min(d / H, cap)) with a minimum extra delay.
constexpr std::uint64_t kReturnTicks = 60;  // T0 = 1 s
constexpr double kRecoveryPenalty = 2.0;    // alpha
constexpr double kRecoveryCap = 2.0;        // r_max
constexpr std::uint64_t kMinExtraTicks =
    15;  // 0.25 T0: failing beside the catcher never beats a catch
// Pugo's replenishment of the master payload is the one external energy source
// (ENERGY-001). A catcher's harvester captures eta * m * g * dh of the
// payload's actual descent dh from release to rest, at most once per accepted
// journey.
constexpr double kHarvestEfficiency = 0.5;
constexpr std::uint64_t kReservoirCapacity = 100'000;  // micro-joules (K74 2×2)
constexpr std::uint64_t kIndexWork =
    500;  // micro-joules per machine-driven index
constexpr std::uint64_t kSpillTicks = 360;  // spill lifetime: 6 s
constexpr std::uint32_t kAcceptTicks = 6;   // catcher dwell before acceptance
// A master payload at rest outside every catcher is first only suspected stuck
// (a diagnostic status after kSuspectTicks), and recovered as trapped only
// after kTrapTicks: an explicit recovery heuristic, not proof it could never
// move. Supported holding mechanisms (gates, cups awaiting release) will take
// precedence over both when they join the catalog.
constexpr std::uint32_t kSuspectTicks = 120;
constexpr std::uint32_t kTrapTicks = 600;
// A register's zeroing stroke (rotary reset): admitted after any in-flight
// index completes, committed at the end of the stroke.
constexpr std::uint64_t kZeroTicks = 12;
// Device reward profiles (ECON-001; prototype values, not balance constants):
// Eggbucks per committed count unit of a Counter Device, and per safe catch of
// a Journey Device. Only qualified Device outcomes earn; Parts never do.
constexpr std::uint64_t kCountReward = 1;
constexpr std::uint64_t kCatchReward = 1;
constexpr std::size_t kEventCapacity = 4096;

enum class Origin : std::uint8_t { kManual, kMachine };

// Holding the next egg, an egg in flight, returning after a catch, recovering
// after a failure.
enum class SourceState : std::uint8_t {
  kHolding,
  kInFlight,
  kReturning,
  kRecovering
};

enum class EventKind : std::uint8_t {
  kPressed,         // button pressed (value: press count)
  kCountAdmitted,   // counter buffered an increment (value: pending)
  kCounted,         // counter committed an increment (value: count)
  kCounterBusy,     // buffer full; the arrival was refused
  kCounterReset,    // zeroing stroke committed; pending operations kept
  kReleased,        // dropper released an egg (value: egg body id)
  kReleaseRefused,  // release requested while not holding or mouth blocked
  kAccepted,      // catcher accepted a safe arrival (value: journeys received)
  kFractured,     // egg cracked (value: cause)
  kReplaced,      // a fresh egg after a fracture (value: egg body id)
  kSpillExpired,  // a spill finished (value: egg body id)
  kCharged,       // a reservoir received a harvest (value: stored micro-joules)
  kUnpowered,     // a machine increment reached a counter with no power link
  kTrapped,       // the master payload came to rest outside every catcher
  kResetAdmitted,   // a reset turn was admitted (merged into a pending or
                    // running stroke)
  kEggbucksEarned,  // a qualified Device outcome earned (part: device id,
                    // value: amount)
};

struct Event {
  std::uint64_t tick = 0;
  EventKind kind = EventKind::kPressed;
  EntityId part = 0;
  std::uint64_t value = 0;
  Origin origin = Origin::kMachine;
};

struct Command {
  EntityId part = 0;
  Port port = Port::kPressed;  // a manual port of the part (see catalog ports)
};

enum class Admission : std::uint8_t {
  kAccepted,
  kUnknownPart,
  kNotManual,
  kInputLimit
};

// Commissioning facts (SA §4.8) as status bits: independent, never one
// forced sequence.
inline constexpr std::uint8_t kBuilt = 1U << 0U;
inline constexpr std::uint8_t kLinked = 1U << 1U;
inline constexpr std::uint8_t kReady = 1U << 2U;
inline constexpr std::uint8_t kWorking = 1U << 3U;
inline constexpr std::uint8_t kAlive = 1U << 4U;
// Diagnostic: the master payload has rested outside every catcher for a while.
inline constexpr std::uint8_t kSuspected = 1U << 5U;

struct PartView {
  EntityId id = 0;
  PartKind kind = PartKind::kRamp;
  // Count, journeys received, displayed value, presses, or stored micro-joules
  // (reservoir: manual = received, machine = delivered).
  std::uint64_t value = 0;
  std::uint64_t manual = 0;
  std::uint64_t machine = 0;
  std::uint32_t pending = 0;
  SourceState source = SourceState::kHolding;
  std::uint8_t status = 0;
  // Canonical timing for presentation (PRES-MOTION-001): ticks until the
  // mechanism is ready again (a counter's ratchet rearm), and ticks since the
  // part last operated (kNeverActive if it never has).
  std::uint64_t rearm = 0;
  std::uint64_t since_active = 0;
  // A register's remaining zeroing-stroke ticks (0 when not zeroing), and its
  // lifetime advance, which no reset clears.
  std::uint64_t zeroing = 0;
  std::uint64_t lifetime = 0;
};

inline constexpr std::uint64_t kNeverActive = ~std::uint64_t{0};

struct BodyView {
  std::uint32_t id = 0;
  BodyRole role = BodyRole::kEgg;
  Transform pose;
};

struct SpillView {
  std::uint32_t egg = 0;
  Transform pose;
  std::uint64_t remaining = 0;  // ticks until expiry
};

// Run statistics (STATS-01): monotonic, canonical, carried in checkpoints.
struct RunStats {
  std::uint64_t releases = 0;
  std::uint64_t journeys = 0;  // accepted arrivals
  std::uint64_t fractures = 0;
  std::uint64_t harvested = 0;  // micro-joules into reservoirs
  std::uint64_t delivered = 0;  // micro-joules drawn by machines
  std::uint64_t recovery_ticks = 0;
  std::uint64_t trapped = 0;  // master journeys that ended trapped
};

// The run's project-local Eggbucks ledger (ECON-001): one resource, measured
// three ways. Invariant: balance == earned + refunded - spent. Every fresh
// run starts at zero; Eggbucks never create physical work.
struct Economy {
  std::uint64_t balance = 0;
  std::uint64_t earned = 0;  // lifetime, never decreases
  std::uint64_t spent = 0;
  std::uint64_t refunded = 0;
};

// Per-Device lifetime statistics (STAT-001): qualified outcomes and the
// Eggbucks they earned, split by the outcome's primary cause. Counted in the
// same step as the ledger credit, so the split always reconciles with it;
// project totals derive from these, never a second store. Dissolving a Device
// drops its row while the project's lifetime `earned` keeps the credit.
struct DeviceStats {
  EntityId device = 0;
  std::uint64_t manual_outcomes = 0;
  std::uint64_t automatic_outcomes = 0;
  std::uint64_t manual_eggbucks = 0;
  std::uint64_t automatic_eggbucks = 0;
};

struct Snapshot {
  std::uint64_t tick = 0;
  RunStats stats;
  Economy economy;
  std::vector<DeviceStats> devices;  // document order
  std::vector<BodyView> bodies;
  std::vector<PartView> parts;
  std::vector<SpillView> spills;
};

class Session {
 public:
  // Fails (nullopt) when the document does not validate.
  [[nodiscard]] static std::optional<Session> Create(
      const ProjectDocument& document);

  Admission Submit(const Command& command);
  void Step(std::uint32_t ticks);

  [[nodiscard]] std::uint64_t Tick() const noexcept { return tick_; }
  [[nodiscard]] Snapshot GetSnapshot() const;
  // Events since the previous drain, oldest first. Overflow beyond the
  // capacity drops the oldest and is counted, never silent.
  [[nodiscard]] std::vector<Event> DrainEvents();
  [[nodiscard]] std::uint64_t DroppedEvents() const noexcept {
    return dropped_events_;
  }

  [[nodiscard]] std::vector<std::uint8_t> Checkpoint() const;
  // Restores a checkpoint of the same Project; false (and unchanged) otherwise.
  bool Restore(std::span<const std::uint8_t> bytes);
  // Continues `previous` after a paused construction edit (RUN-ACTIVE-01):
  // tick, statistics and every part's retained state carry over by stable id
  // and kind; payloads in flight and spills do not (Pugo holds a fresh egg),
  // so nothing is duplicated. Returns how many parts kept their state.
  std::size_t Adopt(const Session& previous);
  [[nodiscard]] Sha256Digest StateDigest() const;
  [[nodiscard]] const ProjectDocument& Document() const noexcept {
    return document_;
  }

 private:
  struct Signal {
    EntityId part = 0;
    Port port = Port::kPressed;
    Origin origin = Origin::kMachine;
  };

  struct Runtime {
    EntityId id = 0;
    PartKind kind = PartKind::kRamp;
    std::uint64_t value = 0;
    std::uint64_t manual = 0;
    std::uint64_t machine = 0;
    std::vector<Origin> pending;  // FIFO, bounded by kCounterBuffer
    std::uint64_t next_index = 0;
    SourceState source = SourceState::kHolding;
    std::uint32_t payload = 0;
    std::uint64_t timer = 0;  // reaction end, then next release slot
    std::uint32_t dwell = 0;
    std::uint64_t last_active = 0;
    bool active = false;
    bool zero_requested = false;
    std::uint64_t zero_until =
        0;  // end of the running zeroing stroke, 0 if none
    std::uint64_t lifetime = 0;
    // Dropper: who started the journey in flight. A catch is that journey's
    // outcome, so it inherits the release's provenance (manual tap or cycle).
    Origin release_origin = Origin::kMachine;
  };

  struct Spill {
    std::uint32_t egg = 0;
    Transform pose;
    std::uint64_t expires = 0;
  };

  explicit Session(ProjectDocument document);

  void Emit(EventKind kind, EntityId part, std::uint64_t value, Origin origin);
  void Send(EntityId source, Port port, Origin origin);
  void Receive(Runtime& part, Port port, Origin origin);
  void AdmitInputs();
  void Settle();
  void Release(Runtime& dropper, Origin origin, EventKind kind);
  void RunDropper(Runtime& dropper);
  void RunCounter(Runtime& counter);
  void RunCatcher(Runtime& catcher);
  void OnFracture(const Fracture& fracture);
  void FailMaster(Runtime& dropper, const Transform& pose);
  void WatchMaster(Runtime& dropper);
  void Harvest(const Runtime& catcher, const Body& payload);
  [[nodiscard]] Runtime* FindRuntime(EntityId part_id) noexcept;
  [[nodiscard]] const Runtime* FindRuntime(EntityId part_id) const noexcept;
  [[nodiscard]] Aabb Mouth(const Runtime& dropper) const noexcept;
  [[nodiscard]] Runtime* PowerSource(EntityId counter) noexcept;
  [[nodiscard]] std::uint64_t RecoveryDelay(const Transform& pose) const;
  void Index(Runtime& counter, std::size_t slot);
  void Earn(EntityId part, DeviceFunction function, std::uint64_t amount,
            Origin origin);
  bool RunZeroing(Runtime& counter);
  [[nodiscard]] std::uint8_t Status(const Runtime& part) const noexcept;
  void WriteState(ByteWriter& writer) const;

  ProjectDocument document_;
  std::vector<Link> links_;  // document links in canonical simulation order
  Sha256Digest project_digest_{};
  World world_;
  std::vector<Runtime> parts_;
  std::vector<Command> commands_;
  std::vector<Signal> signals_;
  std::vector<Spill> spills_;
  std::vector<Event> events_;  // bounded by kEventCapacity
  std::uint64_t dropped_events_ = 0;
  std::uint64_t tick_ = 0;
  std::uint32_t next_body_ = 1;
  RunStats stats_;
  Economy economy_;
  std::vector<DeviceStats>
      device_stats_;  // one per document Device, same order
};

}  // namespace pugo::core

#endif  // PUGO_CORE_SESSION_HPP
