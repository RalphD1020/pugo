#ifndef PUGO_TESTS_FIXTURES_HPP
#define PUGO_TESTS_FIXTURES_HPP

// Canonical byte fixtures shared by the suites and the native/Wasm parity
// report (DET-001).

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace pugo::fixtures {

inline std::vector<std::uint8_t> ascii(std::string_view text) { return {text.begin(), text.end()}; }

inline std::vector<std::uint8_t> bytes_0_to_255() {
  std::vector<std::uint8_t> bytes(256);
  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }
  return bytes;
}

} // namespace pugo::fixtures

#endif // PUGO_TESTS_FIXTURES_HPP
