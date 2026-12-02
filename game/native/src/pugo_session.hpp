#ifndef PUGO_NATIVE_PUGO_SESSION_HPP
#define PUGO_NATIVE_PUGO_SESSION_HPP

// PugoSession: one running Project for GDScript. State crosses the boundary
// in batched packed arrays (one call per frame per stream), never per-part
// property calls:
//   bodies()       PackedFloat64Array [id, role, x, y, cos, sin] × n (meters)
//   parts()        PackedInt64Array   [id, kind, value, manual, machine,
//   pending, source, status] × n spills()       PackedFloat64Array [egg, x, y,
//   cos, sin, remaining_ticks] × n drain_events() PackedInt64Array   [tick,
//   kind, part, value, origin] × n stats()        PackedInt64Array   [releases,
//   journeys, fractures, harvested_uj, delivered_uj, recovery_ticks]
//
// See also: core/include/pugo/core/session.hpp, game/src/domain/run_model.gd

#include <cstdint>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_float64_array.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <optional>

#include "pugo/core/session.hpp"

namespace pugo::native {

class PugoSession : public godot::RefCounted {
  GDCLASS(PugoSession, godot::RefCounted)

 public:
  bool start(const godot::PackedByteArray& project);
  [[nodiscard]] bool is_running() const;
  int64_t submit(int64_t part, int64_t port);
  void step(int64_t ticks);
  [[nodiscard]] int64_t tick() const;
  [[nodiscard]] godot::PackedFloat64Array bodies() const;
  [[nodiscard]] godot::PackedInt64Array parts() const;
  [[nodiscard]] godot::PackedFloat64Array spills() const;
  godot::PackedInt64Array drain_events();
  [[nodiscard]] godot::PackedInt64Array stats() const;
  // The run's Eggbucks ledger: [balance, earned, spent, refunded].
  [[nodiscard]] godot::PackedInt64Array economy() const;
  // Per-Device statistics, stride 5: [device, manual outcomes, automatic
  // outcomes, manual Eggbucks, automatic Eggbucks] in document order.
  [[nodiscard]] godot::PackedInt64Array device_stats() const;
  [[nodiscard]] godot::PackedByteArray checkpoint() const;
  bool restore(const godot::PackedByteArray& bytes);
  // Continues another session's run after a paused construction edit.
  int64_t adopt(const godot::Ref<PugoSession>& previous);
  [[nodiscard]] godot::String digest() const;

 protected:
  static void _bind_methods();

 private:
  std::optional<core::Session> session_;
};

}  // namespace pugo::native

#endif  // PUGO_NATIVE_PUGO_SESSION_HPP
