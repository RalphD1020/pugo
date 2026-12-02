#ifndef PUGO_TESTS_FIXTURES_HPP
#define PUGO_TESTS_FIXTURES_HPP

// Canonical byte fixtures shared by the suites and the native/Wasm parity
// report (DET-001), plus a checked session factory for valid test Projects.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "pugo/core/project.hpp"
#include "pugo/core/session.hpp"

namespace pugo::fixtures {

// A session for a Project the test knows to be valid; fails loudly otherwise.
inline pugo::core::Session MakeSession(
    const pugo::core::ProjectDocument& document) {
  std::optional<pugo::core::Session> session =
      pugo::core::Session::Create(document);
  if (!session.has_value()) {
    throw std::invalid_argument("fixture project does not validate");
  }
  return std::move(*session);
}

inline std::vector<std::uint8_t> Ascii(std::string_view text) {
  return {text.begin(), text.end()};
}

inline std::vector<std::uint8_t> Bytes0To255() {
  std::vector<std::uint8_t> bytes(256);
  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }
  return bytes;
}

}  // namespace pugo::fixtures

#endif  // PUGO_TESTS_FIXTURES_HPP
