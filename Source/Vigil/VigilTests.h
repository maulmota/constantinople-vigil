#pragma once

#include "CoreMinimal.h"

namespace VigilTests
{
    // Replaces Report with a line-oriented record. A false return means at least
    // one assertion failed. Balance outcomes by themselves are not assertions.
    bool Run(FString& Report, bool bBalance);
}
