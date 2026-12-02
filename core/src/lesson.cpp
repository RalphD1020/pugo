#include "pugo/core/lesson.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "pugo/core/catalog.hpp"
#include "pugo/core/project.hpp"
#include "pugo/core/session.hpp"
#include "pugo/core/templates.hpp"

namespace pugo::core {
namespace {

bool Satisfies(const Objective& objective, const Event& event) noexcept {
  if (event.part != objective.part) {
    return false;
  }
  switch (objective.kind) {
    case ObjectiveKind::kManualCount:
      return event.kind == EventKind::kCounted &&
             event.origin == Origin::kManual;
    case ObjectiveKind::kSafeJourney:
      return event.kind == EventKind::kAccepted;
    default:  // Release
      return event.kind == EventKind::kReleased;
  }
}

}  // namespace

LessonDefinition GetLessonDefinition(LessonId lesson_id) {
  // L01 — Hello, Pugo!: a running Little Journey and a reachable clicker.
  // Objectives: one accepted manual press that visibly advances the count,
  // and one actual safe journey (LESSON §3.2).
  LessonDefinition lesson;
  lesson.id = lesson_id;
  lesson.code = "L01";
  lesson.scenario = MakeTemplate(TemplateId::kStarter, "Hello, Pugo!");
  const EntityId counter = FindPartOfKind(lesson.scenario, PartKind::kCounter);
  const EntityId catcher = FindPartOfKind(lesson.scenario, PartKind::kCatcher);
  lesson.objectives = {
      Objective{
          .kind = ObjectiveKind::kManualCount, .part = counter, .required = 1},
      Objective{
          .kind = ObjectiveKind::kSafeJourney, .part = catcher, .required = 1},
  };
  return lesson;
}

LessonProgress::LessonProgress(std::vector<Objective> objectives)
    : objectives_(std::move(objectives)), counts_(objectives_.size(), 0) {}

bool LessonProgress::Observe(std::span<const Event> events) {
  for (const Event& event : events) {
    for (std::size_t index = 0; index < objectives_.size(); ++index) {
      if (Satisfies(objectives_[index], event) &&
          counts_[index] < objectives_[index].required) {
        ++counts_[index];
      }
    }
  }
  if (announced_ || !Complete()) {
    return false;
  }
  announced_ = true;
  return true;
}

bool LessonProgress::Complete() const noexcept {
  for (std::size_t index = 0; index < objectives_.size(); ++index) {
    if (counts_[index] < objectives_[index].required) {
      return false;
    }
  }
  return true;
}

std::uint32_t LessonProgress::Progress(std::size_t objective) const noexcept {
  return objective < counts_.size() ? counts_[objective] : 0;
}

}  // namespace pugo::core
