/// @file namespace.h
/// @brief How catinuum opens its namespace: `catinuum`, and inside it catenae's check level's.
//
// Copyright 2026 Timothy Place
//
// catinuum's names are in an inline namespace named for the check level catenae was built at
// (CATENAE_CHECKS_NAMESPACE, `boundary` or `audit`), as catenae's own are: an object of catinuum's
// built at one level then does not link into an image built at the other, even where a function
// takes and returns no type of catenae's. catenae's macros that open its namespace are catenae's;
// the level's word is anyone's.

#ifndef CATINUUM_NAMESPACE_H
#define CATINUUM_NAMESPACE_H

#include "catenae/chain.h"
#include "catenae/namespace.h"

/// @namespace catinuum
/// Everything catinuum declares.

/// Opens catinuum's namespace: `catinuum`, and inside it the inline namespace of the check level.
#define CATINUUM_BEGIN_NAMESPACE                                                                                       \
    namespace catinuum {                                                                                               \
        inline namespace CATENAE_CHECKS_NAMESPACE {

/// Closes what CATINUUM_BEGIN_NAMESPACE opened.
#define CATINUUM_END_NAMESPACE                                                                                         \
    }                                                                                                                  \
    }

namespace catinuum {

    // catenae's | is found by argument-dependent lookup only for a type with a catenae type among
    // its bases or arguments; with this, two of catinuum's own types join whatever their bases.
    using catenae::operator|;

} // namespace catinuum

#endif // CATINUUM_NAMESPACE_H
