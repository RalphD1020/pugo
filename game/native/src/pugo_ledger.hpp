#ifndef PUGO_NATIVE_PUGO_LEDGER_HPP
#define PUGO_NATIVE_PUGO_LEDGER_HPP

// PugoLedger: the active run's time accounting (core::RunLedger). GDScript
// passes microsecond timestamps; the ledger answers the eligible target tick.
//
// See also: core/include/pugo/core/run_ledger.hpp,
// game/src/domain/active_run.gd

#include <cstdint>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>

#include "pugo/core/run_ledger.hpp"
#include "pugo/core/world.hpp"

namespace pugo::native {

class PugoLedger : public godot::RefCounted {
  GDCLASS(PugoLedger, godot::RefCounted)

 public:
  void start(int64_t now_micros);
  void pause(int64_t now_micros);
  void resume(int64_t now_micros);
  [[nodiscard]] bool is_active() const;
  [[nodiscard]] int64_t target_tick(int64_t now_micros) const;
  [[nodiscard]] godot::PackedByteArray to_bytes() const;
  bool load_bytes(const godot::PackedByteArray& bytes);

 protected:
  static void _bind_methods();

 private:
  core::RunLedger ledger_{static_cast<std::uint32_t>(core::kTickRate)};
};

}  // namespace pugo::native

#endif  // PUGO_NATIVE_PUGO_LEDGER_HPP
