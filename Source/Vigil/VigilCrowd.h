#pragma once

#include "CoreMinimal.h"

struct FVigilSim;

// Local QA only. Begin follows BeginNight with a party of four. Step replaces
// the ordinary input and simulation step, leaving the normal frame publisher.
namespace VigilCrowd
{
	void Begin(FVigilSim& Sim, int32 LocalId);
	void Step(FVigilSim& Sim);
}
