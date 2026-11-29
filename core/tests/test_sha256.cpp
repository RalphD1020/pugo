// SHA-256 against independent expectations: the NIST FIPS 180 examples and
// digests produced by a separate implementation (OpenSSL via Node `crypto`)
// when the fixtures were authored.
//
// See also: docs/reference/core.md

#include "fixtures.hpp"
#include "harness.hpp"
#include "pugo/core/sha256.hpp"
#include "suites.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace {

using pugo::core::sha256;
using pugo::core::to_hex;
using pugo::test::Case;
using pugo::test::Context;

void nist_examples(Context &ctx) {
  ctx.check_equal(to_hex(sha256(pugo::fixtures::ascii(""))),
                  "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
                  "empty input");
  ctx.check_equal(to_hex(sha256(pugo::fixtures::ascii("abc"))),
                  "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
                  "one block (abc)");
  ctx.check_equal(to_hex(sha256(pugo::fixtures::ascii(
                      "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"))),
                  "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
                  "448-bit message spills padding into a second block");
  ctx.check_equal(
      to_hex(sha256(pugo::fixtures::ascii(
          "abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmnoijklmnopjklmno"
          "pqklmnopqrlmnopqrsmnopqrstnopqrstu"))),
      "cf5b16a778af8380036ce59e7b0492370b249b11e8f07a51afac45037afee9d1",
      "896-bit message (full block then tail)");
}

void million_a(Context &ctx) {
  const std::vector<std::uint8_t> input(1'000'000, std::uint8_t{'a'});
  ctx.check_equal(to_hex(sha256(input)),
                  "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0",
                  "one million 'a' (many full blocks)");
}

// Every message length 0..129 covers every tail size on both sides of the
// 55/56-byte padding boundary and across three block counts.
void every_length_0_to_129(Context &ctx) {
  std::vector<std::uint8_t> concatenated;
  for (std::size_t length = 0; length <= 129; ++length) {
    const std::vector<std::uint8_t> input(length, std::uint8_t{'x'});
    const auto digest = sha256(input);
    concatenated.insert(concatenated.end(), digest.begin(), digest.end());
  }
  ctx.check_equal(to_hex(sha256(concatenated)),
                  "6d0989028287a2bd990515b95658bb810cf688b69517dfc49e4b3778e0b6d923",
                  "digest of the digests of lengths 0..129");
}

void every_byte_value(Context &ctx) {
  ctx.check_equal(to_hex(sha256(pugo::fixtures::bytes_0_to_255())),
                  "40aff2e9d2d8922e47afd4648e6967497158785fbd1da870e7110266bf944880",
                  "bytes 0x00..0xff");
}

void hex_is_lowercase_and_complete(Context &ctx) {
  pugo::core::Sha256Digest digest{};
  digest[0] = 0xAB;
  digest[31] = 0x0F;
  const std::string hex = to_hex(digest);
  ctx.check(hex.size() == 64, "64 hex characters");
  if (hex.size() != 64) {
    return;
  }
  ctx.check_equal(hex.substr(0, 2), "ab", "high byte first, lowercase");
  ctx.check_equal(hex.substr(62, 2), "0f", "leading zero nibble kept");
}

void distinct_inputs_differ(Context &ctx) {
  ctx.check(sha256(pugo::fixtures::ascii("abc")) != sha256(pugo::fixtures::ascii("abd")),
            "a one-byte change changes the digest");
}

constexpr std::array kCases{
    Case{.name = "nist_examples", .run = nist_examples},
    Case{.name = "million_a", .run = million_a},
    Case{.name = "every_length_0_to_129", .run = every_length_0_to_129},
    Case{.name = "every_byte_value", .run = every_byte_value},
    Case{.name = "hex_is_lowercase_and_complete", .run = hex_is_lowercase_and_complete},
    Case{.name = "distinct_inputs_differ", .run = distinct_inputs_differ},
};

} // namespace

namespace pugo::tests {
void run_sha256(pugo::test::Totals &totals) { pugo::test::run_suite("SHA256", kCases, totals); }
} // namespace pugo::tests
