#ifndef PUGO_NATIVE_PUGO_LESSON_HPP
#define PUGO_NATIVE_PUGO_LESSON_HPP

// PugoLesson: a lesson definition plus its progress. `observe` takes the
// packed events from PugoSession.drain_events(); objectives complete only from
// committed events.
//
// See also: core/include/pugo/core/lesson.hpp, game/src/domain/lesson_runner.gd

#include <cstdint>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <optional>

#include "pugo/core/lesson.hpp"

namespace pugo::native {

class PugoLesson : public godot::RefCounted {
  GDCLASS(PugoLesson, godot::RefCounted)

 public:
  bool load(int64_t lesson_id);
  [[nodiscard]] godot::String code() const;
  [[nodiscard]] godot::PackedByteArray scenario() const;
  [[nodiscard]] int64_t objective_count() const;
  // {kind, part, required, progress}
  [[nodiscard]] godot::Dictionary objective(int64_t index) const;
  bool observe(const godot::PackedInt64Array& events);
  [[nodiscard]] bool is_complete() const;

 protected:
  static void _bind_methods();

 private:
  // A loaded lesson and its progress exist together or not at all.
  struct Loaded {
    core::LessonDefinition definition;
    core::LessonProgress progress;
  };
  std::optional<Loaded> loaded_;
};

}  // namespace pugo::native

#endif  // PUGO_NATIVE_PUGO_LESSON_HPP
