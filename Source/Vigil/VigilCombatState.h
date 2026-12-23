#pragma once

#include "CoreMinimal.h"

struct FVigilTradeWound
{
	int32 Until=0;
	float Lost=0;
};

// A fighter keeps input buffering, charge, execution ownership and effect
// clocks independently. No pointers into the simulation arrays are retained
// across ticks, even for projectiles and shields that outlive a body.
struct FVigilCombatState
{
	// Displayed by the corresponding signature owners, including guests.
	int32 OilCharges = 2;
	int32 OilRecharge = 0;
	int32 PaidUntil = 0;
	int32 BorrowedUntil = 0;
	bool bBrine = false;

	int32 AssayReady = 0;
	int32 BellReady = 0;
	int32 OpenEyeReady = 0;
	float BorrowedDamage = 0;
	TArray<FVigilTradeWound> Wounds;
	// An activation tick identifies one cast for one hero. The second
	// oil use queues behind the first, retaining its own refund.
	int32 SkillStart = 0;
	int32 BackwashCast[3] = {};
	int32 QueuedOil = 0;
	int32 QueuedRefund = 0;
	int32 LeafCast = 0;
	int32 Buffered = 0;
	int32 Expiry = 0;
	int32 Regen = 0;
	int32 Chain = 0;
	int32 GuardStart = -100000;
	int32 ChargeStart = 0;
	int32 LastActive = -1;
	int32 LastDash = -1;
	int32 LastPulse = -1;
	int32 Executions = 0;
	int32 ExecutionOwner = 0;
	int32 Target = 0;
	int32 Reaction = -1;
	int32 Resist = 0;
	int32 Decay = 0;
	int32 Grace = 0;
	int32 ReviveTick = -1;
	float ReviveBase = 0.f;
	int32 LastPerfectDodge = -1;
	int32 CoolBloodReady = 0;
	int32 StarfallReady = 0;
	int32 PaneReady = 0;
	int32 Gate = 0;
	int32 GateReady = 0;
	int32 Haste = 0;
	int32 Pinned = 0;
	int32 LaunchUntil = 0;
	int32 Marked = 0;
	int32 Marker = 0;
	int32 LeafOwner = 0;
	int32 LeafUntil = 0;
	int32 SavedWatch = -1;
	int32 LastLeafWatch = -1;
	int32 OilReady = 0;
	int32 Burning = 0;
	int32 Bleeding = 0;
	int32 Rung = 0;
	int32 Gilded = 0;
	int32 Soaked = 0;
	int32 Source = 0;
	int32 BleedSource = 0;
	int32 LastDot = 0;
	int32 LastBleed = 0;
	int32 LastPool = 0;
	int32 OilPulseReady = 0;
	int32 OathUntil = 0;
	int32 RiposteUntil = 0;
	int32 LastTrade = 0;
	int32 LastSteam = -1;
	int32 PressureUntil = 0;
	float LeafShield = 0.f;
	float AuraSlow = 0.f;
	float Slow = 0.f;
	float PushX = 0.f;
	float PushZ = 0.f;
	float DeferredCost = 0.f;
	float Spent = 0.f;
	float Refund = 0.f;
	float Steer = 0.f;
	float TX = 0.f;
	float TZ = 0.f;
	bool bHeld = false;
	bool bPatient = false;
	bool bInstant = false;
	bool bContacted = false;
	bool bFirstCrit = false;
	bool bNextCrit = false;
	bool bDome = false;
	bool bCountered = false;
	bool bRiposte = false;
	bool bRiverStep = false;
	bool bPressurised = false;
	bool bStopped = false;
	TArray<int32> Struck;
};

struct FVigilShotState
{
	int32 SkillStart = 0;
	FName Move;
	FName Element;
	int32 Target = 0;
	int32 Pierce = 0;
	// Siblings share a release tick. Only one arrow or jet can carry Undertow.
	int32 UndertowRelease = -1;
	int32 First = 0;
	float FirstX = 0.f;
	float FirstZ = 0.f;
	float Damage = 0.f;
	float Stagger = 0.f;
	float Radius = .18f;
	float Range = 0.f;
	float Left = 0.f;
	float Speed = 0.f;
	float Travel = 0.f;
	float Seek = 0.f;
	float Splash = 0.f;
	float Gravity = 0.f;
	float Push = 0.f;
	bool bWeapon = false;
	bool bHeavy = false;
	bool bFinisher = false;
	bool bCrit = false;
	bool bAimed = false;
	bool bRetreat = false;
	bool bPatient = false;
	bool bIgnites = false;
	bool bUnguardable = false;
	TArray<int32> Struck;
};

struct FVigilFieldState
{
	int32 SkillStart = 0;
	bool bHostile = false;
};
