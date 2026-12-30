/// @file level_word.cpp
/// @brief The link cases' compiled function (level_word.h, tests/CMakeLists.txt).
//
// Copyright 2026 Timothy Place
//
// Built as an object at each check level, the half of each link case the probe
// (tests/link/calls_level_word.cpp) is linked with: its name carries the level it was built at.

#include "catinuum_fixtures/level_word.h"

CATINUUM_BEGIN_NAMESPACE


namespace link_fixture {

    int level_word(int word) noexcept {
        return word;
    }

} // namespace link_fixture


CATINUUM_END_NAMESPACE
