#pragma once
#include "CoreMinimal.h"

struct FVigilFrame;

namespace VigilOrigin
{
    // Carried haul after the next Watch, excluding its extra loot.
    int32 Forecast(const FVigilFrame& Frame,int32 BaseLoot,FName NewOath);

    // Simulation-only campaign regression checks. No profile or world needed.
    bool Check(FString& Error);
}
