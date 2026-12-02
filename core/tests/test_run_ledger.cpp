// Active-run time accounting: exact integer intervals, pause freezes,
// backward clocks never advance (RUN-ACTIVE-01).
//
// See also: core/include/pugo/core/run_ledger.hpp

#include <array>
#include <cstdint>

#include "harness.hpp"
#include "pugo/core/codec.hpp"
#include "pugo/core/run_ledger.hpp"
#include "suites.hpp"

namespace {

using pugo::core::RunLedger;
using pugo::test::Case;
using pugo::test::Context;

constexpr std::int64_t kSecond = 1'000'000;

void ActiveTimeAccruesOnlyWhileRunning(Context& ctx) {
  RunLedger ledger(60);
  ctx.Check(!ledger.Active() && ledger.TargetTick(5 * kSecond) == 0,
            "never started");
  ledger.Start(10 * kSecond);
  ctx.Check(ledger.TargetTick(12 * kSecond) == 120, "two seconds at 60 Hz");
  ledger.Pause(12 * kSecond);
  ctx.Check(ledger.TargetTick(100 * kSecond) == 120,
            "paused time never counts");
  ledger.Resume(200 * kSecond);
  ledger.Resume(300 * kSecond);  // already active: no effect
  ctx.Check(ledger.TargetTick(201 * kSecond) == 180, "resumes the same run");
  ctx.Check(ledger.TargetTick(150 * kSecond) == 120,
            "a backward clock adds nothing");
}

void FractionsAreKeptAcrossPauses(Context& ctx) {
  RunLedger ledger(60);
  ledger.Start(0);
  // Thirty active intervals of 25 ms: 0.75 s = 45 ticks. Rounding each interval
  // to whole ticks would give 30.
  std::int64_t now = 0;
  for (int index = 0; index < 30; ++index) {
    now += 25'000;
    ledger.Pause(now);
    ledger.Resume(now + kSecond);
    now += kSecond;
  }
  ctx.Check(ledger.ActiveMicros(now) == 750'000, "exact banked microseconds");
  ctx.Check(ledger.TargetTick(now) == 45,
            "floor(f T) without per-pause rounding");
  ctx.Check(ledger.TargetTick(now + (30LL * 24 * 3600 * kSecond)) ==
                45 + (60ULL * 30 * 24 * 3600),
            "a month while closed, no overflow");
}

void LedgerRoundTrips(Context& ctx) {
  RunLedger ledger(60);
  ledger.Start(5 * kSecond);
  pugo::core::ByteWriter writer;
  ledger.Write(writer);
  RunLedger copy(60);
  pugo::core::ByteReader reader(writer.Bytes());
  ctx.Check(copy.Read(reader) && copy.Active(), "restored");
  ctx.Check(copy.TargetTick(6 * kSecond) == 60, "same accounting");
  const std::array<std::uint8_t, 2> short_bytes = {1, 0};
  pugo::core::ByteReader truncated(short_bytes);
  ctx.Check(!copy.Read(truncated) && copy.Active(),
            "a truncated ledger changes nothing");
}

constexpr std::array<Case, 3> kCases = {
    {
        {
            .name = "active_time_accrues_only_while_running",
            .run = ActiveTimeAccruesOnlyWhileRunning,
        },
        {.name = "fractions_are_kept_across_pauses",
         .run = FractionsAreKeptAcrossPauses},
        {.name = "ledger_round_trips", .run = LedgerRoundTrips},
    },
};

}  // namespace

void pugo::tests::RunRunLedger(pugo::test::Totals& totals) {
  pugo::test::RunSuite("RunLedger", kCases, totals);
}
