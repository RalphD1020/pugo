// Lessons & Challenges engine: objectives complete only from committed events;
// a synthetic lesson qualifies the engine, then L01 runs end to end.
//
// See also: core/include/pugo/core/lesson.hpp

#include <array>
#include <vector>

#include "fixtures.hpp"
#include "harness.hpp"
#include "pugo/core/catalog.hpp"
#include "pugo/core/lesson.hpp"
#include "pugo/core/project.hpp"
#include "pugo/core/session.hpp"
#include "pugo/core/templates.hpp"
#include "suites.hpp"

namespace {

using pugo::core::Event;
using pugo::core::EventKind;
using pugo::core::LessonProgress;
using pugo::core::Objective;
using pugo::core::ObjectiveKind;
using pugo::core::Origin;
using pugo::core::PartKind;
using pugo::core::Port;
using pugo::core::Session;
using pugo::test::Case;
using pugo::test::Context;

Event MakeEvent(EventKind kind, pugo::core::EntityId part, Origin origin) {
  return Event{
      .tick = 0, .kind = kind, .part = part, .value = 1, .origin = origin};
}

void ObjectivesNeedCommittedOutcomes(Context& ctx) {
  LessonProgress progress({
      Objective{.kind = ObjectiveKind::kManualCount, .part = 4, .required = 1},
      Objective{.kind = ObjectiveKind::kSafeJourney, .part = 2, .required = 2},
  });
  const std::vector<Event> noise = {
      MakeEvent(EventKind::kCountAdmitted, 4,
                Origin::kManual),  // a request, not a commit
      MakeEvent(EventKind::kCounted, 4,
                Origin::kMachine),  // the machine's count
      MakeEvent(EventKind::kCounted, 5, Origin::kManual),  // another counter
      MakeEvent(EventKind::kReleased, 2, Origin::kManual),
  };
  ctx.Check(!progress.Observe(noise) && progress.Progress(0) == 0,
            "noise completes nothing");
  const std::vector<Event> real = {
      MakeEvent(EventKind::kCounted, 4, Origin::kManual),
      MakeEvent(EventKind::kCounted, 4, Origin::kManual),
      MakeEvent(EventKind::kAccepted, 2, Origin::kMachine),
  };
  ctx.Check(!progress.Observe(real), "one journey of two");
  ctx.Check(progress.Progress(0) == 1 && progress.Progress(1) == 1,
            "progress capped at required");
  ctx.Check(progress.Observe(std::vector<Event>{
                MakeEvent(EventKind::kAccepted, 2, Origin::kMachine)}),
            "completion announced");
  ctx.Check(progress.Complete() && !progress.Observe(real),
            "announced only once");
  ctx.Check(progress.Progress(9) == 0 && progress.ObjectiveCount() == 2,
            "bounded queries");
}

void SyntheticLessonQualifiesTheEngine(Context& ctx) {
  // Engine-only fixture: "release one egg" over a normal Project.
  const auto document = pugo::core::MakeTemplate(
      pugo::core::TemplateId::kLittleJourney, "fixture");
  Session session = pugo::fixtures::MakeSession(document);
  LessonProgress progress(
      {Objective{.kind = ObjectiveKind::kRelease, .part = 1, .required = 1}});
  session.Step(10);
  ctx.Check(!progress.Observe(session.DrainEvents()), "idle does nothing");
  session.Submit({.part = 1, .port = Port::kRelease});
  session.Step(1);
  ctx.Check(progress.Observe(session.DrainEvents()),
            "a real release completes it");
}

void HelloPugoRunsEndToEnd(Context& ctx) {
  const auto lesson =
      pugo::core::GetLessonDefinition(pugo::core::LessonId::kHelloPugo);
  ctx.Check(lesson.code == "L01", "stable lesson code");
  ctx.Check(pugo::core::Validate(lesson.scenario) == pugo::core::Reason::kOk,
            "scenario validates");
  ctx.Check(lesson.objectives.size() == 2, "a tap and a journey");
  Session session = pugo::fixtures::MakeSession(lesson.scenario);
  LessonProgress progress(lesson.objectives);
  session.Step(120);
  ctx.Check(!progress.Observe(session.DrainEvents()),
            "watching alone is not the goal");
  const auto button =
      pugo::core::FindPartOfKind(lesson.scenario, PartKind::kButton);
  session.Submit({.part = button, .port = Port::kPressed});
  bool completed = false;
  for (int second = 0; second < 20 && !completed; ++second) {
    session.Step(60);
    completed = progress.Observe(session.DrainEvents());
  }
  ctx.Check(completed && progress.Complete(),
            "a tap plus a real journey completes L01");
}

constexpr std::array<Case, 3> kCases = {
    {
        {.name = "objectives_need_committed_outcomes",
         .run = ObjectivesNeedCommittedOutcomes},
        {
            .name = "synthetic_lesson_qualifies_the_engine",
            .run = SyntheticLessonQualifiesTheEngine,
        },
        {.name = "hello_pugo_runs_end_to_end", .run = HelloPugoRunsEndToEnd},
    },
};

}  // namespace

void pugo::tests::RunLesson(pugo::test::Totals& totals) {
  pugo::test::RunSuite("Lesson", kCases, totals);
}
