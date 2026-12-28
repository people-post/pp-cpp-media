#pragma once
// The names `pp::media` code reads unqualified: pp-cpp-common's Roe, Error, Module and logging, which live in `pp` and so
// need no using. Of pp's libraries it takes names from pp-cpp-common alone.
#include "common/Error.h"
#include "common/Logger.h"
#include "common/Module.h"
#include "common/ResultOrError.hpp"
#include "common/Utilities.h"

// Named here so that a consumer's `using namespace ::pp::media` compiles whichever of these headers it includes.
namespace pp::media {} // namespace pp::media
