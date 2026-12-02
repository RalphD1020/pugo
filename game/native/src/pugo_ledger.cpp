#include "pugo_ledger.hpp"

#include <cstdint>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <vector>

#include "convert.hpp"
#include "pugo/core/codec.hpp"

namespace pugo::native {

void PugoLedger::start(int64_t now_micros) { ledger_.Start(now_micros); }

void PugoLedger::pause(int64_t now_micros) { ledger_.Pause(now_micros); }

void PugoLedger::resume(int64_t now_micros) { ledger_.Resume(now_micros); }

bool PugoLedger::is_active() const { return ledger_.Active(); }

int64_t PugoLedger::target_tick(int64_t now_micros) const {
  return static_cast<int64_t>(ledger_.TargetTick(now_micros));
}

godot::PackedByteArray PugoLedger::to_bytes() const {
  core::ByteWriter writer;
  ledger_.Write(writer);
  return to_packed(writer.Bytes());
}

bool PugoLedger::load_bytes(const godot::PackedByteArray& bytes) {
  const std::vector<std::uint8_t> raw = native::to_bytes(bytes);
  core::ByteReader reader(raw);
  return ledger_.Read(reader);
}

void PugoLedger::_bind_methods() {
  using godot::ClassDB;
  using godot::D_METHOD;
  ClassDB::bind_method(D_METHOD("start", "now_micros"), &PugoLedger::start);
  ClassDB::bind_method(D_METHOD("pause", "now_micros"), &PugoLedger::pause);
  ClassDB::bind_method(D_METHOD("resume", "now_micros"), &PugoLedger::resume);
  ClassDB::bind_method(D_METHOD("is_active"), &PugoLedger::is_active);
  ClassDB::bind_method(D_METHOD("target_tick", "now_micros"),
                       &PugoLedger::target_tick);
  ClassDB::bind_method(D_METHOD("to_bytes"), &PugoLedger::to_bytes);
  ClassDB::bind_method(D_METHOD("load_bytes", "bytes"),
                       &PugoLedger::load_bytes);
}

}  // namespace pugo::native
