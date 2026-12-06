#pragma once

#include "Misc/EngineVersionComparison.h"

static_assert(!UE_VERSION_OLDER_THAN(5, 5, 0), "ShatterSmith needs Unreal Engine 5.5 or newer");

#define SHATTER_ISM_POOL !UE_VERSION_OLDER_THAN(5, 6, 0)
