// Core test runner. Runs every suite, then prints the DET-001 parity report:
// one `DIGEST <fixture> <sha256>` line per canonical fixture. The native and
// Wasm builds must print byte-identical reports (`core/scripts/core.mjs`).
//
// See also: docs/reference/core.md

#include <cstdint>
#include <cstdio>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#include "fixtures.hpp"
#include "harness.hpp"
#include "pugo/core/catalog.hpp"
#include "pugo/core/project.hpp"
#include "pugo/core/session.hpp"
#include "pugo/core/sha256.hpp"
#include "pugo/core/templates.hpp"
#include "suites.hpp"

namespace {

void PrintDigest(std::string_view fixture,
                 const std::vector<std::uint8_t>& bytes) {
  pugo::test::WriteLine("DIGEST " + std::string(fixture) + " " +
                        pugo::core::ToHex(pugo::core::Sha256(bytes)));
}

// Canonical checkpoint bytes after a deterministic replay: the physics,
// contacts and functional runtime must produce identical bits on every target.
std::vector<std::uint8_t> Replay(pugo::core::TemplateId template_id, bool tap,
                                 std::uint32_t ticks) {
  const auto document = pugo::core::MakeTemplate(template_id, "parity");
  auto session = pugo::fixtures::MakeSession(document);
  if (tap) {
    session.Submit({.part = 1, .port = pugo::core::Port::kRelease});
  }
  session.Step(ticks);
  return session.Checkpoint();
}

void PrintParityReport() {
  PrintDigest("empty", pugo::fixtures::Ascii(""));
  PrintDigest("abc", pugo::fixtures::Ascii("abc"));
  PrintDigest("bytes_0_255", pugo::fixtures::Bytes0To255());
  PrintDigest("million_a",
              std::vector<std::uint8_t>(1'000'000, std::uint8_t{'a'}));
  PrintDigest("starter_project",
              pugo::core::Encode(pugo::core::MakeTemplate(
                  pugo::core::TemplateId::kStarter, "parity")));
  PrintDigest("starter_600_ticks",
              Replay(pugo::core::TemplateId::kStarter, false, 600));
  PrintDigest("journey_tap_300_ticks",
              Replay(pugo::core::TemplateId::kLittleJourney, true, 300));
  PrintDigest("blank_tap_400_ticks",
              Replay(pugo::core::TemplateId::kBlank, true, 400));
}

int Run() {
  pugo::test::Totals totals;
  pugo::tests::RunCatalog(totals);
  pugo::tests::RunCodec(totals);
  pugo::tests::RunCollision(totals);
  pugo::tests::RunLesson(totals);
  pugo::tests::RunMath(totals);
  pugo::tests::RunMechanics(totals);
  pugo::tests::RunProject(totals);
  pugo::tests::RunRunLedger(totals);
  pugo::tests::RunSession(totals);
  pugo::tests::RunSha256(totals);
  pugo::tests::RunTemplates(totals);
  pugo::tests::RunWorld(totals);
  PrintParityReport();
  pugo::test::Report(totals);
  return pugo::test::Succeeded(totals) ? 0 : 1;
}

// Exit 1 when the failure was reported, 2 when even reporting it failed.
int ReportCrash(const char* reason) noexcept {
  const bool written = std::fputs("FAIL  uncaught exception: ", stderr) >= 0 &&
                       std::fputs(reason, stderr) >= 0 &&
                       std::fputc('\n', stderr) != EOF;
  return written ? 1 : 2;
}

}  // namespace

int main() {
  try {
    // Flush after every write: a crash must never swallow the results printed
    // before it.
    std::cout << std::unitbuf;
    return Run();
  } catch (const std::exception& error) {
    return ReportCrash(error.what());
  } catch (...) {
    return ReportCrash("non-standard exception");
  }
}
