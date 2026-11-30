#pragma once

/**
 * Stable public contract shared by all SuperTool language adapters.
 *
 * Blueprint currently consumes the concrete UObject wrappers under
 * Blueprint/. A future Verse adapter should depend on this header and the
 * runtime services, never on Blueprint-generated classes.
 */
#include "Core/SuperToolCoreTypes.h"
#include "Core/SuperToolDataFormat.h"
#include "Core/SuperToolPath.h"
