// The keeper has one escapement clock. The same four warning records drive
// movement, collision, the floor projection, co-op feedback and bot decisions.
namespace Hour
{
	using namespace VigilHour;
	using VigilHour::Release;

	static bool Sweep(FName Id)
	{
		return Id == TEXT("hour_sweep") || Id == TEXT("hour_return");
	}

	static bool IsDial(const FVigilWarning& W, const FVigilBody& B)
	{
		return W.By == B.Id && W.Move == TEXT("hour_noon") && W.Tick == B.ActionTick;
	}

	static void Cue(FVigilSim& S, const FVigilBody& B, FName Surface, float Radius,
		float Height, float Forward, float Angle = 0.f, int32 StarsLeft = 0)
	{
		FVigilEvent& E = S.Emit(TEXT("impact"), B.Id);
		E.Move = B.Action; E.Material = Surface; E.Radius = Radius; E.Amount = float(StarsLeft);
		E.Yaw = B.Yaw + Angle; E.Y = Height;
		E.X = B.X + Forward * FMath::Sin(E.Yaw); E.Z = B.Z + Forward * FMath::Cos(E.Yaw);
	}

	// A clear disc proves every point is free. Near an obstruction, sample
	// the actual exposed blade with an extra margin covering the sample gap.
	static bool Room(const FVigilSim& S, const FVigilBody& B, float Facing, bool bFan)
	{
		float X = B.X, Z = B.Z;
		if (!S.Place(X, Z, BladeOuter + BladeWidth)) return true;
		const int32 Last = bFan ? 40 : 0;
		for (int32 I = 0; I <= Last; ++I)
		{
			const float A = Facing + (bFan ? (float(I) / Last - .5f) * SweepDegrees * Rad : 0.f);
			const float U = FMath::Sin(A), V = FMath::Cos(A);
			for (int32 J = 0; J <= 10; ++J)
			{
				const float D = BladeInner + .25f * J;
				X = B.X + U * D; Z = B.Z + V * D;
				if (S.Place(X, Z, BladeWidth + .18f)) return false;
			}
		}
		return true;
	}

	static bool Hot(const FVigilSim& S, float X, float Z)
	{
		for (const auto& F : S.Fields)
		{
			if (F.Start > S.Tick + Release || F.Until <= S.Tick + Settle) continue;
			if (F.Kind == TEXT("burning_river") && FMath::Abs(F.Z - Z) <= F.R + .60f) return true;
			if (F.Combat.bHostile && (F.Kind == TEXT("fire") || (F.Kind == TEXT("oil") && F.Lit)) &&
				Length(F.X - X, F.Z - Z) <= F.R + .60f) return true;
		}
		// A river may receive its own warning during this windup.
		const int32 Next = S.HazardTicks / 1080 + 1;
		return S.State == TEXT("burning") && 1080 * Next + 90 <= S.HazardTicks + Release &&
			FMath::Abs(VigilArena::Rivers[Next % 4] - Z) < 1.30f;
	}

	struct FDial
	{
		float X = 0, Z = 0, Yaw = 0;
		float StandX = 0, StandZ = 0;
	};

	static bool Offer(const FVigilSim& S, const FVigilBody& B, const FVigilBody& P,
		FDial* Earlier, int32 Count, FDial& Best)
	{
		if (!P.Live() || !P.IsHero() || S.Blocked(B.X, B.Z, P.X, P.Z)) return false;
		// Prioritise a short sidestep. Choose a new notch before shifting
		// the whole dial. Never put a recess in the boss or through a pier.
		static constexpr int32 Angles[] = {3, -3, 2, -2, 4, -4, 1, -1, 5, -5, 0, 6};
		const float Base = Heading(B, P);
		float Score = MAX_flt;
		for (const float Bias : {0.f, -.65f, .65f})
		{
			for (int32 I = 0; I < UE_ARRAY_COUNT(Angles); ++I)
			{
				const float Angle = Base + Tooth * (B.Phase == 1 ? 1.f : -1.f) * Angles[I];
				const float U = FMath::Sin(Angle), V = FMath::Cos(Angle);
				const float X = P.X + Bias * U, Z = P.Z + Bias * V;
				const float GX = X + StandOffset * U, GZ = Z + StandOffset * V;
				float TestX = GX, TestZ = GZ;
				const float ToKeeper = Length(GX - B.X, GZ - B.Z);
				if (ToKeeper < B.Radius + .66f || Hot(S, GX, GZ) || S.Place(TestX, TestZ, .66f)) continue;
				if (S.Blocked(P.X, P.Z, GX, GZ) || S.Blocked(B.X, B.Z, GX, GZ)) continue;
				bool Clear = true;
				for (int32 J = 1; J < 5; ++J)
				{
					const float T = J * .20f;
					TestX = P.X + T * (GX - P.X); TestZ = P.Z + T * (GZ - P.Z);
					if (Length(TestX - B.X, TestZ - B.Z) < B.Radius + P.Radius - .01f ||
						S.Place(TestX, TestZ, P.Radius)) { Clear = false; break; }
				}
				if (!Clear) continue;
				float Cost = float(I) + FMath::Abs(Bias) * 30.f;
				for (int32 K = 0; K < Count; ++K)
				{
					if (Length(GX - Earlier[K].StandX, GZ - Earlier[K].StandZ) < 1.6f) Cost += 80.f;
					if (Shadow(P.X - Earlier[K].X, P.Z - Earlier[K].Z, Earlier[K].Yaw)) Cost += 5.f;
				}
				for (const auto& Other : S.Bodies)
					if (Other.Live() && Other.IsHero() && Other.Id != P.Id &&
						Length(Other.X - GX, Other.Z - GZ) < 1.20f) Cost += 25.f;
				if (Cost >= Score) continue;
				Best = {X, Z, Delta(Angle), GX, GZ};
				Score = Cost;
				if (Score == 0.f) return true;
			}
			if (Score < 20.f) break;
		}
		return Score < MAX_flt;
	}

	static bool Quiet(const FVigilBody& P, int32 Tick)
	{
		if (!P.IsHero() || !P.Live() || P.Y > .02f || P.FrozenUntil > Tick ||
			P.Combat.LaunchUntil > Tick || P.Combat.Reaction == Tick ||
			Length(P.Combat.PushX, P.Combat.PushZ) > .02f) return false;
		// The controller removes its axis dead zone before rotating the
		// command into world space. Only test residual magnitude here.
		if (Length(P.Input.Mx, P.Input.Mz) > .04001f ||
			Length(P.X - P.PrevX, P.Z - P.PrevZ) > .02001f) return false;
		return P.Action == TEXT("locomotion") || P.Action == TEXT("guard");
	}

	static bool InShadow(const FVigilWarning& W, const FVigilBody& P)
	{
		return Shadow(P.X - W.X, P.Z - W.Z, W.Yaw);
	}

	static bool Still(const FVigilHourHold& H, const FVigilBody& P)
	{
		return H.Fighter == P.Id && Length(H.X - P.X, H.Z - P.Z) <= .18f;
	}

	// Read final feet after collision response. Count one continuous hold
	// per person. Two players cannot add partial holds to finish a dial.
	static void Latch(const FVigilSim& S, FVigilBody& B)
	{
		const int32 Age = S.Tick - B.ActionTick;
		if (Age < Settle || Age >= Release || B.Enemy.Move != B.Action) return;
		FVigilEnemyState& AI = B.Enemy;
		if (AI.LastActive == Age) return;
		AI.LastActive = Age;
		B.Variant = 0;
		int32 Slot = 0;
		for (const FVigilBody& P : S.Bodies)
		{
			if (!P.IsHero() || Slot >= 4) continue;
			FVigilHourHold& H = AI.Holds[Slot++];
			if (!Quiet(P, S.Tick)) { H = {}; continue; }
			int32 Dial = 0, Index = 0, Selected = 0;
			for (const auto& W : S.Warnings)
			{
				if (!IsDial(W, B)) continue;
				if ((!Dial || H.Dial == W.Id) && InShadow(W, P)) { Dial = W.Id; Selected = Index; }
				++Index;
			}
			if (!Dial || Selected >= 4) { H = {}; continue; }
			if (H.Dial != Dial || !Still(H, P)) H = {P.Id, Dial, 0, P.X, P.Z};
			H.Ticks = FMath::Min(Hold, H.Ticks + 1);
			// Residual stick drift can outlast the half-second measurement.
			// Once latched, recenter only at a pace that can never travel
			// more than the allowed footprint in the next 30 ticks.
			if (H.Ticks == Hold && Length(P.X - P.PrevX, P.Z - P.PrevZ) <= .18f / Hold)
			{
				H.X = P.X; H.Z = P.Z;
			}
			const int32 Level = FMath::Max(Progress(B.Variant, Selected), H.Ticks / 2);
			const int32 Shift = 4 * Selected;
			B.Variant = (B.Variant & ~(15 << Shift)) | (Level << Shift);
		}
	}

	static int32 Witness(const FVigilSim& S, const FVigilBody& B)
	{
		for (const auto& H : B.Enemy.Holds)
		{
			if (H.Ticks < Hold) continue;
			const FVigilBody* P = S.Find(H.Fighter);
			if (!P || !Quiet(*P, S.Tick) || !Still(H, *P)) continue;
			for (const auto& W : S.Warnings)
				if (W.Id == H.Dial && IsDial(W, B) && InShadow(W, *P)) return H.Fighter;
		}
		return 0;
	}

	static void Noon(FVigilSim& S, FVigilBody& B, const FMove& M)
	{
		if (const int32 Hero = Witness(S, B))
		{
			FVigilEvent& E = S.Emit(TEXT("hourBroken"), B.Id, Hero);
			E.Id = B.Id; E.Kind = B.Kind; E.Move = M.Id; E.Material = TEXT("bronze"); E.Yaw = B.Yaw;
			E.X = B.X + .98f * FMath::Sin(B.Yaw); E.Z = B.Z + .98f * FMath::Cos(B.Yaw); E.Y = 1.42f;
			VigilCombat::KnockDown(S, B, JamTicks);
			return;
		}
		Swing(S, B, M);
		Cue(S, B, TEXT("glass"), DialRadius, 3.15f, 0);
		for (FVigilBody& P : S.Bodies)
		{
			if (!P.Live() || !P.IsHero()) continue;
			bool Safe = false, Threat = false;
			for (const auto& W : S.Warnings)
			{
				if (!IsDial(W, B)) continue;
				Safe |= InShadow(W, P);
				Threat |= OnDial(P.X - W.X, P.Z - W.Z);
			}
			if (!Safe && Threat)
				VigilCombat::Hit(S, B, P, M.Id, M.Damage, 0, Heading(B, P), true, false, 0, 0, .4f, TEXT("glass"));
		}
		ClearWarnings(S, B);
		B.Variant = 0;
	}

	static bool Begin(FVigilSim& S, FVigilBody& B, FVigilBody& P, FName Id)
	{
		const FMove* M = ById(B, Id);
		if (!M) return false;
		FDial Dials[4];
		int32 Count = 0;
		if (Id == TEXT("hour_noon"))
		{
			for (const auto& Hero : S.Bodies)
			{
				if (Count < 4 && Offer(S, B, Hero, Dials, Count, Dials[Count])) ++Count;
			}
			if (!Count) return false;
		}
		Interrupt(S, B);
		FVigilEnemyState& AI = B.Enemy;
		B.Target = AI.Target = P.Id;
		AI.Move = Id;
		for (int32& Hit : AI.LastStrike) Hit = 0;
		AI.AimLock = S.Tick + (Id == TEXT("hour_sight") ? 18 : 0);
		B.Act(S.Tick, Id, Ticks(M->WindupMs), Ticks(M->ActiveMs), Ticks(M->RecoveryMs));
		if (Id == TEXT("hour_eclipse"))
		{
			B.Phase = 2; AI.PhaseStart = S.Tick; AI.bReturnStroke = true;
			auto& E = S.Emit(TEXT("bossPhase"), B.Id);
			E.Id = B.Id; E.Kind = B.Kind; E.Phase = B.Phase;
			E.X = B.X; E.Z = B.Z;
			return true;
		}
		if (Id == TEXT("hour_noon"))
		{
			AI.SpecialReady = S.Tick + 900;
			for (auto& H : AI.Holds) H = {};
			for (int32 J = 0; J < Count; ++J)
			{
				const auto& D = Dials[J];
				Warn(S, B, Id, M->Shape, D.X, D.Z, D.Yaw, DialRadius, 0, true, S.Tick + Release, S.Tick + Settle);
			}
			return true;
		}
		if (Id == TEXT("hour_sweep") && B.Phase >= 2)
		{
			if (AI.bReturnStroke) B.Recovery = 6;
			AI.bReturnStroke = !AI.bReturnStroke;
		}
		const float Start = Sweep(Id) ? 0.f : BladeInner;
		Warn(S, B, Id, M->Shape, B.X + Start * FMath::Sin(B.Yaw), B.Z + Start * FMath::Cos(B.Yaw),
			B.Yaw, M->Reach, M->Span, false, S.Tick + B.Windup, AI.AimLock);
		return true;
	}

	static bool Brush(const FVigilBody& B, const FVigilBody& P, bool bReturn, int32 Age)
	{
		const float A = B.Yaw + SweepAngle(bReturn, Age - 1);
		const float D = B.Yaw + SweepAngle(bReturn, Age) - A;
		// Subdivide the 5.78-degree arc along with the fighter's own path.
		// At the outer tip the arc's chord error is under 0.1 mm.
		for (int32 J = Age > 0 ? 0 : 8; J <= 8; ++J)
		{
			const float T = J * .125f;
			const float X = P.PrevX + T * (P.X - P.PrevX) - B.X;
			const float Z = P.PrevZ + T * (P.Z - P.PrevZ) - B.Z;
			const float U = FMath::Sin(A + D * T), V = FMath::Cos(A + D * T);
			const float R = FMath::Clamp(X * U + Z * V, BladeInner, BladeOuter);
			if (Length(X - R * U, Z - R * V) <= P.Radius + BladeWidth + .001f) return true;
		}
		return false;
	}

	static void Strike(FVigilSim& S, FVigilBody& B, const FMove& M, int32 Age)
	{
		const bool bSweep = Sweep(M.Id);
		if (!bSweep && Age != 0) return;
		const bool bReturn = M.Id == TEXT("hour_return");
		if (!Age)
		{
			Swing(S, B, M);
			if (!bSweep) Cue(S, B, TEXT("glass"), .52f, BladeHeight, BladeOuter);
		}
		if (bSweep && Age == B.Active - 1)
			Cue(S, B, TEXT("bronze"), .48f, BladeHeight, BladeOuter, SweepAngle(bReturn, Age));
		FVigilBody Origin;
		Origin.X = Origin.PrevX = B.X + BladeInner * FMath::Sin(B.Yaw);
		Origin.Z = Origin.PrevZ = B.Z + BladeInner * FMath::Cos(B.Yaw);
		Origin.Yaw = B.Yaw;
		for (FVigilBody& P : S.Bodies)
		{
			if (!P.IsHero() || !P.Live() || AlreadyHit(B.Enemy, P.Id)) continue;
			const bool Hit = bSweep ? Brush(B, P, bReturn, Age) :
				VigilCombat::Touches(Origin, P, M.Shape, M.Reach, M.Span, 0, 0);
			if (!Hit || S.Blocked(B.X, B.Z, P.X, P.Z)) continue;
			Record(B.Enemy, P.Id);
			VigilCombat::Hit(S, B, P, M.Id, M.Damage, 0, Heading(B, P), false, false,
				.35f, bSweep ? (bReturn ? -1 : 1) : 0, BladeHeight, TEXT("bronze"));
			if (!B.Live() || B.Action != M.Id) break;
		}
	}

	static void Play(FVigilSim& S, FVigilBody& B, const FVigilBody& P, const FMove& M, int32 Age)
	{
		FVigilEnemyState& AI = B.Enemy;
		if (M.Id == TEXT("hour_noon"))
		{
			if (Age == 48 || Age == 88 || Age == 128) Cue(S, B, TEXT("bronze"), .22f, 1.42f, .98f, 0, Stars(Age));
			if (Age == Release) Noon(S, B, M);
			return;
		}
		if (M.Id == TEXT("hour_eclipse"))
		{
			if (Age == 60) Cue(S, B, TEXT("glass"), .76f, 3.15f, 0);
			return;
		}
		if (Age < B.Windup)
		{
			if (M.Id == TEXT("hour_sight") && S.Tick < AI.AimLock)
			{
				const float Before = B.Yaw;
				// The first sight teaches a straight bearing. On later distant
				// casts the keeper reads up to one tooth of sideways motion.
				// The final, visible line then stays fixed for a whole second.
				const float Direct = Heading(B, P);
				float Aim = Direct;
				if (AI.Pattern > 1 && Distance(B, P) > 5.f)
				{
					const float Lead = FMath::Atan2(P.X + P.Vx - B.X, P.Z + P.Vz - B.Z);
					Aim += FMath::Clamp(Delta(Lead - Direct), -Tooth, Tooth);
				}
				Turn(B, Aim, 135);
				if (!Room(S, B, B.Yaw, false)) B.Yaw = Before;
				for (auto& W : S.Warnings)
				{
					if (W.By != B.Id || W.Move != M.Id) continue;
					W.X = B.X + BladeInner * FMath::Sin(B.Yaw); W.Z = B.Z + BladeInner * FMath::Cos(B.Yaw);
					W.Yaw = B.Yaw;
				}
			}
			return;
		}
		if (Age < B.Windup + B.Active) Strike(S, B, M, Age - B.Windup);
	}

	static void Step(FVigilSim& S, FVigilBody& B, FVigilBody& P, int32 Age)
	{
		FVigilEnemyState& AI = B.Enemy;
		const FMove* Active = ById(B, AI.Move);
		if (Age < B.Duration())
		{
			if (Active) Play(S, B, P, *Active, Age);
			return;
		}
		if (Active && Active->Id == TEXT("hour_sweep") && B.Recovery == 6)
		{
			Begin(S, B, P, TEXT("hour_return"));
			return;
		}
		if (B.Action == TEXT("staggered")) B.Stagger = 0;
		if (Active)
		{
			const bool bSight = Active->Id == TEXT("hour_sight");
			Interrupt(S, B);
			AI.Ready = S.Tick + (bSight ? 54 : 24);
		}
		if (B.Phase == 1 && B.Hp <= .5f * B.MaxHp)
		{
			Begin(S, B, P, TEXT("hour_eclipse"));
			return;
		}
		if (B.Phase == 2 && B.Phases >= 3 && B.Hp <= .2f * B.MaxHp)
		{
			B.Phase = 3; AI.bReturnStroke = true;
			auto& E = S.Emit(TEXT("bossPhase"), B.Id);
			E.Id = B.Id; E.Kind = B.Kind; E.Phase = B.Phase; E.X = B.X; E.Z = B.Z;
		}
		if (B.Action != TEXT("locomotion")) B.Act(S.Tick, TEXT("locomotion"));
		const FHost& Host = VigilMonsters::Find(B.Kind);
		const float Speed = MaxSpeed(B, Host, S.Tick);
		const float D = Distance(B, P), Facing = Heading(B, P);
		const bool bClear = !S.Blocked(B.X, B.Z, P.X, P.Z);
		if (AI.bMakingRoom)
		{
			// A step toward the target would pin the gnomon inside the
			// arcade again. Keep walking inward until it can extend.
			if (D < 5.f && !Room(S, B, Facing, false))
			{
				const float Inward = FMath::Atan2(-B.X, -B.Z);
				Steer(S, B, Host, Inward, Inward, Speed);
				return;
			}
			AI.bMakingRoom = false;
		}
		const bool bReady = S.Tick >= AI.Ready && D <= 14.f && bClear;
		if (bReady && FMath::Abs(Delta(Facing - B.Yaw)) <= 7.f * Rad)
		{
			if (Length(B.Vx, B.Vz) > Host.Acceleration * 1.8f / Hz && B.Combat.Pinned <= S.Tick)
			{
				Steer(S, B, Host, Facing, Facing, 0);
				return;
			}
			B.Yaw = Facing;
			if (AI.Pattern && S.Tick >= AI.SpecialReady && S.Tick >= B.Combat.Resist && Begin(S, B, P, TEXT("hour_noon"))) return;
			const bool bClose = D <= 3.65f;
			const bool bBlade = bClose && Room(S, B, Facing, true);
			if (bBlade || Room(S, B, Facing, false))
			{
				const bool bAim = !bBlade || (B.Phase == 2 && !AI.bReturnStroke && AI.Pattern % 3 == 1);
				if (B.Phase == 3) AI.bReturnStroke = true;
				++AI.Pattern;
				Begin(S, B, P, bAim ? TEXT("hour_sight") : TEXT("hour_sweep"));
				return;
			}
			// Let the brass arm unfold before attacking near the arcade.
			const float Inward = FMath::Atan2(-B.X, -B.Z);
			Steer(S, B, Host, Inward, Inward, Speed);
			AI.bMakingRoom = true;
			return;
		}
		const float Rate = bClear ? Speed * Sat((D - 2.55f) / 1.3f) : Speed;
		Steer(S, B, Host, Facing, Facing, Rate);
	}
}
