#ifndef PUGO_CORE_LESSON_HPP
#define PUGO_CORE_LESSON_HPP

// Lessons & Challenges engine (spec LESSON-001). A lesson is a normal
// Project scenario plus objective predicates evaluated only over committed
// session events: a request, a placement or an animation never completes an
// objective. No tutorial-only machinery: the scenario runs in the same
// Session as any Project, and a finished scenario is an ordinary Project the
// player can keep.
//
// See also: docs/reference/core.md (Lessons), game/src/domain/lesson_runner.gd

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "pugo/core/project.hpp"
#include "pugo/core/session.hpp"

namespace pugo::core {

enum class ObjectiveKind : std::uint8_t {
  kManualCount,  // a counter commits an increment that came from the player
  kSafeJourney,  // a catcher accepts a safe arrival
  kRelease,      // a dropper releases an egg
};

struct Objective {
  ObjectiveKind kind = ObjectiveKind::kManualCount;
  EntityId part = 0;
  std::uint32_t required = 1;
};

enum class LessonId : std::uint8_t { kHelloPugo = 1 };

struct LessonDefinition {
  LessonId id = LessonId::kHelloPugo;
  std::string_view code;  // stable lesson code, e.g. "L01"
  ProjectDocument scenario;
  std::vector<Objective> objectives;
};

[[nodiscard]] LessonDefinition GetLessonDefinition(LessonId lesson_id);

class LessonProgress {
 public:
  explicit LessonProgress(std::vector<Objective> objectives);

  // Folds committed events into objective progress; returns true when this
  // call completed the lesson (once).
  bool Observe(std::span<const Event> events);

  [[nodiscard]] bool Complete() const noexcept;
  [[nodiscard]] std::uint32_t Progress(std::size_t objective) const noexcept;
  [[nodiscard]] std::size_t ObjectiveCount() const noexcept {
    return objectives_.size();
  }

 private:
  std::vector<Objective> objectives_;
  std::vector<std::uint32_t> counts_;
  bool announced_ = false;
};

}  // namespace pugo::core

#endif  // PUGO_CORE_LESSON_HPP
