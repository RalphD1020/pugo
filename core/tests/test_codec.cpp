// Canonical byte codec: exact round trips, fail-closed bounded reads.
//
// See also: core/include/pugo/core/codec.hpp

#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "harness.hpp"
#include "pugo/core/codec.hpp"
#include "suites.hpp"

namespace {

using pugo::core::ByteReader;
using pugo::core::ByteWriter;
using pugo::test::Case;
using pugo::test::Context;

void RoundTripEveryField(Context& ctx) {
  ByteWriter writer;
  writer.U8(0xAB);
  writer.U16(0xBEEF);
  writer.U32(0xDEADBEEFU);
  writer.U64(0x0123456789ABCDEFULL);
  writer.I32(-7);
  writer.I64(std::numeric_limits<std::int64_t>::min());
  writer.F64(-0.1);
  writer.Boolean(true);
  writer.Boolean(false);
  writer.Text("Pugo");
  const std::vector<std::uint8_t> bytes = writer.Take();
  ctx.Check(bytes.size() == 1 + 2 + 4 + 8 + 4 + 8 + 8 + 1 + 1 + 4 + 4,
            "exact encoded size");
  ctx.Check(bytes[1] == 0xEF && bytes[2] == 0xBE, "u16 is little-endian");

  ByteReader reader(bytes);
  ctx.Check(reader.U8() == 0xAB, "u8");
  ctx.Check(reader.U16() == 0xBEEF, "u16");
  ctx.Check(reader.U32() == 0xDEADBEEFU, "u32");
  ctx.Check(reader.U64() == 0x0123456789ABCDEFULL, "u64");
  ctx.Check(reader.I32() == -7, "i32");
  ctx.Check(reader.I64() == std::numeric_limits<std::int64_t>::min(), "i64");
  ctx.Check(reader.F64() == -0.1, "f64 bit-exact");
  ctx.Check(reader.Boolean(), "true");
  ctx.Check(!reader.Boolean(), "false");
  ctx.Check(reader.Text(16) == "Pugo", "text");
  ctx.Check(reader.Finished(), "every byte consumed");
}

void TruncatedReadLatchesFailure(Context& ctx) {
  const std::array<std::uint8_t, 3> bytes = {1, 2, 3};
  ByteReader reader(bytes);
  ctx.Check(reader.U32() == 0, "short read returns zero");
  ctx.Check(reader.Failed(), "short read fails");
  ctx.Check(reader.U8() == 0, "reads after a failure return zero");
  ctx.Check(!reader.Finished(), "a failed reader is never finished");
}

void TrailingBytesAreNotFinished(Context& ctx) {
  const std::array<std::uint8_t, 2> bytes = {1, 2};
  ByteReader reader(bytes);
  ctx.Check(reader.U8() == 1, "first byte");
  ctx.Check(!reader.Failed() && !reader.Finished(), "unconsumed byte remains");
  reader.Fail();
  ctx.Check(reader.Failed(), "explicit fail latches");
}

void RejectsNonFiniteDoubles(Context& ctx) {
  for (const double value : {std::numeric_limits<double>::quiet_NaN(),
                             std::numeric_limits<double>::infinity()}) {
    ByteWriter writer;
    writer.F64(value);
    ByteReader reader(writer.Bytes());
    ctx.Check(reader.F64() == 0.0 && reader.Failed(),
              "non-finite double rejected");
  }
}

void RejectsNonCanonicalBoolean(Context& ctx) {
  const std::array<std::uint8_t, 1> bytes = {2};
  ByteReader reader(bytes);
  ctx.Check(!reader.Boolean(), "2 is not true");
  ctx.Check(reader.Failed(), "2 is rejected");
}

void BoundsTextBeforeReading(Context& ctx) {
  ByteWriter oversized;
  oversized.Text("abcdef");
  ByteReader too_long(oversized.Bytes());
  ctx.Check(too_long.Text(5).empty() && too_long.Failed(),
            "length above the bound rejected");

  ByteWriter truncated;
  truncated.U32(10);
  truncated.U8('a');
  ByteReader short_payload(truncated.Bytes());
  ctx.Check(short_payload.Text(64).empty() && short_payload.Failed(),
            "declared length beyond the payload rejected");
}

constexpr std::array<Case, 6> kCases = {
    {
        {.name = "round_trip_every_field", .run = RoundTripEveryField},
        {.name = "truncated_read_latches_failure",
         .run = TruncatedReadLatchesFailure},
        {.name = "trailing_bytes_are_not_finished",
         .run = TrailingBytesAreNotFinished},
        {.name = "rejects_non_finite_doubles", .run = RejectsNonFiniteDoubles},
        {.name = "rejects_non_canonical_boolean",
         .run = RejectsNonCanonicalBoolean},
        {.name = "bounds_text_before_reading", .run = BoundsTextBeforeReading},
    },
};

}  // namespace

void pugo::tests::RunCodec(pugo::test::Totals& totals) {
  pugo::test::RunSuite("Codec", kCases, totals);
}
