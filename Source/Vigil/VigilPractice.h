#pragma once

#include "CoreMinimal.h"

struct FVigilSim;

namespace VigilPractice
{
    // Begin with one fresh, offline hero. The caller owns pause, retry and exit.
    bool Begin(FVigilSim& Sim, FName Target);
    void Step(FVigilSim& Sim);
    bool Check(FString& Error);
}
