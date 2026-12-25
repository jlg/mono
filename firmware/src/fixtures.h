#pragma once

#include "cache.h"

namespace mono {
// Fixed local data for standalone runs. Connected sessions use their own cache.
const Cache& fixtures();
}
