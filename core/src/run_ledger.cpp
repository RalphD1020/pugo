#include "pugo/core/run_ledger.hpp"

#include <cstdint>

#include "pugo/core/codec.hpp"

namespace pugo::core {
namespace {

constexpr std::uint64_t kMicrosPerSecond = 1'000'000;

}  // namespace

void RunLedger::Start(std::int64_t now_micros) noexcept {
  active_ = true;
  banked_micros_ = 0;
  since_micros_ = now_micros;
}

void RunLedger::Pause(std::int64_t now_micros) noexcept {
  banked_micros_ = ActiveMicros(now_micros);
  active_ = false;
}

void RunLedger::Resume(std::int64_t now_micros) noexcept {
  if (!active_) {
    active_ = true;
    since_micros_ = now_micros;
  }
}

std::uint64_t RunLedger::ActiveMicros(std::int64_t now_micros) const noexcept {
  // A clock that moved backward contributes nothing.
  const bool advanced = active_ && now_micros > since_micros_;
  return banked_micros_ +
         (advanced ? static_cast<std::uint64_t>(now_micros - since_micros_)
                   : 0);
}

std::uint64_t RunLedger::TargetTick(std::int64_t now_micros) const noexcept {
  // Split to avoid overflow: whole seconds, then the sub-second remainder.
  const std::uint64_t micros = ActiveMicros(now_micros);
  return ((micros / kMicrosPerSecond) * tick_rate_) +
         ((micros % kMicrosPerSecond) * tick_rate_ / kMicrosPerSecond);
}

void RunLedger::Write(ByteWriter& writer) const {
  writer.Boolean(active_);
  writer.U64(banked_micros_);
  writer.I64(since_micros_);
}

bool RunLedger::Read(ByteReader& reader) {
  const bool active = reader.Boolean();
  const std::uint64_t banked = reader.U64();
  const std::int64_t since = reader.I64();
  if (reader.Failed()) {
    return false;
  }
  active_ = active;
  banked_micros_ = banked;
  since_micros_ = since;
  return true;
}

}  // namespace pugo::core
