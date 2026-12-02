// SHA-256 against independent expectations: the NIST FIPS 180 examples and
// digests produced by a separate implementation (OpenSSL via Node `crypto`)
// when the fixtures were authored.
//
// See also: docs/reference/core.md

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "fixtures.hpp"
#include "harness.hpp"
#include "pugo/core/sha256.hpp"
#include "suites.hpp"

namespace {

using pugo::core::Sha256;
using pugo::core::ToHex;
using pugo::test::Case;
using pugo::test::Context;

void NistExamples(Context& ctx) {
  ctx.CheckEqual(
      ToHex(Sha256(pugo::fixtures::Ascii(""))),
      "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
      "empty input");
  ctx.CheckEqual(
      ToHex(Sha256(pugo::fixtures::Ascii("abc"))),
      "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
      "one block (abc)");
  ctx.CheckEqual(
      ToHex(Sha256(pugo::fixtures::Ascii(
          "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"))),
      "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
      "448-bit message spills padding into a second block");
  ctx.CheckEqual(
      ToHex(
          Sha256(pugo::fixtures::Ascii("abcdefghbcdefghicdefghijdefghijkefghijk"
                                       "lfghijklmghijklmnhijklmnoijklmnopjklmno"
                                       "pqklmnopqrlmnopqrsmnopqrstnopqrstu"))),
      "cf5b16a778af8380036ce59e7b0492370b249b11e8f07a51afac45037afee9d1",
      "896-bit message (full block then tail)");
}

void MillionA(Context& ctx) {
  const std::vector<std::uint8_t> input(1'000'000, std::uint8_t{'a'});
  ctx.CheckEqual(
      ToHex(Sha256(input)),
      "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0",
      "one million 'a' (many full blocks)");
}

// Every message length 0..129 covers every tail size on both sides of the
// 55/56-byte padding boundary and across three block counts.
void EveryLength0To129(Context& ctx) {
  std::vector<std::uint8_t> concatenated;
  for (std::size_t length = 0; length <= 129; ++length) {
    const std::vector<std::uint8_t> input(length, std::uint8_t{'x'});
    const auto digest = Sha256(input);
    concatenated.insert(concatenated.end(), digest.begin(), digest.end());
  }
  ctx.CheckEqual(
      ToHex(Sha256(concatenated)),
      "6d0989028287a2bd990515b95658bb810cf688b69517dfc49e4b3778e0b6d923",
      "digest of the digests of lengths 0..129");
}

void EveryByteValue(Context& ctx) {
  ctx.CheckEqual(
      ToHex(Sha256(pugo::fixtures::Bytes0To255())),
      "40aff2e9d2d8922e47afd4648e6967497158785fbd1da870e7110266bf944880",
      "bytes 0x00..0xff");
}

void HexIsLowercaseAndComplete(Context& ctx) {
  pugo::core::Sha256Digest digest{};
  digest[0] = 0xAB;
  digest[31] = 0x0F;
  const std::string hex = ToHex(digest);
  ctx.Check(hex.size() == 64, "64 hex characters");
  if (hex.size() != 64) {
    return;
  }
  ctx.CheckEqual(hex.substr(0, 2), "ab", "high byte first, lowercase");
  ctx.CheckEqual(hex.substr(62, 2), "0f", "leading zero nibble kept");
}

void DistinctInputsDiffer(Context& ctx) {
  ctx.Check(Sha256(pugo::fixtures::Ascii("abc")) !=
                Sha256(pugo::fixtures::Ascii("abd")),
            "a one-byte change changes the digest");
}

constexpr std::array kCases{
    Case{.name = "nist_examples", .run = NistExamples},
    Case{.name = "million_a", .run = MillionA},
    Case{.name = "every_length_0_to_129", .run = EveryLength0To129},
    Case{.name = "every_byte_value", .run = EveryByteValue},
    Case{.name = "hex_is_lowercase_and_complete",
         .run = HexIsLowercaseAndComplete},
    Case{.name = "distinct_inputs_differ", .run = DistinctInputsDiffer},
};

}  // namespace

namespace pugo::tests {
void RunSha256(pugo::test::Totals& totals) {
  pugo::test::RunSuite("SHA256", kCases, totals);
}
}  // namespace pugo::tests
