// Core test runner. Runs every suite, then prints the DET-001 parity report:
// one `DIGEST <fixture> <sha256>` line per canonical fixture. The native and
// Wasm builds must print byte-identical reports (`core/scripts/core.mjs`).
//
// See also: docs/reference/core.md

#include "fixtures.hpp"
#include "harness.hpp"
#include "pugo/core/sha256.hpp"
#include "suites.hpp"

#include <cstdint>
#include <cstdio>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

void print_digest(std::string_view fixture, const std::vector<std::uint8_t> &bytes) {
  pugo::test::write_line("DIGEST " + std::string(fixture) + " " +
                         pugo::core::to_hex(pugo::core::sha256(bytes)));
}

void print_parity_report() {
  print_digest("empty", pugo::fixtures::ascii(""));
  print_digest("abc", pugo::fixtures::ascii("abc"));
  print_digest("bytes_0_255", pugo::fixtures::bytes_0_to_255());
  print_digest("million_a", std::vector<std::uint8_t>(1'000'000, std::uint8_t{'a'}));
}

int run() {
  pugo::test::Totals totals;
  pugo::tests::run_sha256(totals);
  print_parity_report();
  pugo::test::report(totals);
  return pugo::test::succeeded(totals) ? 0 : 1;
}

// Exit 1 when the failure was reported, 2 when even reporting it failed.
int report_crash(const char *reason) noexcept {
  const bool written = std::fputs("FAIL  uncaught exception: ", stderr) >= 0 &&
                       std::fputs(reason, stderr) >= 0 && std::fputc('\n', stderr) != EOF;
  return written ? 1 : 2;
}

} // namespace

int main() {
  try {
    // Flush after every write: a crash must never swallow the results printed before it.
    std::cout << std::unitbuf;
    return run();
  } catch (const std::exception &error) {
    return report_crash(error.what());
  } catch (...) {
    return report_crash("non-standard exception");
  }
}
