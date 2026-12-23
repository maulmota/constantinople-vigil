#pragma once

#include "CoreMinimal.h"

// Shared between authoritative gameplay, bot navigation and presentation.
// Angles use the simulation frame. Zero points toward +Z, +pi/2 toward +X.
namespace VigilHour
{
	inline constexpr float DialRadius = 2.65f;
	inline constexpr float LightRadius = 2.35f;
	inline constexpr float LightOffset = 1.60f;
	inline constexpr float StandOffset = 1.70f;
	inline constexpr float BladeInner = 1.f;
	inline constexpr float BladeOuter = 3.50f;
	inline constexpr float BladeWidth = .15f; // collision half-width
	inline constexpr float BladeHeight = 1.04f;
	inline constexpr float SweepDegrees = 156.f;
	inline constexpr int32 Settle = 48;
	inline constexpr int32 Release = 168;
	inline constexpr int32 Hold = 30;
	inline constexpr int32 SweepTicks = 28;
	inline constexpr int32 JamTicks = 180;
	inline constexpr float Tooth = UE_PI / 6.f;

	inline int32 Stars(int32 Age)
	{
		return Age < 0 || Age >= Release ? 0 : Age < 88 ? 3 : Age < 128 ? 2 : 1;
	}

	inline int32 Progress(int32 Variant, int32 Index)
	{
		return Index >= 0 && Index < 4 ? (Variant >> (4 * Index)) & 15 : 0;
	}

	inline float Bearing(float FinalYaw, int32 Phase, int32 Age)
	{
		const float Remaining = 1.f - FMath::Clamp(float(Age) / Settle, 0.f, 1.f);
		return FinalYaw + (Phase > 1 ? Tooth : -Tooth) * Remaining;
	}

	inline bool OnDial(float DX, float DZ)
	{
		return DX * DX + DZ * DZ <= DialRadius * DialRadius;
	}

	inline bool Shadow(float DX, float DZ, float Yaw)
	{
		if (!OnDial(DX, DZ)) return false;
		const float LX = DX + LightOffset * FMath::Sin(Yaw);
		const float LZ = DZ + LightOffset * FMath::Cos(Yaw);
		return LX * LX + LZ * LZ >= LightRadius * LightRadius;
	}

	// Test the union of every shadow before applying a lit hit.
	inline bool Lit(float DX, float DZ, float Yaw)
	{
		return OnDial(DX, DZ) && !Shadow(DX, DZ, Yaw);
	}

	inline float SweepAngle(bool bReturn, int32 Age)
	{
		const float T = FMath::Clamp(float(Age) / (SweepTicks - 1), 0.f, 1.f);
		return (bReturn ? .5f - T : T - .5f) * (SweepDegrees * UE_PI / 180.f);
	}
}
