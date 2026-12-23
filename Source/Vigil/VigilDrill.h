#pragma once

#include "CoreMinimal.h"

struct FVigilSim;

// Optional offline design review. Supply one command before each ordinary
// FVigilSim::Step. A true return means that the camera should start afresh.
namespace VigilDrill
{
    inline constexpr int32 SceneTicks = 360;
    inline constexpr int32 CastTick = 60;
    bool Input(FVigilSim& Sim, int32 FighterId, FName Drill);
    bool Check(FString& Error);
}
