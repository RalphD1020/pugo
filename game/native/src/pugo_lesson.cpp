#include "pugo_lesson.hpp"

#include <cstddef>
#include <cstdint>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <string_view>
#include <utility>
#include <vector>

#include "convert.hpp"
#include "pugo/core/lesson.hpp"
#include "pugo/core/project.hpp"
#include "pugo/core/session.hpp"

namespace pugo::native {
namespace {

constexpr int64_t kEventStride = 5;  // [tick, kind, part, value, origin]

}  // namespace

bool PugoLesson::load(int64_t lesson_id) {
  if (lesson_id != static_cast<int64_t>(core::LessonId::kHelloPugo)) {
    return false;
  }
  core::LessonDefinition definition =
      core::GetLessonDefinition(core::LessonId::kHelloPugo);
  core::LessonProgress progress(definition.objectives);
  loaded_.emplace(Loaded{.definition = std::move(definition),
                         .progress = std::move(progress)});
  return true;
}

godot::String PugoLesson::code() const {
  if (!loaded_.has_value()) {
    return {};
  }
  const std::string_view code = loaded_->definition.code;
  return godot::String::utf8(code.data(), static_cast<int64_t>(code.size()));
}

godot::PackedByteArray PugoLesson::scenario() const {
  return loaded_.has_value()
             ? to_packed(core::Encode(loaded_->definition.scenario))
             : godot::PackedByteArray();
}

int64_t PugoLesson::objective_count() const {
  return loaded_.has_value()
             ? static_cast<int64_t>(loaded_->definition.objectives.size())
             : 0;
}

godot::Dictionary PugoLesson::objective(int64_t index) const {
  godot::Dictionary out;
  if (!loaded_.has_value() || index < 0 || index >= objective_count()) {
    return out;
  }
  const core::Objective& objective =
      loaded_->definition.objectives[static_cast<std::size_t>(index)];
  out["kind"] = static_cast<int64_t>(objective.kind);
  out["part"] = objective.part;
  out["required"] = objective.required;
  out["progress"] = loaded_->progress.Progress(static_cast<std::size_t>(index));
  return out;
}

bool PugoLesson::observe(const godot::PackedInt64Array& events) {
  if (!loaded_.has_value()) {
    return false;
  }
  std::vector<core::Event> decoded;
  for (int64_t base = 0; base + kEventStride <= events.size();
       base += kEventStride) {
    decoded.push_back(core::Event{
        .tick = static_cast<std::uint64_t>(events[base]),
        .kind = static_cast<core::EventKind>(events[base + 1]),
        .part = static_cast<core::EntityId>(events[base + 2]),
        .value = static_cast<std::uint64_t>(events[base + 3]),
        .origin = events[base + 4] == 0 ? core::Origin::kManual
                                        : core::Origin::kMachine,
    });
  }
  return loaded_->progress.Observe(decoded);
}

bool PugoLesson::is_complete() const {
  return loaded_.has_value() && loaded_->progress.Complete();
}

void PugoLesson::_bind_methods() {
  using godot::ClassDB;
  using godot::D_METHOD;
  ClassDB::bind_method(D_METHOD("load", "lesson_id"), &PugoLesson::load);
  ClassDB::bind_method(D_METHOD("code"), &PugoLesson::code);
  ClassDB::bind_method(D_METHOD("scenario"), &PugoLesson::scenario);
  ClassDB::bind_method(D_METHOD("objective_count"),
                       &PugoLesson::objective_count);
  ClassDB::bind_method(D_METHOD("objective", "index"), &PugoLesson::objective);
  ClassDB::bind_method(D_METHOD("observe", "events"), &PugoLesson::observe);
  ClassDB::bind_method(D_METHOD("is_complete"), &PugoLesson::is_complete);
}

}  // namespace pugo::native
