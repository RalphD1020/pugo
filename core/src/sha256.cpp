#include "pugo/core/sha256.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace pugo::core {
namespace {

constexpr std::array<std::uint32_t, 64> kRound = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1,
    0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
    0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786,
    0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
    0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
    0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
    0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a,
    0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

constexpr std::array<std::uint32_t, 8> kInitial = {
    0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
    0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
};

constexpr std::size_t kBlock = 64;
// A tail that cannot fit the 0x80 marker plus the 8-byte length spills into a
// second block.
constexpr std::size_t kLastBlockPayload = kBlock - 1 - 8;

using State = std::array<std::uint32_t, 8>;

std::uint32_t LoadBe32(std::span<const std::uint8_t, 4> bytes) noexcept {
  return (std::uint32_t{bytes[0]} << 24U) | (std::uint32_t{bytes[1]} << 16U) |
         (std::uint32_t{bytes[2]} << 8U) | std::uint32_t{bytes[3]};
}

void Compress(State& state,
              std::span<const std::uint8_t, kBlock> block) noexcept {
  std::array<std::uint32_t, 64> schedule{};
  for (std::size_t i = 0; i < 16; ++i) {
    schedule[i] = LoadBe32(block.subspan(4 * i).first<4>());
  }
  for (std::size_t i = 16; i < 64; ++i) {
    const std::uint32_t sigma0 = std::rotr(schedule[i - 15], 7) ^
                                 std::rotr(schedule[i - 15], 18) ^
                                 (schedule[i - 15] >> 3U);
    const std::uint32_t sigma1 = std::rotr(schedule[i - 2], 17) ^
                                 std::rotr(schedule[i - 2], 19) ^
                                 (schedule[i - 2] >> 10U);
    schedule[i] = schedule[i - 16] + sigma0 + schedule[i - 7] + sigma1;
  }
  State work = state;
  for (std::size_t i = 0; i < 64; ++i) {
    const std::uint32_t sum1 =
        std::rotr(work[4], 6) ^ std::rotr(work[4], 11) ^ std::rotr(work[4], 25);
    const std::uint32_t choice = (work[4] & work[5]) ^ (~work[4] & work[6]);
    const std::uint32_t temp1 =
        work[7] + sum1 + choice + kRound[i] + schedule[i];
    const std::uint32_t sum0 =
        std::rotr(work[0], 2) ^ std::rotr(work[0], 13) ^ std::rotr(work[0], 22);
    const std::uint32_t majority =
        (work[0] & work[1]) ^ (work[0] & work[2]) ^ (work[1] & work[2]);
    work = {
        temp1 + sum0 + majority, work[0], work[1], work[2],
        work[3] + temp1,         work[4], work[5], work[6],
    };
  }
  for (std::size_t i = 0; i < 8; ++i) {
    state[i] += work[i];
  }
}

}  // namespace

Sha256Digest Sha256(std::span<const std::uint8_t> bytes) noexcept {
  State state = kInitial;
  const std::size_t full_blocks = bytes.size() / kBlock;
  for (std::size_t index = 0; index < full_blocks; ++index) {
    Compress(state, bytes.subspan(index * kBlock).first<kBlock>());
  }

  const std::span<const std::uint8_t> rest =
      bytes.subspan(full_blocks * kBlock);
  std::array<std::uint8_t, 2 * kBlock> tail{};
  std::ranges::copy(rest, tail.begin());
  tail[rest.size()] = 0x80;
  const std::size_t tail_size =
      rest.size() <= kLastBlockPayload ? kBlock : 2 * kBlock;
  const std::uint64_t bit_length =
      static_cast<std::uint64_t>(bytes.size()) * 8U;
  for (std::size_t i = 0; i < 8; ++i) {
    tail[tail_size - 1 - i] = static_cast<std::uint8_t>(bit_length >> (8U * i));
  }
  for (std::size_t offset = 0; offset < tail_size; offset += kBlock) {
    Compress(
        state,
        std::span<const std::uint8_t>(tail).subspan(offset).first<kBlock>());
  }

  Sha256Digest digest{};
  for (std::size_t word = 0; word < state.size(); ++word) {
    for (std::size_t byte = 0; byte < 4; ++byte) {
      digest[(4 * word) + byte] =
          static_cast<std::uint8_t>(state[word] >> (24U - (8U * byte)));
    }
  }
  return digest;
}

std::string ToHex(const Sha256Digest& digest) {
  constexpr std::string_view kDigits = "0123456789abcdef";
  std::string hex;
  hex.reserve(2 * digest.size());
  for (const std::uint8_t byte : digest) {
    hex.push_back(kDigits[byte >> 4U]);
    hex.push_back(kDigits[byte & 0x0FU]);
  }
  return hex;
}

}  // namespace pugo::core
