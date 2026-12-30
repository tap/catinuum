/// @file level_word.h
/// @brief A compiled function in catinuum's namespace, for the link cases (tests/CMakeLists.txt).
//
// Copyright 2026 Timothy Place
//
// catinuum compiles no source of its own yet, so the link cases compile this one, at each check
// level, to hold include/catinuum/namespace.h to what it says: a name declared between its macros
// carries the level. The library's first compiled function takes its place in the cases. A fixture
// and no test: the cases are the probes of tests/link/.

#ifndef CATINUUM_TESTS_FIXTURES_CATINUUM_FIXTURES_LEVEL_WORD_H
#define CATINUUM_TESTS_FIXTURES_CATINUUM_FIXTURES_LEVEL_WORD_H

#include "catinuum/namespace.h"

CATINUUM_BEGIN_NAMESPACE


namespace link_fixture {

    /// The word it is given. Compiled, and taking and returning no type of catenae's: its level is
    /// in its name only by the namespace's.
    int level_word(int word) noexcept;

} // namespace link_fixture


CATINUUM_END_NAMESPACE

#endif // CATINUUM_TESTS_FIXTURES_CATINUUM_FIXTURES_LEVEL_WORD_H
