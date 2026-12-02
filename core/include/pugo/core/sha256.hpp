#ifndef PUGO_CORE_SHA256_HPP
#define PUGO_CORE_SHA256_HPP

// SHA-256 (FIPS 180-4) over canonical bytes: the identity hash for physical,
// project and fixture digests. Pure, allocation-free, identical on every
// target (DET-001).
//
// See also: docs/reference/core.md

#include <array>
#include <cstdint>
#include <span>
#include <string>

namespace pugo::core {

using Sha256Digest = std::array<std::uint8_t, 32>;

[[nodiscard]] Sha256Digest Sha256(std::span<const std::uint8_t> bytes) noexcept;

// Lowercase hexadecimal, 64 characters.
[[nodiscard]] std::string ToHex(const Sha256Digest& digest);

}  // namespace pugo::core

#endif  // PUGO_CORE_SHA256_HPP
