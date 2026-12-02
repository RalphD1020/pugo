// Session runtime: admission, mixed-source counting with the bounded buffer
// (INPUT-001), local harvesting with no free or duplicated work (ENERGY-001),
// fracture and trap recovery (RECOVERY-001), behavior independent of names and
// construction order, checkpoints that continue exactly and fail closed.
//
// See also: core/include/pugo/core/session.hpp

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "fixtures.hpp"
#include "harness.hpp"
#include "pugo/core/catalog.hpp"
#include "pugo/core/project.hpp"
#include "pugo/core/session.hpp"
#include "pugo/core/templates.hpp"
#include "suites.hpp"

namespace {

using pugo::core::Admission;
using pugo::core::EntityId;
using pugo::core::Event;
using pugo::core::EventKind;
using pugo::core::PartKind;
using pugo::core::PartView;
using pugo::core::Port;
using pugo::core::ProjectDocument;
using pugo::core::Session;
using pugo::core::SourceState;
using pugo::core::TemplateId;
using pugo::test::Case;
using pugo::test::Context;

Session Make(const ProjectDocument& document) {
  return pugo::fixtures::MakeSession(document);
}

EntityId PartOf(const ProjectDocument& document, PartKind kind) {
  return pugo::core::FindPartOfKind(document, kind);
}

PartView ViewOf(const Session& session, EntityId part) {
  const auto view = session.GetSnapshot();
  return *std::ranges::find(view.parts, part, &PartView::id);
}

std::vector<Event> Run(Session& session, std::uint32_t ticks) {
  std::vector<Event> events;
  for (std::uint32_t tick = 0; tick < ticks; ++tick) {
    session.Step(1);
    const auto batch = session.DrainEvents();
    events.insert(events.end(), batch.begin(), batch.end());
  }
  return events;
}

std::size_t Count(const std::vector<Event>& events, EventKind kind) {
  return static_cast<std::size_t>(
      std::ranges::count(events, kind, &Event::kind));
}

void CreationAndAdmission(Context& ctx) {
  ProjectDocument invalid = pugo::core::BlankProject("x");
  invalid.board_width = 1;
  ctx.Check(!Session::Create(invalid).has_value(),
            "an invalid Project never runs");
  const ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kLittleClicker, "c");
  Session session = Make(document);
  const EntityId counter = PartOf(document, PartKind::kCounter);
  ctx.Check(session.Submit({.part = 99, .port = Port::kPressed}) ==
                Admission::kUnknownPart,
            "unknown part");
  ctx.Check(session.Submit({.part = counter, .port = Port::kCount}) ==
                Admission::kNotManual,
            "outputs are not player verbs");
  ctx.Check(session.Submit({.part = counter, .port = Port::kValue}) ==
                Admission::kNotManual,
            "missing port refused");
  for (std::size_t index = 0; index < pugo::core::kCommandsPerTick; ++index) {
    session.Submit({.part = counter, .port = Port::kIncrement});
  }
  ctx.Check(session.Submit({.part = counter, .port = Port::kIncrement}) ==
                Admission::kInputLimit,
            "bounded admission per tick");
  ctx.Check(session.Document().parts.size() == 5, "session keeps its document");

  ProjectDocument mirrored =
      pugo::core::MakeTemplate(TemplateId::kLittleJourney, "m");
  mirrored.parts.back().params.mirrored = true;
  ctx.Check(Session::Create(mirrored).has_value(), "mirrored ramps compile");
}

void ClickerCountsPressesThroughLinks(Context& ctx) {
  const ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kLittleClicker, "c");
  Session session = Make(document);
  const EntityId button = PartOf(document, PartKind::kButton);
  const EntityId counter = PartOf(document, PartKind::kCounter);
  const EntityId display = PartOf(document, PartKind::kDisplay);
  ctx.Check((ViewOf(session, display).status & pugo::core::kAlive) == 0,
            "nothing shown yet");
  for (int press = 0; press < 3; ++press) {
    session.Submit({.part = button, .port = Port::kPressed});
    Run(session, 2);
  }
  const auto events = Run(session, 30);
  const PartView shown = ViewOf(session, display);
  ctx.Check(shown.value == 3 && shown.manual == 3 && shown.machine == 0,
            "display projects 3");
  ctx.Check((shown.status & pugo::core::kLinked) != 0 &&
                (shown.status & pugo::core::kAlive) != 0,
            "display is linked and alive");
  ctx.Check(ViewOf(session, button).value == 3, "three presses");
  ctx.Check((ViewOf(session, counter).status & pugo::core::kWorking) != 0,
            "counter working");
  ctx.Check(Count(events, EventKind::kCounted) >= 1,
            "commits arrive after the press");
  Run(session, 60);
  ctx.Check((ViewOf(session, counter).status & pugo::core::kWorking) == 0,
            "quiet again");
  ctx.Check(
      ViewOf(session, 1).status == (pugo::core::kBuilt | pugo::core::kReady),
      "an unlinked dropper is built and ready");
}

void BufferBoundsBurstsWithoutLosingWork(Context& ctx) {
  const ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kLittleClicker, "c");
  Session session = Make(document);
  const EntityId counter = PartOf(document, PartKind::kCounter);
  for (int index = 0; index < 40; ++index) {
    session.Submit({.part = counter, .port = Port::kIncrement});
  }
  std::vector<Event> events = Run(session, 1);
  ctx.Check(Count(events, EventKind::kCountAdmitted) == 32,
            "32 pending unit operations");
  ctx.Check(Count(events, EventKind::kCounterBusy) == 8,
            "overflow refused explicitly");
  ctx.Check(ViewOf(session, counter).pending == 31,
            "one indexed on the first tick");
  events = Run(session, 5 * 32);
  std::vector<std::uint64_t> commits;
  for (const Event& event : events) {
    if (event.kind == EventKind::kCounted) {
      commits.push_back(event.tick);
    }
  }
  ctx.Check(ViewOf(session, counter).value == 32,
            "every admitted operation committed");
  ctx.Check(commits.size() == 31 &&
                commits[1] - commits[0] == pugo::core::kIndexTicks,
            "never faster than the certified 12 per second");
}

void ResetKeepsPendingWork(Context& ctx) {
  const ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kLittleClicker, "c");
  Session session = Make(document);
  const EntityId counter = PartOf(document, PartKind::kCounter);
  for (int index = 0; index < 3; ++index) {
    session.Submit({.part = counter, .port = Port::kIncrement});
  }
  Run(session, 1);
  session.Submit({.part = counter, .port = Port::kReset});
  session.Submit(
      {.part = counter, .port = Port::kReset});  // a second turn merges
  std::vector<Event> events = Run(session, 3);
  ctx.Check(Count(events, EventKind::kResetAdmitted) == 2 &&
                Count(events, EventKind::kCounterReset) == 0,
            "the reset waits for the in-flight index stroke");
  ctx.Check(ViewOf(session, counter).value == 1,
            "the first count stands until zeroing");
  events = Run(session, 2 + pugo::core::kZeroTicks);
  ctx.Check(Count(events, EventKind::kCounterReset) == 1,
            "one zeroing stroke commits once");
  const PartView zeroed = ViewOf(session, counter);
  ctx.Check(zeroed.value == 0 && zeroed.pending == 2 && zeroed.lifetime == 1,
            "zero committed; pending counts kept; lifetime untouched");
  Run(session, 3 * pugo::core::kIndexTicks);
  const PartView after = ViewOf(session, counter);
  ctx.Check(after.value == 2 && after.lifetime == 3,
            "pending work counts after the reset");
}

void ZeroingPresentsItsStroke(Context& ctx) {
  const ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kLittleClicker, "c");
  Session session = Make(document);
  const EntityId counter = PartOf(document, PartKind::kCounter);
  session.Submit({.part = counter, .port = Port::kReset});
  Run(session, 1);
  ctx.Check(ViewOf(session, counter).zeroing == pugo::core::kZeroTicks - 1,
            "an idle register starts zeroing at once");
  session.Submit({.part = counter, .port = Port::kIncrement});
  Run(session, pugo::core::kZeroTicks);
  const PartView done = ViewOf(session, counter);
  ctx.Check(done.zeroing == 0 && done.value == 0 && done.pending == 1,
            "a count during the stroke waits for it");
  Run(session, 2);
  ctx.Check(ViewOf(session, counter).value == 1, "and then counts");
}

void ReleaseRefusedWhileInFlight(Context& ctx) {
  const ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kLittleJourney, "j");
  Session session = Make(document);
  session.Submit({.part = 1, .port = Port::kRelease});
  session.Submit({.part = 1, .port = Port::kRelease});
  const auto events = Run(session, 2);
  ctx.Check(Count(events, EventKind::kReleased) == 1 &&
                Count(events, EventKind::kReleaseRefused) == 1,
            "one egg at a time");
  ctx.Check(ViewOf(session, 1).source == SourceState::kInFlight, "in flight");
  ctx.Check(session.GetSnapshot().bodies.size() == 1,
            "the egg is in the world");
}

ProjectDocument BreakingProject(bool cycling) {
  // Bare catcher straight under the mouth: a ~25 cm fall onto a hard face.
  ProjectDocument document = pugo::core::BlankProject("break");
  document.parts[1].params.padded = false;
  document.parts[0].params.auto_release = cycling;
  return document;
}

void FractureThenContinuousReplacement(Context& ctx) {
  Session session = Make(BreakingProject(false));
  session.Submit({.part = 1, .port = Port::kRelease});
  std::vector<Event> events = Run(session, 60);
  ctx.Check(Count(events, EventKind::kFractured) == 1,
            "a hard fall cracks the egg");
  ctx.Check(ViewOf(session, 1).source == SourceState::kRecovering,
            "Pugo recovers");
  ctx.Check((ViewOf(session, 1).status & pugo::core::kReady) == 0,
            "not ready while recovering");
  const auto snapshot = session.GetSnapshot();
  ctx.Check(snapshot.bodies.empty() && snapshot.spills.size() == 1,
            "the spill replaces the egg");
  ctx.Check(snapshot.spills[0].remaining > 0, "the spill counts down");
  ctx.Check(
      snapshot.stats.fractures == 1 && snapshot.stats.recovery_ticks >= 75,
      "failure statistics with at least T0 + the minimum extra");
  // A checkpoint taken mid-spill carries the spill and the recovery timer.
  Session copy = Make(BreakingProject(false));
  ctx.Check(copy.Restore(session.Checkpoint()),
            "mid-spill checkpoint restores");
  events = Run(session, 300);
  ctx.Check(Count(events, EventKind::kReplaced) == 1,
            "a fresh egg after the recovery delay");
  ctx.Check(ViewOf(session, 1).source == SourceState::kHolding,
            "held for the player's tap");
  events = Run(session, 300);
  ctx.Check(Count(events, EventKind::kSpillExpired) == 1,
            "the spill expires once");
  ctx.Check(session.GetSnapshot().spills.empty(), "no lingering spill");

  Session cycling = Make(BreakingProject(true));
  events = Run(cycling, 240);
  ctx.Check(Count(events, EventKind::kFractured) >= 1 &&
                Count(events, EventKind::kReplaced) >= 1,
            "a cycling source releases its replacement");
}

// Ticks from the fracture to the replacement for a bare drop with the catcher
// at `catcher_x` (the egg falls at x ≈ 42 cells).
std::uint64_t RecoveryTicks(std::int32_t catcher_x) {
  ProjectDocument document = BreakingProject(false);
  document.parts[1].x = catcher_x;
  Session session = Make(document);
  session.Submit({.part = 1, .port = Port::kRelease});
  const auto events = Run(session, 600);
  const auto fractured =
      std::ranges::find(events, EventKind::kFractured, &Event::kind);
  const auto replaced =
      std::ranges::find(events, EventKind::kReplaced, &Event::kind);
  return replaced->tick - fractured->tick;
}

void RecoveryGrowsWithDistance(Context& ctx) {
  const std::uint64_t near = RecoveryTicks(30);
  const std::uint64_t far = RecoveryTicks(70);
  ctx.Check(near >= pugo::core::kReturnTicks + pugo::core::kMinExtraTicks,
            "failing beside the catcher still costs more than a catch");
  ctx.Check(far > near,
            "failing farther from the catcher recovers more slowly");
  ctx.Check(far <= pugo::core::kReturnTicks * 5, "bounded by T0 (1 + 2 x 2)");
}

// The starter's links: [Charge, Supply→Power, Accepted→Increment,
// Pressed→Increment, Count→Value] in some order; remove one by its target port.
ProjectDocument StarterWithout(Port target) {
  ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kStarter, "s");
  std::erase_if(document.links, [target](const pugo::core::Link& link) {
    return link.to.port == target;
  });
  return document;
}

void PoweredCountingUsesTheReserve(Context& ctx) {
  const ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kStarter, "s");
  Session session = Make(document);
  const EntityId counter = PartOf(document, PartKind::kCounter);
  const EntityId reserve = PartOf(document, PartKind::kReservoir);
  Run(session, 900);
  const auto view = session.GetSnapshot();
  const PartView tally = ViewOf(session, counter);
  const PartView stored = ViewOf(session, reserve);
  ctx.Check(view.stats.journeys >= 2 && tally.machine == view.stats.journeys,
            "every journey counted by powered automation");
  ctx.Check(stored.manual == view.stats.harvested && view.stats.harvested > 0,
            "reserve received exactly the harvested work");
  ctx.Check(stored.machine == tally.machine * pugo::core::kIndexWork &&
                view.stats.delivered == stored.machine,
            "each machine index drew its work");
  ctx.Check(stored.value <= stored.manual - stored.machine &&
                stored.value <= pugo::core::kReservoirCapacity,
            "no work created: a full reserve discards the excess");
}

void StarvedAutomationWaitsAndClicksPass(Context& ctx) {
  const ProjectDocument document = StarterWithout(Port::kCharge);
  Session session = Make(document);
  const EntityId counter = PartOf(document, PartKind::kCounter);
  const EntityId button = PartOf(document, PartKind::kButton);
  Run(session, 600);
  ctx.Check(ViewOf(session, counter).machine == 0 &&
                ViewOf(session, counter).pending > 0,
            "without renewal the machine increments wait");
  session.Submit({.part = button, .port = Port::kPressed});
  Run(session, 20);
  ctx.Check(ViewOf(session, counter).manual == 1,
            "the player's click never waits behind them");
}

void UnpoweredAutomationIsRefused(Context& ctx) {
  Session session = Make(StarterWithout(Port::kPower));
  const auto events = Run(session, 600);
  ctx.Check(Count(events, EventKind::kUnpowered) >= 1,
            "machine increments need a power link");
  ctx.Check(Count(events, EventKind::kCounted) == 0,
            "nothing counted without work");
}

std::uint64_t FirstCharge(const std::vector<Event>& events) {
  return std::ranges::find(events, EventKind::kCharged, &Event::kind)->value;
}

// Independent oracle: the mouth center sits at (84 + 6) fine cells x 3 mm =
// 0.270 m; an egg resting on its side in the catcher has its center 12-18 mm
// above the floor. Captured work = 0.5 x 0.012 kg x 9.81 m/s^2 x descent.
void HarvestCapturesTheActualDescent(Context& ctx) {
  Session session = Make(pugo::core::MakeTemplate(TemplateId::kStarter, "s"));
  const auto events = Run(session, 600);
  const std::uint64_t charge = FirstCharge(events);
  ctx.Check(charge >= 14'833 && charge <= 15'187,
            "one journey's captured descent, in micro-joules");
  ctx.Check(
      Count(events, EventKind::kCharged) == Count(events, EventKind::kAccepted),
      "one harvest per accepted journey");
}

void StoresShareOneHarvest(Context& ctx) {
  ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kStarter, "s");
  const EntityId catcher = PartOf(document, PartKind::kCatcher);
  // The second store takes the display's place, clear of the egg's path.
  pugo::core::Edit removal;
  removal.kind = pugo::core::EditKind::kRemovePart;
  removal.target = PartOf(document, PartKind::kDisplay);
  pugo::core::Edit second;
  second.part_kind = PartKind::kReservoir;
  second.x = 60;
  second.y = 60;
  second.params = pugo::core::DefaultParams(PartKind::kReservoir);
  ctx.Check(pugo::core::ApplyEdit(document, removal).reason ==
                pugo::core::Reason::kOk,
            "display removed");
  const auto placed = pugo::core::ApplyEdit(document, second);
  ctx.Check(placed.reason == pugo::core::Reason::kOk, "second store placed");
  pugo::core::Edit link;
  link.kind = pugo::core::EditKind::kAddLink;
  link.from = {.part = catcher, .port = Port::kHarvest};
  link.to = {.part = placed.created, .port = Port::kCharge};
  ctx.Check(
      pugo::core::ApplyEdit(document, link).reason == pugo::core::Reason::kOk,
      "a second store on the same harvester");
  Session single = Make(pugo::core::MakeTemplate(TemplateId::kStarter, "s"));
  Session shared = Make(document);
  const auto alone_events = Run(single, 600);
  const auto shared_events = Run(shared, 600);
  // The first journey: every store starts empty, so a Charged value is what it
  // received.
  const std::uint64_t first =
      std::ranges::find(shared_events, EventKind::kAccepted, &Event::kind)
          ->tick;
  std::uint64_t split = 0;
  std::uint64_t second_share = 0;
  for (const Event& event : shared_events) {
    if (event.kind == EventKind::kCharged && event.tick == first) {
      split += event.value;
      second_share = event.part == placed.created ? event.value : second_share;
    }
  }
  const std::uint64_t alone = FirstCharge(alone_events);
  ctx.Check(split <= alone && alone - split <= 1,
            "two stores never claim more than one journey");
  ctx.Check(second_share * 2 >= split - 1 && second_share * 2 <= split + 1,
            "equally free stores share equally");
}

void EventsNeverSupplyWork(Context& ctx) {
  ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kStarter, "s");
  pugo::core::Edit link;
  link.kind = pugo::core::EditKind::kAddLink;
  link.from = {.part = PartOf(document, PartKind::kButton),
               .port = Port::kPressed};
  link.to = {.part = PartOf(document, PartKind::kReservoir),
             .port = Port::kCharge};
  ctx.Check(pugo::core::ApplyEdit(document, link).reason ==
                pugo::core::Reason::kInvalidLink,
            "a click cannot charge a reserve");
}

ProjectDocument ShelfProject() {
  ProjectDocument document = pugo::core::BlankProject("shelf");
  pugo::core::Edit shelf;
  shelf.part_kind = PartKind::kRamp;
  shelf.x = 18;
  shelf.y = 48;
  shelf.params = pugo::core::DefaultParams(PartKind::kRamp);
  shelf.params.length_macros = 4;
  shelf.params.drop = 0;
  shelf.params.padded = true;
  pugo::core::ApplyEdit(document, shelf);
  return document;
}

void TrappedMasterRecovers(Context& ctx) {
  const ProjectDocument document = ShelfProject();
  ctx.Check(document.parts.size() == 3, "a padded shelf under Pugo's mouth");
  Session session = Make(document);
  session.Submit({.part = 1, .port = Port::kRelease});
  std::vector<Event> events = Run(session, 60 + pugo::core::kSuspectTicks + 10);
  ctx.Check(Count(events, EventKind::kTrapped) == 0 &&
                ViewOf(session, 1).source == SourceState::kInFlight,
            "resting is not failure: no premature recovery");
  ctx.Check((ViewOf(session, 1).status & pugo::core::kSuspected) != 0,
            "only a diagnostic suspicion after the short window");
  events = Run(session, pugo::core::kTrapTicks + 60);
  ctx.Check(Count(events, EventKind::kFractured) == 0,
            "a soft landing, no crack");
  ctx.Check(Count(events, EventKind::kTrapped) == 1,
            "resting outside the catcher is a trap");
  if (Count(events, EventKind::kTrapped) != 1) {
    return;
  }
  ctx.Check(ViewOf(session, 1).source != SourceState::kInFlight &&
                session.GetSnapshot().bodies.empty(),
            "the journey ended and the trapped egg left the world");
  const auto trapped =
      std::ranges::find(events, EventKind::kTrapped, &Event::kind)->tick;
  const auto later = Run(session, 400);
  events.insert(events.end(), later.begin(), later.end());
  ctx.Check(Count(events, EventKind::kReplaced) == 1,
            "Pugo brings a fresh egg");
  if (Count(events, EventKind::kReplaced) != 1) {
    return;
  }
  const auto replaced =
      std::ranges::find(events, EventKind::kReplaced, &Event::kind)->tick;
  ctx.Check(replaced - trapped >=
                pugo::core::kReturnTicks + pugo::core::kMinExtraTicks,
            "a trapped journey costs more than a catch");
  const auto stats = session.GetSnapshot().stats;
  ctx.Check(stats.trapped == 1 && stats.journeys == 0 && stats.harvested == 0,
            "a failed journey earns nothing");
}

// A counter enclosure right under Pugo's mouth (top ~72 cells below the
// release point, a ~0.17 m fall). Bare structure takes nearly all the impact
// work into the shell; the liner absorbs ~14/15 of it (generic material laws).
ProjectDocument EnclosureProject(bool padded) {
  ProjectDocument document = pugo::core::BlankProject("enclosure");
  pugo::core::Edit counter;
  counter.part_kind = PartKind::kCounter;
  counter.x = 30;
  counter.y = 12;
  counter.params = pugo::core::DefaultParams(PartKind::kCounter);
  counter.params.padded = padded;
  pugo::core::ApplyEdit(document, counter);
  return document;
}

void EnclosuresAreIndestructibleOrdinarySurfaces(Context& ctx) {
  const ProjectDocument bare = EnclosureProject(false);
  const ProjectDocument soft = EnclosureProject(true);
  ctx.Check(bare.parts.size() == 3 && soft.parts.size() == 3,
            "a padded enclosure is a valid choice");
  Session hard_hit = Make(bare);
  Session soft_hit = Make(soft);
  hard_hit.Submit({.part = 1, .port = Port::kRelease});
  soft_hit.Submit({.part = 1, .port = Port::kRelease});
  const auto hard_events = Run(hard_hit, 60);
  const auto soft_events = Run(soft_hit, 60);
  ctx.Check(Count(hard_events, EventKind::kFractured) == 1,
            "an egg can still crack on a bare enclosure");
  ctx.Check(Count(soft_events, EventKind::kFractured) == 0,
            "a padded enclosure protects it");
  ctx.Check(hard_hit.Document().parts.size() == 3,
            "the enclosure itself is never damaged");
}

void SnapshotsPublishCanonicalTiming(Context& ctx) {
  const ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kLittleClicker, "c");
  Session session = Make(document);
  const EntityId counter = PartOf(document, PartKind::kCounter);
  ctx.Check(ViewOf(session, counter).since_active == pugo::core::kNeverActive,
            "never operated");
  session.Submit({.part = counter, .port = Port::kIncrement});
  Run(session, 1);
  const PartView indexed = ViewOf(session, counter);
  ctx.Check(
      indexed.rearm == pugo::core::kIndexTicks - 1 && indexed.since_active == 1,
      "the ratchet rearms over the certified interval");
  Run(session, pugo::core::kIndexTicks);
  ctx.Check(ViewOf(session, counter).rearm == 0, "ready again");
}

// Eggbucks (ECON-001): only qualified Device outcomes earn, once per committed
// completion, equally for manual and automatic sources; a fresh run starts at
// zero and a local reset never takes earnings back.
void DevicesEarnEggbucksFromOutcomes(Context& ctx) {
  const ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kLittleClicker, "c");
  Session session = Make(document);
  const EntityId counter = PartOf(document, PartKind::kCounter);
  ctx.Check(session.GetSnapshot().economy.balance == 0,
            "every run starts at zero");
  session.Submit({.part = counter, .port = Port::kIncrement});
  session.Submit(
      {.part = PartOf(document, PartKind::kButton), .port = Port::kPressed});
  const std::vector<Event> events = Run(session, 20);
  ctx.Check(Count(events, EventKind::kEggbucksEarned) == 2,
            "one reward per committed count");
  ctx.Check(
      session.GetSnapshot().economy.earned == 2 * pugo::core::kCountReward,
      "a press and a direct count earn alike");
  session.Submit({.part = counter, .port = Port::kReset});
  Run(session, 20);
  const auto ledger = session.GetSnapshot().economy;
  ctx.Check(ledger.balance == 2 && ledger.earned == 2 && ledger.spent == 0,
            "a local reset never takes earnings back");
  Session copy = Make(document);
  ctx.Check(copy.Restore(session.Checkpoint()) &&
                copy.GetSnapshot().economy.balance == 2,
            "the ledger survives save and restore");
  const pugo::core::DeviceStats tally = session.GetSnapshot().devices.at(0);
  ctx.Check(tally.device == document.devices.at(0).id &&
                tally.manual_outcomes == 2 && tally.automatic_outcomes == 0 &&
                tally.manual_eggbucks == ledger.earned &&
                tally.automatic_eggbucks == 0,
            "device statistics split outcomes by cause and reconcile with the "
            "ledger");
  ctx.Check(copy.GetSnapshot().devices.at(0).manual_outcomes == 2,
            "device statistics survive save and restore");
  Session continued = Make(document);
  continued.Adopt(session);
  ctx.Check(continued.GetSnapshot().devices.at(0).manual_eggbucks == 2,
            "a paused edit keeps each Device's history");

  // A counter outside any counting Device earns nothing, even beside one.
  ProjectDocument loose = document;
  loose.devices.clear();
  pugo::core::Edit other;
  other.part_kind = PartKind::kCounter;
  other.x = 0;
  other.y = 20;
  other.params = pugo::core::DefaultParams(PartKind::kCounter);
  const auto placed = pugo::core::ApplyEdit(loose, other);
  pugo::core::Edit device;
  device.kind = pugo::core::EditKind::kCreateDevice;
  device.label = "Other";
  device.function = pugo::core::DeviceFunction::kCounter;
  device.members = {placed.created};
  ctx.Check(placed.reason == pugo::core::Reason::kOk &&
                pugo::core::ApplyEdit(loose, device).reason ==
                    pugo::core::Reason::kOk,
            "a second counting Device elsewhere");
  Session unqualified = Make(loose);
  unqualified.Adopt(session);
  ctx.Check(
      unqualified.GetSnapshot().devices.at(0).manual_eggbucks == 0 &&
          unqualified.GetSnapshot().economy.earned == 2,
      "a dissolved Device's row goes; the project's lifetime earnings stay");
  const std::uint64_t before = unqualified.GetSnapshot().economy.earned;
  unqualified.Submit({.part = counter, .port = Port::kIncrement});
  Run(unqualified, 20);
  ctx.Check(ViewOf(unqualified, counter).value > 0 &&
                unqualified.GetSnapshot().economy.earned == before,
            "the mechanism still works; only Devices earn");
}

void JourneysEarnWhenTheDeviceCatches(Context& ctx) {
  Session session = Make(pugo::core::MakeTemplate(TemplateId::kStarter, "s"));
  Run(session, 900);
  const auto view = session.GetSnapshot();
  // Starter: the Journey Device earns per catch and the Clicker per powered
  // count.
  ctx.Check(
      view.economy.earned >= view.stats.journeys * pugo::core::kCatchReward &&
          view.stats.journeys >= 2,
      "every safe catch of the Journey Device earns");
  std::uint64_t attributed = 0;
  std::uint64_t automatic = 0;
  for (const pugo::core::DeviceStats& tally : view.devices) {
    attributed += tally.manual_eggbucks + tally.automatic_eggbucks;
    automatic += tally.automatic_outcomes;
  }
  ctx.Check(
      attributed == view.economy.earned && automatic >= view.stats.journeys,
      "device statistics reconcile exactly with the project ledger");
}

// ENERGY: every store starts empty (no work exists before a harvester receives
// some); a hand-released journey's catch is a manual outcome; a save cannot
// hold more energy than its store.
void EnergyStartsEmptyAndJourneysKeepProvenance(Context& ctx) {
  for (const TemplateId template_id : {
           TemplateId::kBlank,
           TemplateId::kLittleClicker,
           TemplateId::kLittleJourney,
           TemplateId::kStarter,
       }) {
    const Session fresh = Make(pugo::core::MakeTemplate(template_id, "t"));
    ctx.Check(std::ranges::all_of(fresh.GetSnapshot().parts,
                                  [](const PartView& part) {
                                    return part.kind != PartKind::kReservoir ||
                                           part.value == 0;
                                  }),
              "every new store is empty");
  }

  const ProjectDocument journey =
      pugo::core::MakeTemplate(TemplateId::kLittleJourney, "j");
  Session manual = Make(journey);
  manual.Submit({.part = 1, .port = Port::kRelease});
  const std::vector<Event> events = Run(manual, 400);
  const auto accepted =
      std::ranges::find(events, EventKind::kAccepted, &Event::kind);
  ctx.Check(accepted != events.end() &&
                accepted->origin == pugo::core::Origin::kManual,
            "a hand-released journey arrives as a manual outcome");
  std::uint64_t manual_outcomes = 0;
  std::uint64_t automatic_outcomes = 0;
  for (const pugo::core::DeviceStats& tally : manual.GetSnapshot().devices) {
    manual_outcomes += tally.manual_outcomes;
    automatic_outcomes += tally.automatic_outcomes;
  }
  ctx.Check(manual_outcomes == manual.GetSnapshot().stats.journeys &&
                manual_outcomes >= 1 && automatic_outcomes == 0,
            "the Journey Device credits the hand that released the egg");

  Session charged = Make(pugo::core::MakeTemplate(TemplateId::kStarter, "s"));
  Run(charged, 900);
  const std::uint64_t stored =
      ViewOf(charged, PartOf(charged.Document(), PartKind::kReservoir)).value;
  const std::vector<std::uint8_t> good = charged.Checkpoint();
  std::array<std::uint8_t, 8> pattern{};
  for (std::size_t byte = 0; byte < pattern.size(); ++byte) {
    pattern.at(byte) = static_cast<std::uint8_t>(stored >> (8U * byte));
  }
  const auto offset = std::ranges::search(good, pattern).begin() - good.begin();
  const auto with_value = [&](std::uint64_t value) {
    std::vector<std::uint8_t> bytes = good;
    for (std::size_t byte = 0; byte < pattern.size(); ++byte) {
      bytes.at(static_cast<std::size_t>(offset) + byte) =
          static_cast<std::uint8_t>(value >> (8U * byte));
    }
    return bytes;
  };
  Session target = Make(charged.Document());
  ctx.Check(stored > 0 && target.Restore(with_value(stored - 1)),
            "any stored work within capacity restores");
  ctx.Check(!target.Restore(with_value(pugo::core::kReservoirCapacity + 1)),
            "a save cannot hold more energy than its store");
}

void UnbalancedLedgersAreRejected(Context& ctx) {
  const ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kLittleClicker, "c");
  Session session = Make(document);
  session.Submit(
      {.part = PartOf(document, PartKind::kCounter), .port = Port::kIncrement});
  Run(session, 10);
  const auto good = session.Checkpoint();
  // Layout: magic 4, version 2, project digest 32, tick 8, next body 4,
  // 7 statistics x 8 = 106, then balance, earned, spent, refunded.
  constexpr std::size_t kBalance = 106;
  constexpr std::size_t kSpent = kBalance + 16;
  const auto patched = [&](std::size_t offset) {
    std::vector<std::uint8_t> bytes = good;
    bytes.at(offset) = 99;
    return bytes;
  };
  Session target = Make(document);
  ctx.Check(!target.Restore(patched(kBalance)),
            "balance must equal the ledger");
  ctx.Check(!target.Restore(patched(kSpent)), "spending more than ever earned");
  // After the parts come the Device statistics (4 x u64 per Device), then the
  // empty command, signal and spill queues (3 x u32) at the end.
  const std::size_t device_eggbucks = good.size() - 12 - 32 + 16;
  ctx.Check(!target.Restore(patched(device_eggbucks)),
            "devices cannot claim more Eggbucks than the ledger earned");
  ctx.Check(target.Restore(good), "a balanced ledger restores");
}

// Names, Device grouping and the order Parts and Links were added are not
// physics: the same construction behaves the same, part by part.
void BehaviorIgnoresNamesAndOrder(Context& ctx) {
  const ProjectDocument original =
      pugo::core::MakeTemplate(TemplateId::kStarter, "s");
  ProjectDocument shuffled = original;
  shuffled.name = "Renamed world";
  for (pugo::core::Device& device : shuffled.devices) {
    device.label = "Something else";
  }
  std::ranges::reverse(shuffled.devices);
  std::ranges::reverse(shuffled.parts);
  std::ranges::reverse(shuffled.links);
  ctx.Check(pugo::core::Validate(shuffled) == pugo::core::Reason::kOk,
            "still a valid construction");
  Session first = Make(original);
  Session second = Make(shuffled);
  Run(first, 1200);
  Run(second, 1200);
  const auto left = first.GetSnapshot();
  const auto right = second.GetSnapshot();
  bool same = left.stats.journeys == right.stats.journeys &&
              left.stats.harvested == right.stats.harvested &&
              left.stats.delivered == right.stats.delivered &&
              left.stats.journeys > 0;
  for (const PartView& part : left.parts) {
    const PartView other = ViewOf(second, part.id);
    same = same && part.value == other.value && part.manual == other.manual &&
           part.machine == other.machine;
  }
  ctx.Check(same, "every part ends in the same state");
}

void PausedUpgradeKeepsRunState(Context& ctx) {
  ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kStarter, "s");
  Session running = Make(document);
  Run(running, 600);
  const EntityId counter = PartOf(document, PartKind::kCounter);
  const std::uint64_t count = ViewOf(running, counter).value;
  // Paused upgrade: the counter now advances 5 per activation; a new button
  // too.
  std::ranges::find(document.parts, counter, &pugo::core::PlacedPart::id)
      ->params.step = 5;
  pugo::core::Edit button;
  button.part_kind = PartKind::kButton;
  button.x = 0;
  button.y = 72;
  button.params = pugo::core::DefaultParams(PartKind::kButton);
  ctx.Check(
      pugo::core::ApplyEdit(document, button).reason == pugo::core::Reason::kOk,
      "upgraded");
  Session upgraded = Make(document);
  ctx.Check(upgraded.Adopt(running) == running.GetSnapshot().parts.size(),
            "every old part carried");
  ctx.Check(upgraded.Tick() == running.Tick(), "same run, same tick");
  ctx.Check(ViewOf(upgraded, counter).value == count,
            "the count survives the upgrade");
  ctx.Check(ViewOf(upgraded, 1).source == SourceState::kHolding &&
                upgraded.GetSnapshot().bodies.empty(),
            "no payload duplicated: Pugo holds a fresh egg");
  ctx.Check(upgraded.GetSnapshot().stats.journeys ==
                running.GetSnapshot().stats.journeys,
            "statistics continue");
  ProjectDocument replaced =
      pugo::core::MakeTemplate(TemplateId::kLittleClicker, "c");
  Session other = Make(replaced);
  ctx.Check(other.Adopt(running) < running.GetSnapshot().parts.size(),
            "parts whose kind changed start fresh");
}

void EventsAreBounded(Context& ctx) {
  const ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kLittleClicker, "c");
  Session session = Make(document);
  const EntityId button = PartOf(document, PartKind::kButton);
  for (int tick = 0; tick < 40; ++tick) {
    for (std::size_t press = 0; press < pugo::core::kCommandsPerTick; ++press) {
      session.Submit({.part = button, .port = Port::kPressed});
    }
    session.Step(1);
  }
  ctx.Check(session.DrainEvents().size() == pugo::core::kEventCapacity,
            "bounded event log");
  ctx.Check(session.DroppedEvents() > 0, "overflow is counted");
  ctx.Check(session.DrainEvents().empty(), "drained");
}

void CheckpointContinuesExactly(Context& ctx) {
  const ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kStarter, "s");
  const EntityId button = PartOf(document, PartKind::kButton);
  const EntityId counter = PartOf(document, PartKind::kCounter);
  Session straight = Make(document);
  Run(straight, 100);
  for (int index = 0; index < 3; ++index) {
    straight.Submit({.part = button, .port = Port::kPressed});
    straight.Submit({.part = counter, .port = Port::kIncrement});
  }
  straight.Step(1);
  ctx.Check(ViewOf(straight, counter).pending > 0,
            "checkpoint carries pending work");
  const auto bytes = straight.Checkpoint();
  Session resumed = Make(document);
  ctx.Check(resumed.Restore(bytes), "restores");
  ctx.Check(resumed.StateDigest() == straight.StateDigest(), "identical state");
  straight.Step(400);
  resumed.Step(400);
  ctx.Check(resumed.StateDigest() == straight.StateDigest(),
            "identical after 400 ticks");
  ctx.Check(resumed.Tick() == straight.Tick(), "same tick");
}

std::vector<std::uint8_t> WithByte(std::vector<std::uint8_t> bytes,
                                   std::size_t offset, std::uint8_t value) {
  bytes.at(offset) = value;
  return bytes;
}

void CorruptCheckpointsFailClosed(Context& ctx) {
  const ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kLittleClicker, "c");
  const EntityId button = PartOf(document, PartKind::kButton);
  Session source = Make(document);
  source.Submit({.part = button, .port = Port::kPressed});
  source.Step(1);  // leaves one signal queued for the counter
  source.Submit(
      {.part = button, .port = Port::kPressed});  // one command queued
  const auto good = source.Checkpoint();
  Session target = Make(document);
  const auto before = target.StateDigest();
  ctx.Check(!target.Restore(WithByte(good, 0, 0)), "bad magic");
  ctx.Check(!target.Restore(WithByte(good, 4, 9)),
            "unknown checkpoint version");
  ctx.Check(!target.Restore(WithByte(good, good.size() - 5, 3)),
            "non-canonical origin byte");
  ctx.Check(!target.Restore(
                WithByte(good, 6, static_cast<std::uint8_t>(good[6] ^ 1U))),
            "different project");
  Session other = Make(pugo::core::MakeTemplate(TemplateId::kBlank, "b"));
  ctx.Check(!target.Restore(other.Checkpoint()),
            "another project's checkpoint");
  std::vector<std::uint8_t> trailing = good;
  trailing.push_back(0);
  ctx.Check(!target.Restore(trailing), "trailing bytes");
  // Tail layout: commands [count u32][part u32][port u8], signals [count u32]
  // [part u32][port u8][origin u8], spills [count u32].
  const std::size_t spill_count = good.size() - 4;
  const std::size_t signal_part = spill_count - 6;
  const std::size_t command_port = signal_part - 4 - 1;
  const std::size_t command_part = command_port - 4;
  ctx.Check(!target.Restore(WithByte(good, command_part, 99)),
            "command for a missing part");
  ctx.Check(!target.Restore(WithByte(good, command_port, 9)),
            "non-canonical port byte");
  ctx.Check(!target.Restore(WithByte(good, signal_part, 99)),
            "signal for a missing part");
  ctx.Check(!target.Restore(WithByte(good, spill_count, 200)),
            "spill count bounded");
  ctx.Check(target.StateDigest() == before, "failed restores change nothing");
  ctx.Check(target.Restore(good), "the intact checkpoint restores");
}

constexpr std::array<Case, 27> kCases = {
    {
        {
            .name = "energy_starts_empty_and_journeys_keep_provenance",
            .run = EnergyStartsEmptyAndJourneysKeepProvenance,
        },
        {
            .name = "devices_earn_eggbucks_from_outcomes",
            .run = DevicesEarnEggbucksFromOutcomes,
        },
        {
            .name = "journeys_earn_when_the_device_catches",
            .run = JourneysEarnWhenTheDeviceCatches,
        },
        {.name = "unbalanced_ledgers_are_rejected",
         .run = UnbalancedLedgersAreRejected},
        {
            .name = "enclosures_are_indestructible_ordinary_surfaces",
            .run = EnclosuresAreIndestructibleOrdinarySurfaces,
        },
        {.name = "snapshots_publish_canonical_timing",
         .run = SnapshotsPublishCanonicalTiming},
        {.name = "zeroing_presents_its_stroke",
         .run = ZeroingPresentsItsStroke},
        {
            .name = "harvest_captures_the_actual_descent",
            .run = HarvestCapturesTheActualDescent,
        },
        {.name = "stores_share_one_harvest", .run = StoresShareOneHarvest},
        {.name = "events_never_supply_work", .run = EventsNeverSupplyWork},
        {.name = "trapped_master_recovers", .run = TrappedMasterRecovers},
        {.name = "behavior_ignores_names_and_order",
         .run = BehaviorIgnoresNamesAndOrder},
        {.name = "paused_upgrade_keeps_run_state",
         .run = PausedUpgradeKeepsRunState},
        {.name = "recovery_grows_with_distance",
         .run = RecoveryGrowsWithDistance},
        {.name = "powered_counting_uses_the_reserve",
         .run = PoweredCountingUsesTheReserve},
        {
            .name = "starved_automation_waits_and_clicks_pass",
            .run = StarvedAutomationWaitsAndClicksPass,
        },
        {.name = "unpowered_automation_is_refused",
         .run = UnpoweredAutomationIsRefused},
        {.name = "creation_and_admission", .run = CreationAndAdmission},
        {
            .name = "clicker_counts_presses_through_links",
            .run = ClickerCountsPressesThroughLinks,
        },
        {
            .name = "buffer_bounds_bursts_without_losing_work",
            .run = BufferBoundsBurstsWithoutLosingWork,
        },
        {.name = "reset_keeps_pending_work", .run = ResetKeepsPendingWork},
        {.name = "release_refused_while_in_flight",
         .run = ReleaseRefusedWhileInFlight},
        {
            .name = "fracture_then_continuous_replacement",
            .run = FractureThenContinuousReplacement,
        },
        {.name = "events_are_bounded", .run = EventsAreBounded},
        {.name = "checkpoint_continues_exactly",
         .run = CheckpointContinuesExactly},
        {.name = "corrupt_checkpoints_fail_closed",
         .run = CorruptCheckpointsFailClosed},
        {
            .name = "status_tracks_commissioning",
            .run =
                [](Context& ctx) {
                  const ProjectDocument document =
                      pugo::core::MakeTemplate(TemplateId::kStarter, "s");
                  Session session = Make(document);
                  const EntityId catcher = PartOf(document, PartKind::kCatcher);
                  ctx.Check((ViewOf(session, catcher).status &
                             pugo::core::kAlive) == 0,
                            "not alive before its first arrival");
                  Run(session, 600);
                  ctx.Check(
                      (ViewOf(session, catcher).status & pugo::core::kAlive) !=
                              0 &&
                          (ViewOf(session, catcher).status &
                           pugo::core::kLinked) != 0,
                      "alive after a real arrival, linked to the counter");
                },
        },
    },
};

}  // namespace

void pugo::tests::RunSession(pugo::test::Totals& totals) {
  pugo::test::RunSuite("Session", kCases, totals);
}
