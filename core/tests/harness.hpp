#ifndef PUGO_TESTS_HARNESS_HPP
#define PUGO_TESTS_HARNESS_HPP

// Minimal behavioral test harness (TEST-TRUTH-001): every case must record at
// least one assertion, a zero-assertion case fails, and the run prints one
// machine-readable PUGO_RESULT line. Expected values come from the test,
// never from the code under test.
//
// See also: docs/reference/testing.md

#include <iostream>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace pugo::test {

inline void WriteLine(std::string_view line) { std::cout << line << '\n'; }

class Context {
 public:
  void Check(bool condition, std::string_view what,
             std::source_location where = std::source_location::current()) {
    ++assertions_;
    if (!condition) {
      failures_.push_back(std::string(where.file_name()) + ":" +
                          std::to_string(where.line()) + " " +
                          std::string(what));
    }
  }

  void CheckEqual(
      std::string_view actual, std::string_view expected, std::string_view what,
      std::source_location where = std::source_location::current()) {
    Check(actual == expected,
          std::string(what) + " (got " + std::string(actual) + ", expected " +
              std::string(expected) + ")",
          where);
  }

  [[nodiscard]] int Assertions() const { return assertions_; }
  [[nodiscard]] const std::vector<std::string>& Failures() const {
    return failures_;
  }

 private:
  int assertions_ = 0;
  std::vector<std::string> failures_;
};

struct Case {
  const char* name;
  void (*run)(Context&);
};

struct Totals {
  int passed = 0;
  int failed = 0;
  int assertions = 0;
};

inline void RunSuite(std::string_view suite, std::span<const Case> cases,
                     Totals& totals) {
  for (const Case& test_case : cases) {
    Context context;
    test_case.run(context);
    totals.assertions += context.Assertions();
    const std::string label = std::string(suite) + "." + test_case.name;
    const bool empty = context.Assertions() == 0;
    if (context.Failures().empty() && !empty) {
      ++totals.passed;
      WriteLine("PASS  " + label + " (" + std::to_string(context.Assertions()) +
                " assertions)");
      continue;
    }
    ++totals.failed;
    WriteLine("FAIL  " + label);
    if (empty) {
      WriteLine("      - recorded zero assertions");
    }
    for (const std::string& failure : context.Failures()) {
      WriteLine("      - " + failure);
    }
  }
}

[[nodiscard]] inline bool Succeeded(const Totals& totals) {
  return totals.failed == 0 && totals.passed > 0;
}

inline void Report(const Totals& totals) {
  WriteLine(std::string(R"(PUGO_RESULT {"kind":"core-test","status":")") +
            (Succeeded(totals) ? "PASS" : "FAIL") + R"(","passed":)" +
            std::to_string(totals.passed) + R"(,"failed":)" +
            std::to_string(totals.failed) + R"(,"assertions":)" +
            std::to_string(totals.assertions) + R"(,"errors":)" +
            std::to_string(totals.failed) + "}");
}

}  // namespace pugo::test

#endif  // PUGO_TESTS_HARNESS_HPP
