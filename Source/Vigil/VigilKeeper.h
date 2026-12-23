#pragma once

#include "VigilTypes.h"

// Shared simulation, actor, lamp and presentation geometry. Positions use
// game metres with X to the model's left, Z forward and Y above the marble.
namespace VigilKeeper
{
	inline constexpr int32 Snuff = 108;
	inline constexpr int32 Reflection = 126;
	inline constexpr int32 Retreat = 132;
	inline constexpr int32 Fall = 180;
	inline constexpr int32 Landing = 228;
	inline constexpr int32 Walk = 255;
	inline constexpr int32 Lost = 435;
	inline constexpr int32 Carry = 240;
	inline constexpr int32 CornerGrace = 60;
	inline constexpr int32 Jam = 180;
	inline constexpr float Pickup = 1.15f;
	inline constexpr float Home = 2.f;
	inline constexpr float Pendant = 6.598f;
	inline constexpr float Wick = 7.22f;
	inline constexpr float LowRadius = 1.60f;
	inline constexpr float FarRadius = 6.20f;
	inline constexpr float NameSpeed = 1.15f;
	inline constexpr float SweepSpan = 144.f;
	inline constexpr int32 SweepTicks = 22;
	inline constexpr float Offset = -.25f;
	inline constexpr uint16 LowLamps = 0xE97;

	struct FPoint { float X = 0, Z = 0, Y = 0; };
	inline constexpr FPoint Lamps[] = {
		{-7.5f,15,7}, {7.5f,15,7}, {-10.5f,5,7}, {0,9,9}, {10.5f,5,7},
		{-5,0,8}, {5,0,8}, {-10.5f,-5,7}, {0,-9,9}, {10.5f,-5,7}, {-7.5f,-15,7}, {7.5f,-15,7}
	};

	inline int32 LampIndex(const FVigilBody& B, int32 Index)
	{
		if (Index < 0 || Index > 1) return -1;
		const int32 Lamp = ((B.Variant >> (4 * Index)) & 15) - 1;
		return Lamp >= 0 && Lamp < 12 ? Lamp : -1;
	}

	inline uint16 LockedLamps(const FVigilFrame& F)
	{
		uint16 Mask = 0;
		for (const FVigilBody& B : F.Bodies)
		{
			if (B.Kind != TEXT("keeper") || !B.Live()) continue;
			for (int32 Index = 0; Index < 2; ++Index)
			{
				const int32 Id = LampIndex(B, Index);
				if (Id >= 0 && (B.Variant & (1 << (8 + Index)))) Mask |= uint16(1 << Id);
			}
		}
		return Mask;
	}

	inline const FVigilField* NameField(const FVigilFrame& F)
	{
		for (const FVigilField& V : F.Fields)
			if ((V.Kind == TEXT("lost_name") || V.Kind == TEXT("carried_name")) &&
				F.Tick >= V.Warn && F.Tick < V.Until) return &V;
		return nullptr;
	}

	inline float Blend(float T)
	{
		const float U = FMath::Clamp(T, 0.f, 1.f);
		return U * U * (3.f - 2.f * U);
	}

	inline float Slit(const FVigilBody& B, int32 Tick)
	{
		if (B.Kind != TEXT("keeper")) return 0;
		const int32 Age = Tick - B.ActionTick;
		const float Rise = B.Action == TEXT("keeper_open") ? Blend(float(Age) / 60.f) : 1.f;
		float Amount = .10f + .05f * float((B.Variant >> 12) & 15);
		if (B.Phase >= 2) Amount += .20f * (B.Phase > 2 ? 1.f : Rise);
		if (B.Phase >= 3) Amount += .08f * Rise;
		if (B.Action == TEXT("keeper_loss"))
			Amount += (1.f - Amount) * Blend(float(Age) / 75.f);
		return FMath::Clamp(Amount, 0.f, 1.f);
	}

	inline float Surface(const FVigilFrame& F)
	{
		return F.State == TEXT("drowned") ? .09f + .13f * FMath::Clamp(F.Flood / .14f, 0.f, 1.f) : F.Flood;
	}

	inline bool GazePoint(const FVigilFrame& F, const FVigilBody& B, float& X, float& Z, float& Y)
	{
		if (B.Kind != TEXT("keeper") || !B.Live()) return false;
		const FVigilField* V = NameField(F);
		if (!V) return false;
		X = V->X; Z = V->Z; Y = Surface(F) + .54f;
		if (V->Kind == TEXT("carried_name"))
		{
			if (const FVigilBody* P = F.Find(V->By))
			{
				X = P->X; Z = P->Z; Y = P->Y + 1.25f;
			}
			return true;
		}
		const int32 Id = LampIndex(B, 0);
		if (Id >= 0 && F.Tick < V->Start && V->Start > V->Warn)
		{
			const float U = FMath::Clamp(float(F.Tick - V->Warn) / (V->Start - V->Warn), 0.f, 1.f);
			X = Lamps[Id].X + (V->Tx - Lamps[Id].X) * Blend(U);
			Z = Lamps[Id].Z + (V->Tz - Lamps[Id].Z) * Blend(U);
			Y = Wick + (Y - Wick) * U * U;
		}
		return true;
	}

	// Offset the entire iron tool, including its narrow shaft, so that the
	// counterweight passes to the right of the Keeper's chest.
	inline FPoint Tool(bool bTamp, float ActiveTick, float Axial = 2.80f)
	{
		const float T = FMath::Clamp(ActiveTick / (SweepTicks - 1), 0.f, 1.f);
		const float Angle = bTamp ? 0.f : (T - .5f) * SweepSpan * (UE_PI / 180.f);
		const float U = FMath::Sin(Angle), V = FMath::Cos(Angle);
		const float R = .72f + Axial * ((bTamp ? 3.0037688149f : 3.4912812921f) - .72f) / 2.8f;
		const float Y = bTamp ? 1.65f - 1.62f * Axial / 2.8f : 1.22f - .4f * Axial / 2.8f;
		return { R * U + Offset * V, R * V - Offset * U, Y };
	}
}
