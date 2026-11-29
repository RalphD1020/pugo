#ifndef PUGO_TESTS_SUITES_HPP
#define PUGO_TESTS_SUITES_HPP

// Every suite the runner executes. Add a declaration here and a call in
// main.cpp when a suite is added.

#include "harness.hpp"

namespace pugo::tests {

void run_sha256(pugo::test::Totals &totals);

} // namespace pugo::tests

#endif // PUGO_TESTS_SUITES_HPP
