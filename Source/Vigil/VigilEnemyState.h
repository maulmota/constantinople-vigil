#pragma once

#include "CoreMinimal.h"

// Decision state lives only on the authoritative simulation. Display state
// (attack timings, warnings, phase, surviving heads, reflection) is replicated.
struct FVigilHourHold
{
	int32 Fighter = 0;
	int32 Dial = 0;
	int32 Ticks = 0;
	float X = 0.f, Z = 0.f;
};

// The name can outlive its carrier and its last visible field sample.
// Keep its deadline and last ground point on the authoritative actor.
struct FVigilNameState
{
	int32 Station = -1;
	int32 SeekUntil = 0;
	int32 T = 0, Id = 0, Carrier = 0, Deadline = 0;
	int32 OilHits[4] = {};
	float NX = 0, NZ = 0;
	float X = 0, Z = 0;
	float DropX = 0, DropZ = 0;
	bool bRescue = false;
};

struct FVigilEnemyState
{
	int32 Target = 0;
	int32 Pattern = 0;
	int32 Ready = 0;
	int32 AimLock = 0;
	int32 LastActive = -1;
	int32 LastStrike[4] = {};
	// A released crest can reach a distant ally during the next wind-up.
	int32 WakeStruck[4] = {};
	// Progress travels on the keeper's Variant. Footprints remain local.
	FVigilHourHold Holds[4] = {};
	FVigilNameState Name;
	bool bReturnStroke = false;
	bool bMakingRoom = false;
	// The real Empress owes a split until she actually releases Sunder.
	bool bSunderPending = false;
	int32 EruptAt = 0;
	int32 TwinAt = 0;
	int32 PhaseStart = 0;
	int32 Lamp = -1;
	int32 Owner = 0;
	int32 SpecialReady = 0;
	int32 EchoBeat = 0;
	int32 PendingRegion = -1;
	int32 ImpactRegion = -1;
	int32 LastHead = -1;
	int32 LastBreak = -1000;
	float ImpactX = 0.f;
	float ImpactY = 0.f;
	float ImpactZ = 0.f;
	float Wear[4] = {};
	float Anchor = 0.f;
	float TX = 0.f;
	float TZ = 0.f;
	float Dash = 0.f;
	bool bLeading = false;
	bool bReleased = false;
	bool bLampTaken = false;
	bool bShrouded = false;
	bool bWatching = false;
	bool bEnraged = false;
	bool bLeafUsed = false;
	bool bSplit = false;
	FName Move;
};
