#include "pugo/core/codec.hpp"

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace pugo::core {

void ByteWriter::U8(std::uint8_t value) { bytes_.push_back(value); }

void ByteWriter::U16(std::uint16_t value) {
  U8(static_cast<std::uint8_t>(value & 0xFFU));
  U8(static_cast<std::uint8_t>(value >> 8U));
}

void ByteWriter::U32(std::uint32_t value) {
  U16(static_cast<std::uint16_t>(value & 0xFFFFU));
  U16(static_cast<std::uint16_t>(value >> 16U));
}

void ByteWriter::U64(std::uint64_t value) {
  U32(static_cast<std::uint32_t>(value & 0xFFFFFFFFU));
  U32(static_cast<std::uint32_t>(value >> 32U));
}

void ByteWriter::I32(std::int32_t value) {
  U32(std::bit_cast<std::uint32_t>(value));
}

void ByteWriter::I64(std::int64_t value) {
  U64(std::bit_cast<std::uint64_t>(value));
}

void ByteWriter::F64(double value) { U64(std::bit_cast<std::uint64_t>(value)); }

void ByteWriter::Boolean(bool value) { U8(value ? 1U : 0U); }

void ByteWriter::Text(std::string_view value) {
  U32(static_cast<std::uint32_t>(value.size()));
  for (const char character : value) {
    U8(static_cast<std::uint8_t>(character));
  }
}

std::uint64_t ByteReader::LittleEndian(std::size_t width) noexcept {
  if (failed_ || bytes_.size() - offset_ < width) {
    failed_ = true;
    return 0;
  }
  std::uint64_t value = 0;
  for (std::size_t index = 0; index < width; ++index) {
    value |= std::uint64_t{bytes_[offset_ + index]} << (8U * index);
  }
  offset_ += width;
  return value;
}

std::uint8_t ByteReader::U8() noexcept {
  return static_cast<std::uint8_t>(LittleEndian(1));
}

std::uint16_t ByteReader::U16() noexcept {
  return static_cast<std::uint16_t>(LittleEndian(2));
}

std::uint32_t ByteReader::U32() noexcept {
  return static_cast<std::uint32_t>(LittleEndian(4));
}

std::uint64_t ByteReader::U64() noexcept { return LittleEndian(8); }

std::int32_t ByteReader::I32() noexcept {
  return std::bit_cast<std::int32_t>(U32());
}

std::int64_t ByteReader::I64() noexcept {
  return std::bit_cast<std::int64_t>(U64());
}

double ByteReader::F64() noexcept {
  const auto value = std::bit_cast<double>(U64());
  if (!std::isfinite(value)) {
    failed_ = true;
    return 0.0;
  }
  return value;
}

bool ByteReader::Boolean() noexcept {
  const std::uint8_t value = U8();
  if (value > 1U) {
    failed_ = true;
  }
  return value == 1U;
}

std::string ByteReader::Text(std::size_t max_bytes) {
  const std::size_t size = U32();
  if (size > max_bytes || bytes_.size() - offset_ < size) {
    failed_ = true;
    return {};
  }
  std::string value;
  value.reserve(size);
  for (std::size_t index = 0; index < size; ++index) {
    value.push_back(static_cast<char>(bytes_[offset_ + index]));
  }
  offset_ += size;
  return value;
}

std::size_t ByteReader::Count(std::size_t limit) noexcept {
  const std::size_t value = U32();
  if (value > limit) {
    failed_ = true;
    return 0;
  }
  return value;
}

}  // namespace pugo::core
