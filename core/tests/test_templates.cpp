// Released templates through the real Session: every recipe validates, and the
// journey delivers an actual safe arrival through the solver (DEFAULT-01).
//
// See also: core/include/pugo/core/templates.hpp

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

using pugo::core::Event;
using pugo::core::EventKind;
using pugo::core::PartKind;
using pugo::core::Port;
using pugo::core::ProjectDocument;
using pugo::core::Reason;
using pugo::core::Session;
using pugo::core::TemplateId;
using pugo::test::Case;
using pugo::test::Context;

std::size_t CountEvents(const std::vector<Event>& events, EventKind kind) {
  return static_cast<std::size_t>(
      std::ranges::count(events, kind, &Event::kind));
}

std::vector<Event> Run(Session& session, std::uint32_t ticks) {
  std::vector<Event> events;
  for (std::uint32_t tick = 0; tick < ticks; ++tick) {
    session.Step(1);
    const std::vector<Event> batch = session.DrainEvents();
    events.insert(events.end(), batch.begin(), batch.end());
  }
  return events;
}

void EveryTemplateValidates(Context& ctx) {
  for (const TemplateId template_id : {
           TemplateId::kBlank,
           TemplateId::kLittleClicker,
           TemplateId::kLittleJourney,
           TemplateId::kStarter,
       }) {
    const ProjectDocument document =
        pugo::core::MakeTemplate(template_id, "Template");
    ctx.Check(pugo::core::Validate(document) == Reason::kOk,
              "template validates");
    ctx.Check(
        pugo::core::Decode(pugo::core::Encode(document)).reason == Reason::kOk,
        "template round-trips");
  }
  const ProjectDocument starter =
      pugo::core::MakeTemplate(TemplateId::kStarter, "Starter");
  ctx.Check(
      starter.devices.size() == 2 && starter.links.size() == 5,
      "starter: both Devices, the powered journey counter and its reserve");
}

void LittleJourneyDeliversASafeArrival(Context& ctx) {
  const ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kLittleJourney, "Journey");
  Session session = pugo::fixtures::MakeSession(document);
  ctx.Check(session.Submit({.part = 1, .port = Port::kRelease}) ==
                pugo::core::Admission::kAccepted,
            "tap Pugo to release");
  const std::vector<Event> events = Run(session, 600);
  ctx.Check(CountEvents(events, EventKind::kReleased) == 1, "one release");
  ctx.Check(CountEvents(events, EventKind::kFractured) == 0,
            "the egg survives the journey");
  ctx.Check(CountEvents(events, EventKind::kAccepted) == 1,
            "the catcher accepts it");
  const auto snapshot = session.GetSnapshot();
  ctx.Check(snapshot.bodies.empty(), "the accepted egg leaves the world");
  ctx.Check(snapshot.parts[0].source == pugo::core::SourceState::kHolding,
            "Pugo holds a fresh egg");
}

void StarterCyclesAndCountsBothSources(Context& ctx) {
  const ProjectDocument document =
      pugo::core::MakeTemplate(TemplateId::kStarter, "Starter");
  Session session = pugo::fixtures::MakeSession(document);
  const auto counter = pugo::core::FindPartOfKind(document, PartKind::kCounter);
  const auto button = pugo::core::FindPartOfKind(document, PartKind::kButton);
  std::vector<Event> events = Run(session, 300);
  session.Submit({.part = button, .port = Port::kPressed});
  const std::vector<Event> later = Run(session, 900);
  events.insert(events.end(), later.begin(), later.end());
  const std::size_t journeys = CountEvents(events, EventKind::kAccepted);
  ctx.Check(journeys >= 2, "the journey repeats on its own");
  ctx.Check(CountEvents(events, EventKind::kFractured) == 0, "no egg cracks");
  const auto view = session.GetSnapshot();
  const auto& tally =
      *std::ranges::find(view.parts, counter, &pugo::core::PartView::id);
  ctx.Check(tally.manual == 1, "the player's press counted");
  ctx.Check(tally.machine == journeys, "every journey counted");
  ctx.Check(tally.value == journeys + 1, "one total from both sources");
}

constexpr std::array<Case, 3> kCases = {
    {
        {.name = "every_template_validates", .run = EveryTemplateValidates},
        {
            .name = "little_journey_delivers_a_safe_arrival",
            .run = LittleJourneyDeliversASafeArrival,
        },
        {
            .name = "starter_cycles_and_counts_both_sources",
            .run = StarterCyclesAndCountsBothSources,
        },
    },
};

}  // namespace

void pugo::tests::RunTemplates(pugo::test::Totals& totals) {
  pugo::test::RunSuite("Templates", kCases, totals);
}
