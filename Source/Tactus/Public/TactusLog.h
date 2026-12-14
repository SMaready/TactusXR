#pragma once

#include "Logging/LogMacros.h"

// The toolkit's own log category. Filter the Output Log on "LogTactus",
// or turn on detail with the console command: Log LogTactus Verbose
TACTUS_API DECLARE_LOG_CATEGORY_EXTERN(LogTactus, Log, All);
