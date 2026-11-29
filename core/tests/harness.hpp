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

inline void write_line(std::string_view line) { std::cout << line << '\n'; }

class Context {
public:
  void check(bool condition, std::string_view what,
             std::source_location where = std::source_location::current()) {
    ++assertions_;
    if (!condition) {
      failures_.push_back(std::string(where.file_name()) + ":" + std::to_string(where.line()) +
                          " " + std::string(what));
    }
  }

  void check_equal(std::string_view actual, std::string_view expected, std::string_view what,
                   std::source_location where = std::source_location::current()) {
    check(actual == expected,
          std::string(what) + " (got " + std::string(actual) + ", expected " +
              std::string(expected) + ")",
          where);
  }

  [[nodiscard]] int assertions() const { return assertions_; }
  [[nodiscard]] const std::vector<std::string> &failures() const { return failures_; }

private:
  int assertions_ = 0;
  std::vector<std::string> failures_;
};

struct Case {
  const char *name;
  void (*run)(Context &);
};

struct Totals {
  int passed = 0;
  int failed = 0;
  int assertions = 0;
};

inline void run_suite(std::string_view suite, std::span<const Case> cases, Totals &totals) {
  for (const Case &test_case : cases) {
    Context context;
    test_case.run(context);
    totals.assertions += context.assertions();
    const std::string label = std::string(suite) + "." + test_case.name;
    const bool empty = context.assertions() == 0;
    if (context.failures().empty() && !empty) {
      ++totals.passed;
      write_line("PASS  " + label + " (" + std::to_string(context.assertions()) + " assertions)");
      continue;
    }
    ++totals.failed;
    write_line("FAIL  " + label);
    if (empty) {
      write_line("      - recorded zero assertions");
    }
    for (const std::string &failure : context.failures()) {
      write_line("      - " + failure);
    }
  }
}

[[nodiscard]] inline bool succeeded(const Totals &totals) {
  return totals.failed == 0 && totals.passed > 0;
}

inline void report(const Totals &totals) {
  write_line(std::string(R"(PUGO_RESULT {"kind":"core-test","status":")") +
             (succeeded(totals) ? "PASS" : "FAIL") + R"(","passed":)" +
             std::to_string(totals.passed) + R"(,"failed":)" + std::to_string(totals.failed) +
             R"(,"assertions":)" + std::to_string(totals.assertions) + R"(,"errors":)" +
             std::to_string(totals.failed) + "}");
}

} // namespace pugo::test

#endif // PUGO_TESTS_HARNESS_HPP
