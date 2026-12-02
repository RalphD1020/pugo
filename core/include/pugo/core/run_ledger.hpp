#ifndef PUGO_CORE_RUN_LEDGER_HPP
#define PUGO_CORE_RUN_LEDGER_HPP

// Active-run time accounting (spec RUN-001). A run accrues eligible
// time only while active; the eligible target tick is floor(f * T_active) in
// exact integer microseconds, so frequent pause/resume never gains or loses
// time. Times come from the shell (monotonic while open, a provisional wall
// estimate across closures); a clock that moves backward never advances the
// run. The kernel itself never reads a clock.
//
// See also: docs/reference/core.md (Runs), game/src/domain/active_run.gd

#include <cstdint>

#include "pugo/core/codec.hpp"

namespace pugo::core {

class RunLedger {
 public:
  explicit RunLedger(std::uint32_t tick_rate) noexcept
      : tick_rate_(tick_rate) {}

  // Starts a new run active at `now` (tick 0).
  void Start(std::int64_t now_micros) noexcept;
  void Pause(std::int64_t now_micros) noexcept;
  void Resume(std::int64_t now_micros) noexcept;

  [[nodiscard]] bool Active() const noexcept { return active_; }
  // Eligible active duration up to `now` (microseconds).
  [[nodiscard]] std::uint64_t ActiveMicros(
      std::int64_t now_micros) const noexcept;
  // floor(tick_rate * T_active).
  [[nodiscard]] std::uint64_t TargetTick(
      std::int64_t now_micros) const noexcept;

  void Write(ByteWriter& writer) const;
  // Bounded decode; false leaves the ledger unchanged.
  bool Read(ByteReader& reader);

 private:
  std::uint32_t tick_rate_;
  bool active_ = false;
  std::uint64_t banked_micros_ = 0;  // closed active intervals
  std::int64_t since_micros_ = 0;    // start of the open interval
};

}  // namespace pugo::core

#endif  // PUGO_CORE_RUN_LEDGER_HPP
