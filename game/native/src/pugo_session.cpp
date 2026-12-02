#include "pugo_session.hpp"

#include <cstdint>
#include <godot_cpp/classes/ref.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_float64_array.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <string>

#include "convert.hpp"
#include "pugo/core/catalog.hpp"
#include "pugo/core/project.hpp"
#include "pugo/core/session.hpp"
#include "pugo/core/sha256.hpp"

namespace pugo::native {
namespace {

// Bounds one call so a stalled frame never requests an unbounded catch-up.
constexpr int64_t kMaxTicksPerCall = 600;

}  // namespace

bool PugoSession::start(const godot::PackedByteArray& project) {
  const core::DecodeResult decoded = core::Decode(to_bytes(project));
  session_.reset();
  if (decoded.reason != core::Reason::kOk) {
    return false;
  }
  session_ = core::Session::Create(decoded.document);
  return session_.has_value();
}

bool PugoSession::is_running() const { return session_.has_value(); }

int64_t PugoSession::submit(int64_t part, int64_t port) {
  if (!session_.has_value() || port < 0 ||
      port > static_cast<int64_t>(core::Port::kHarvest)) {
    return static_cast<int64_t>(core::Admission::kNotManual);
  }
  return static_cast<int64_t>(session_->Submit({
      .part = static_cast<core::EntityId>(part),
      .port = static_cast<core::Port>(port),
  }));
}

void PugoSession::step(int64_t ticks) {
  if (session_.has_value() && ticks > 0) {
    session_->Step(static_cast<std::uint32_t>(
        ticks < kMaxTicksPerCall ? ticks : kMaxTicksPerCall));
  }
}

int64_t PugoSession::tick() const {
  return session_.has_value() ? static_cast<int64_t>(session_->Tick()) : 0;
}

godot::PackedFloat64Array PugoSession::bodies() const {
  godot::PackedFloat64Array out;
  if (!session_.has_value()) {
    return out;
  }
  for (const core::BodyView& body : session_->GetSnapshot().bodies) {
    out.append(body.id);
    out.append(static_cast<double>(body.role));
    out.append(body.pose.p.x);
    out.append(body.pose.p.y);
    out.append(body.pose.q.c);
    out.append(body.pose.q.s);
  }
  return out;
}

godot::PackedInt64Array PugoSession::parts() const {
  godot::PackedInt64Array out;
  if (!session_.has_value()) {
    return out;
  }
  for (const core::PartView& part : session_->GetSnapshot().parts) {
    out.append(part.id);
    out.append(static_cast<int64_t>(part.kind));
    out.append(static_cast<int64_t>(part.value));
    out.append(static_cast<int64_t>(part.manual));
    out.append(static_cast<int64_t>(part.machine));
    out.append(part.pending);
    out.append(static_cast<int64_t>(part.source));
    out.append(part.status);
    out.append(static_cast<int64_t>(part.rearm));
    out.append(part.since_active == core::kNeverActive
                   ? -1
                   : static_cast<int64_t>(part.since_active));
    out.append(static_cast<int64_t>(part.zeroing));
    out.append(static_cast<int64_t>(part.lifetime));
  }
  return out;
}

godot::PackedFloat64Array PugoSession::spills() const {
  godot::PackedFloat64Array out;
  if (!session_.has_value()) {
    return out;
  }
  for (const core::SpillView& spill : session_->GetSnapshot().spills) {
    out.append(spill.egg);
    out.append(spill.pose.p.x);
    out.append(spill.pose.p.y);
    out.append(spill.pose.q.c);
    out.append(spill.pose.q.s);
    out.append(static_cast<double>(spill.remaining));
  }
  return out;
}

godot::PackedInt64Array PugoSession::drain_events() {
  godot::PackedInt64Array out;
  if (!session_.has_value()) {
    return out;
  }
  for (const core::Event& event : session_->DrainEvents()) {
    out.append(static_cast<int64_t>(event.tick));
    out.append(static_cast<int64_t>(event.kind));
    out.append(event.part);
    out.append(static_cast<int64_t>(event.value));
    out.append(static_cast<int64_t>(event.origin));
  }
  return out;
}

godot::PackedInt64Array PugoSession::economy() const {
  godot::PackedInt64Array out;
  if (!session_.has_value()) {
    return out;
  }
  const core::Economy ledger = session_->GetSnapshot().economy;
  for (const std::uint64_t value :
       {ledger.balance, ledger.earned, ledger.spent, ledger.refunded}) {
    out.append(static_cast<int64_t>(value));
  }
  return out;
}

godot::PackedInt64Array PugoSession::device_stats() const {
  godot::PackedInt64Array out;
  if (!session_.has_value()) {
    return out;
  }
  for (const core::DeviceStats& tally : session_->GetSnapshot().devices) {
    for (const std::uint64_t value : {
             static_cast<std::uint64_t>(tally.device),
             tally.manual_outcomes,
             tally.automatic_outcomes,
             tally.manual_eggbucks,
             tally.automatic_eggbucks,
         }) {
      out.append(static_cast<int64_t>(value));
    }
  }
  return out;
}

godot::PackedInt64Array PugoSession::stats() const {
  godot::PackedInt64Array out;
  if (!session_.has_value()) {
    return out;
  }
  const core::RunStats stats = session_->GetSnapshot().stats;
  for (const std::uint64_t value : {
           stats.releases,
           stats.journeys,
           stats.fractures,
           stats.harvested,
           stats.delivered,
           stats.recovery_ticks,
           stats.trapped,
       }) {
    out.append(static_cast<int64_t>(value));
  }
  return out;
}

godot::PackedByteArray PugoSession::checkpoint() const {
  return session_.has_value() ? to_packed(session_->Checkpoint())
                              : godot::PackedByteArray();
}

bool PugoSession::restore(const godot::PackedByteArray& bytes) {
  return session_.has_value() && session_->Restore(to_bytes(bytes));
}

int64_t PugoSession::adopt(const godot::Ref<PugoSession>& previous) {
  if (!session_.has_value() || previous.is_null() ||
      !previous->session_.has_value()) {
    return 0;
  }
  return static_cast<int64_t>(session_->Adopt(*previous->session_));
}

godot::String PugoSession::digest() const {
  if (!session_.has_value()) {
    return {};
  }
  const std::string hex = core::ToHex(session_->StateDigest());
  return {hex.c_str()};
}

void PugoSession::_bind_methods() {
  using godot::ClassDB;
  using godot::D_METHOD;
  ClassDB::bind_method(D_METHOD("start", "project"), &PugoSession::start);
  ClassDB::bind_method(D_METHOD("is_running"), &PugoSession::is_running);
  ClassDB::bind_method(D_METHOD("submit", "part", "port"),
                       &PugoSession::submit);
  ClassDB::bind_method(D_METHOD("step", "ticks"), &PugoSession::step);
  ClassDB::bind_method(D_METHOD("tick"), &PugoSession::tick);
  ClassDB::bind_method(D_METHOD("bodies"), &PugoSession::bodies);
  ClassDB::bind_method(D_METHOD("parts"), &PugoSession::parts);
  ClassDB::bind_method(D_METHOD("spills"), &PugoSession::spills);
  ClassDB::bind_method(D_METHOD("drain_events"), &PugoSession::drain_events);
  ClassDB::bind_method(D_METHOD("stats"), &PugoSession::stats);
  ClassDB::bind_method(D_METHOD("economy"), &PugoSession::economy);
  ClassDB::bind_method(D_METHOD("device_stats"), &PugoSession::device_stats);
  ClassDB::bind_method(D_METHOD("checkpoint"), &PugoSession::checkpoint);
  ClassDB::bind_method(D_METHOD("restore", "bytes"), &PugoSession::restore);
  ClassDB::bind_method(D_METHOD("digest"), &PugoSession::digest);
  ClassDB::bind_method(D_METHOD("adopt", "previous"), &PugoSession::adopt);
}

}  // namespace pugo::native
