#ifndef PUGO_CORE_CODEC_HPP
#define PUGO_CORE_CODEC_HPP

// Canonical byte codec (PE §3.4): explicit little-endian field encoding, never
// raw memory. Doubles travel as their IEEE-754 bit pattern so a checkpoint
// round-trips exactly. The reader is bounded and fails closed: the first
// malformed or truncated field latches `Failed()` and every later read returns
// a zero value, so callers check once at the end of a decode.
//
// See also: docs/reference/core.md (Canonical bytes)

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace pugo::core {

class ByteWriter {
 public:
  void U8(std::uint8_t value);
  void U16(std::uint16_t value);
  void U32(std::uint32_t value);
  void U64(std::uint64_t value);
  void I32(std::int32_t value);
  void I64(std::int64_t value);
  void F64(double value);
  void Boolean(bool value);
  // Length-prefixed (u32) UTF-8 text; the writer trusts its caller.
  void Text(std::string_view value);

  [[nodiscard]] const std::vector<std::uint8_t>& Bytes() const noexcept {
    return bytes_;
  }
  [[nodiscard]] std::vector<std::uint8_t> Take() noexcept {
    return std::move(bytes_);
  }

 private:
  std::vector<std::uint8_t> bytes_;
};

class ByteReader {
 public:
  explicit ByteReader(std::span<const std::uint8_t> bytes) noexcept
      : bytes_(bytes) {}

  std::uint8_t U8() noexcept;
  std::uint16_t U16() noexcept;
  std::uint32_t U32() noexcept;
  std::uint64_t U64() noexcept;
  std::int32_t I32() noexcept;
  std::int64_t I64() noexcept;
  // Rejects NaN and infinities: canonical state never holds them.
  double F64() noexcept;
  // Rejects any byte other than 0 or 1.
  bool Boolean() noexcept;
  // Rejects lengths above `max_bytes` before reading the payload.
  std::string Text(std::size_t max_bytes);
  // A u32 element count; above `limit` it fails and returns 0.
  std::size_t Count(std::size_t limit) noexcept;

  [[nodiscard]] bool Failed() const noexcept { return failed_; }
  // True when every byte was consumed and no read failed.
  [[nodiscard]] bool Finished() const noexcept {
    return !failed_ && offset_ == bytes_.size();
  }
  void Fail() noexcept { failed_ = true; }

 private:
  std::uint64_t LittleEndian(std::size_t width) noexcept;

  std::span<const std::uint8_t> bytes_;
  std::size_t offset_ = 0;
  bool failed_ = false;
};

}  // namespace pugo::core

#endif  // PUGO_CORE_CODEC_HPP
