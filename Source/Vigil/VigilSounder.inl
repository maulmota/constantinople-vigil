// Included in VigilEnemies. Positions are metres in the pilot's planted
// frame. The high oar names the safe side. Local +X is port.
namespace Sounder
{
	static constexpr float Bow = .85f;
	static constexpr float LockX = .825f;
	static constexpr float LockZ = .18f;
	static constexpr float CatchX = 2.60f;
	static constexpr float CatchZ = 1.31590272f;
	static constexpr int32 TravelTicks = 84;

	static bool Paired(FName Id)
	{
		return Id == TEXT("sounder_port") || Id == TEXT("sounder_starboard");
	}

	struct FStrip
	{
		float Min, Max;
	};

	// Use the same intervals for the warning and the actual moving wave.
	static FStrip Strip(const FMove& M, int32 Index)
	{
		const float Width = M.Span * .5f;
		if (M.bRed) return {-Width, Width};
		const FStrip Lane = Index == 0 ? FStrip{-Width, .3f} : FStrip{2.5f, Width};
		if (M.Id == TEXT("sounder_port")) return Lane;
		return {-Lane.Max, -Lane.Min};
	}

	static void Prepare(FVigilSim& S, FVigilBody& B, const FMove& M)
	{
		const float X = FMath::Sin(B.Yaw), Z = FMath::Cos(B.Yaw);
		B.Enemy.AimLock = S.Tick;
		if (M.Id == TEXT("sounder_scull"))
		{
			for (const int32 Side : {-1, 1})
				Warn(S, B, M.Id, M.Shape, B.X + X * LockZ + Z * Side * LockX, B.Z + Z * LockZ - X * Side * LockX,
					B.Yaw + Side * 82.5f * Rad, M.Reach, M.Span, false, S.Tick + B.Windup, S.Tick);
			return;
		}
		for (int32 I = 0; I < (M.bRed ? 1 : 2); ++I)
		{
			const FStrip Lane = Strip(M, I);
			const float Across = .5f * (Lane.Min + Lane.Max);
			Warn(S, B, M.Id, M.Shape, B.X + X * Bow + Z * Across, B.Z + Z * Bow - X * Across,
				B.Yaw, M.Reach, Lane.Max - Lane.Min, M.bRed, S.Tick + B.Windup, S.Tick);
		}
	}

	static void Launch(FVigilSim& S, FVigilBody& B, const FMove& M)
	{
		const float X = FMath::Sin(B.Yaw), Z = FMath::Cos(B.Yaw);
		const bool bScull = M.Id == TEXT("sounder_scull");
		const float Across = bScull ? LockX + M.Reach * FMath::Sin(15 * Rad) : CatchX;
		const float Ahead = bScull ? LockZ + M.Reach * FMath::Cos(15 * Rad) : CatchZ;
		for (const int32 Side : {-1, 1})
		{
			if (M.Id == (Side > 0 ? TEXT("sounder_port") : TEXT("sounder_starboard"))) continue;
			FVigilEvent& E = S.Emit(TEXT("impact"), B.Id);
			E.Move = M.Id; E.Material = TEXT("water"); E.Yaw = B.Yaw;
			E.X = B.X + Ahead * X + Side * Across * Z;
			E.Z = B.Z + Ahead * Z - Side * Across * X;
			E.Y = bScull ? .42f : 0.f;
			E.Radius = bScull ? .46f : .84f;
		}
		if (bScull) return;
		// Releases are at least 90 ticks apart. The first crest clears six
		// ticks before another one can launch, even with the shortest recovery.
		for (int32& Id : B.Enemy.WakeStruck) Id = 0;
		FVigilField& F = S.Fields.AddDefaulted_GetRef();
		F.Id = S.Next++; F.By = B.Id; F.Kind = M.Id; F.Combat.bHostile = true;
		F.X = B.X + Bow * X; F.Z = B.Z + Bow * Z;
		F.Tx = F.X + M.Reach * X; F.Tz = F.Z + M.Reach * Z;
		F.R = M.Span * .5f;
		F.Warn = B.ActionTick; F.Start = S.Tick; F.End = F.Until = S.Tick + TravelTicks;
	}

	static bool Clip(float A, float B, float Min, float Max, float& First, float& Last)
	{
		const float D = B - A;
		if (FMath::Abs(D) < .000001f) return A >= Min && A <= Max;
		float NearT = (Min - A) / D, FarT = (Max - A) / D;
		if (NearT > FarT) Swap(NearT, FarT);
		First = FMath::Max(First, NearT);
		Last = FMath::Min(Last, FarT);
		return First <= Last;
	}

	// Intersect the fighter's path with the crest in the crest's own moving
	// frame. A diagonal dash may clear the gap between two sampled positions.
	static bool Crossed(const FVigilSim& S, const FVigilBody& P, const FVigilField& F,
		const FMove& M, float X, float Z, int32 Age)
	{
		const float DX = P.X - F.X, DZ = P.Z - F.Z;
		const float PX = Age ? P.PrevX - F.X : DX, PZ = Age ? P.PrevZ - F.Z : DZ;
		const float Along = DX * X + DZ * Z, Before = PX * X + PZ * Z;
		const float Step = M.Reach / TravelTicks;
		float First = 0.f, Last = 1.f;
		if (!Clip(Before, Along, 0.f, M.Reach, First, Last) ||
			!Clip(Before - Step * Age, Along - Step * (Age + 1), -.15f, .15f, First, Last)) return false;
		const float A = PX * Z - PZ * X, B = DX * Z - DZ * X;
		for (int32 I = 0; I < (M.bRed ? 1 : 2); ++I)
		{
			const FStrip Lane = Strip(M, I);
			float T = First, End = Last;
			if (!Clip(A, B, Lane.Min, Lane.Max, T, End)) continue;
			const float Across = A + (B - A) * T;
			const float Distance = Before + (Along - Before) * T;
			const float AX = F.X + Z * Across, AZ = F.Z - X * Across;
			if (!S.Blocked(AX, AZ, AX + X * Distance, AZ + Z * Distance)) return true;
		}
		return false;
	}

	static bool Remember(int32 (&Struck)[4], int32 Id)
	{
		for (int32& Previous : Struck)
		{
			if (Previous == Id) return false;
			if (Previous == 0) { Previous = Id; return true; }
		}
		return false;
	}

	static void Wake(FVigilSim& S, FVigilBody& B)
	{
		// A parry may spawn a field or stagger the pilot. Keep a copy and
		// let any already released crest keep its original bearing.
		const FVigilField* Found = S.Fields.FindByPredicate([&](const FVigilField& Item)
		{
			return Item.By == B.Id && Item.Start <= S.Tick && Item.Until > S.Tick &&
				(Paired(Item.Kind) || Item.Kind == TEXT("sounder_breaker"));
		});
		if (!Found) return;
		const FVigilField F = *Found;
		const FMove& M = *ById(B, F.Kind);
		const float X = (F.Tx - F.X) / M.Reach, Z = (F.Tz - F.Z) / M.Reach;
		for (FVigilBody& P : S.Bodies)
		{
			if (!P.Live() || !P.IsHero() || !Crossed(S, P, F, M, X, Z, S.Tick - F.Start)) continue;
			// An invulnerable dodge spends this fighter's contact, too.
			if (!Remember(B.Enemy.WakeStruck, P.Id)) continue;
			const float Angle = FMath::Atan2(P.X - F.X + Bow * X, P.Z - F.Z + Bow * Z);
			VigilCombat::Hit(S, B, P, F.Kind, M.Damage, 0, Angle, M.bRed, true, 0, 0, .72f, TEXT("water"));
			if (!B.Live()) break;
		}
	}

	// Each loom rotates around its own oarlock. Compare the signed bearing
	// of the fighter to the oar at both ends of this tick, then interpolate
	// the contact radius. No damage at the open bow or beyond the blade.
	static void Scull(FVigilSim& S, FVigilBody& B, const FMove& M, int32 Age)
	{
		const float X = FMath::Sin(B.Yaw), Z = FMath::Cos(B.Yaw);
		const float Sweep = M.Span * Rad / B.Active;
		const float Start = 15.f * Rad + Age * Sweep;
		for (FVigilBody& P : S.Bodies)
		{
			if (!P.Live() || !P.IsHero()) continue;
			for (const int32 Side : {-1, 1})
			{
				const float AX = B.X + X * LockZ + Z * Side * LockX, AZ = B.Z + Z * LockZ - X * Side * LockX;
				const float PX = P.PrevX - AX, PZ = P.PrevZ - AZ, DX = P.X - AX, DZ = P.Z - AZ;
				const float A = Delta(FMath::Atan2(Side * (PX * Z - PZ * X), PX * X + PZ * Z) - Start);
				const float C = Delta(FMath::Atan2(Side * (DX * Z - DZ * X), DX * X + DZ * Z) - Start - Sweep);
				if (A * C > 0 || FMath::Abs(A - C) > UE_PI) continue;
				const float T = FMath::Abs(A - C) > .000001f ? Sat(A / (A - C)) : 0;
				const float CX = PX + (DX - PX) * T, CZ = PZ + (DZ - PZ) * T;
				const float R = Length(CX, CZ);
				if (R > M.Reach || S.Blocked(AX, AZ, AX + CX, AZ + CZ) || !Remember(B.Enemy.LastStrike, P.Id)) continue;
				VigilCombat::Hit(S, B, P, M.Id, M.Damage, 0, Heading(B, P), false, false,
					0, Side, 1.04f - .62f * R / M.Reach, TEXT("water"));
				if (!B.Live() || B.Action != M.Id) return;
				break;
			}
		}
	}
}
