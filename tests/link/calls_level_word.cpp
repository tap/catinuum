/// @file calls_level_word.cpp
/// @brief A link probe that calls a compiled function of catinuum's namespace (tests/CMakeLists.txt).
//
// Copyright 2026 Timothy Place
//
// Built at one check level and linked with the function's object built at the same level or at the
// other. At the same level it links; at the other the function is missing, its name carrying the
// probe's level, so an object of catinuum's built at boundary cannot run unchecked in an image
// built at audit.
// @relation(CAT-ABI-003, scope=line)

#include "catinuum_fixtures/level_word.h"

// The handler an image defines: at audit a header's checks reference it. The probe is linked and
// never run, so this one returns, as catenae's own probe of a handler that returns does.
void catenae::check_failed(catenae::check code) noexcept {
    static_cast<void>(code);
}


int main(int argc, char**) {
    return catinuum::link_fixture::level_word(argc) == argc ? 0 : 1;
}
