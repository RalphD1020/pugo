#ifndef PUGO_TESTS_SUITES_HPP
#define PUGO_TESTS_SUITES_HPP

// Every suite the runner executes. Add a declaration here and a call in
// main.cpp when a suite is added.

#include "harness.hpp"

namespace pugo::tests {

void RunCatalog(pugo::test::Totals& totals);
void RunCodec(pugo::test::Totals& totals);
void RunCollision(pugo::test::Totals& totals);
void RunLesson(pugo::test::Totals& totals);
void RunMath(pugo::test::Totals& totals);
void RunMechanics(pugo::test::Totals& totals);
void RunProject(pugo::test::Totals& totals);
void RunRunLedger(pugo::test::Totals& totals);
void RunSession(pugo::test::Totals& totals);
void RunSha256(pugo::test::Totals& totals);
void RunTemplates(pugo::test::Totals& totals);
void RunWorld(pugo::test::Totals& totals);

}  // namespace pugo::tests

#endif  // PUGO_TESTS_SUITES_HPP
