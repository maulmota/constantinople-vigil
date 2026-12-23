#include "VigilEnemies.h"

#include "VigilArena.h"
#include "VigilCombat.h"
#include "VigilDeck.h"
#include "VigilHour.h"
#include "VigilKeeper.h"
#include "VigilMonsters.h"
#include "VigilSim.h"
#include "VigilSkills.h"

namespace VigilEnemies
{
	using VigilMonsters::FHost;
	using VigilMonsters::FMove;

	static constexpr float Hz = 60.f;
	static constexpr float Rad = UE_PI / 180.f;
	static constexpr float NearLane = 4.f;
	static constexpr float BindLength = 4.f;
	static constexpr float LinkRadius = .18f;
	static constexpr int32 TokenRest = 39;
	static constexpr int32 Reposition = 63;

	static int32 Ticks(int32 Ms) { return FMath::Max(1, (Ms * 60 + 500) / 1000); }
	static float Length(float X, float Z) { return FMath::Sqrt(X * X + Z * Z); }
	static float Distance(const FVigilBody& A, const FVigilBody& B) { return Length(A.X - B.X, A.Z - B.Z); }
	static float Heading(const FVigilBody& A, const FVigilBody& B) { return FMath::Atan2(B.X - A.X, B.Z - A.Z); }
	static float Delta(float Angle) { return FMath::UnwindRadians(Angle); }
	static float Sat(float V) { return FMath::Clamp(V, 0.f, 1.f); }
	static float Side(const FVigilBody& B) { return (B.Id & 1) ? 1.f : -1.f; }

	static int32 LostHeads(int32 Mask)
	{
		return (Mask & 1) + ((Mask >> 1) & 1) + ((Mask >> 2) & 1) + ((Mask >> 3) & 1);
	}
	static bool LooseHorse(const FVigilBody& B) { return B.Kind == TEXT("quadriga") && LostHeads(B.Variant) >= 3; }

	// The three low sections form a continuous seven-metre target with the
	// flared car. Head contacts originate at the four cracked bronze bridles,
	// within reach of a weapon. Elevated shots can catch the muzzles as well.
	struct FSurface
	{
		float X, Z, R, Height;
		int32 Region;
	};
	enum class EContact : uint8 { Low, High, Floor, Structure };
	struct FTeam
	{
		FSurface Parts[24];
		int32 Count = 0;
		FTeam(const FVigilBody& B, EContact Type = EContact::Low)
		{
			const float U = FMath::Sin(B.Yaw), V = FMath::Cos(B.Yaw);
			const bool bFree = LooseHorse(B);
			const float Scale = bFree ? .8f : 1.f;
			const auto Section = [&](float X, float Z, float R, float Height, int32 Region)
			{
				Parts[Count++] = {B.X + Scale * (X * V + Z * U), B.Z + Scale * (Z * V - X * U),
					R * Scale, Height * Scale, Region};
			};
			for (int32 I = 0; I < 4; ++I)
			{
				if (B.Variant & (1 << I)) continue;
				const float S = (I & 1) ? 1.f : -1.f;
				const bool bOuter = I < 2;
				Section(bFree ? 0.f : S * (bOuter ? .735f : .233f), bOuter && !bFree ? 1.355f : 1.565f, bOuter ? .34f : .277f,
					bOuter ? 2.49f : 2.555f, I);
				const bool bLowHead = B.Action == TEXT("staggered") || B.Action == TEXT("chariot_charge");
				if (Type == EContact::Structure)
				{
					// Full envelope sampled from the exported poses. Braking at
					// the idle muzzle would bury the lower jaw during the crash.
					Section(S * (bFree ? .06f : bOuter ? 1.12f : .28f), 1.98f, .59f, 3.2f, I);
					if (bFree) Section(0, 2.78f, .98f, 3.1f, I);
					else if (bOuter) Section(S * 1.54f, 2.52f, .75f, 3.1f, I);
					else Section(S * .51f, 2.74f, .70f, 3.6f, I);
				}
				else if (Type == EContact::High || (Type == EContact::Low && B.Action == TEXT("staggered")))
				{
					const float H = bOuter ? 3.23f : 3.69f;
					const float AdvanceZ = bLowHead ? .23f : 0.f;
					Section(S * (bFree ? .08f : bOuter ? 1.12f : .28f), (bOuter && bFree ? 2.15f : 1.94f) + AdvanceZ, .39f, H, I);
					Section(S * (bFree ? .14f : bOuter ? 1.54f : .36f), (bOuter && bFree ? 2.85f : 2.52f) + AdvanceZ,
						bLowHead ? .41f : .31f, H - .26f, I);
				}
			}
			Section(0, .75f, .953f, 1.73f, 4);
			Section(0, -.08f, .858f, 1.54f, 4);
			Section(0, -1.05f, .911f, 1.61f, 4);
			if (bFree)
			{
				// The exposed bronze tail needs clearance but is no longer
				// an armoured axle or a surface that can take weapon damage.
				if (Type == EContact::Structure) Section(0, -2.55f, .63f, 2.f, 4);
				return;
			}
			Section(0, -2.19f, 1.12f, 1.94f, 5);
			Section(0, -3.19f, 1.026f, 2.02f, 5);
			for (float S : {-1.f, 1.f})
			{
				Section(S * 1.255f, -2.543f, .64f, 1.238f, 5);
				Section(S * 1.851f, -2.543f, .246f, 1.238f, 5);
			}
		}
	};

	// The body origin alone cannot stop a wheel or raised muzzle from
	// entering a column as the team turns. Project the worst overlap first,
	// preserving the rig as a single rigid footprint. A scrape behind the
	// axle corrects placement but never earns a charge stun.
	struct FClearance
	{
		bool bBraked = false;
		bool bPier = false;
	};

	static FClearance FitTeam(FVigilSim& Sim, FVigilBody& B)
	{
		FClearance Contact;
		if (FMath::Abs(B.X) < 5.5f && FMath::Abs(B.Z) < 15.f && Sim.Fields.IsEmpty()) return Contact;
		const float U = FMath::Sin(B.Yaw), V = FMath::Cos(B.Yaw);
		const FTeam Team(B, EContact::Structure);
		const float X = B.X, Z = B.Z;
		for (int32 Pass = 0; Pass < 12; ++Pass)
		{
			float Best = 1.e-8f, DX = 0, DZ = 0;
			for (int32 I = 0; I < Team.Count; ++I)
			{
				const FSurface& P = Team.Parts[I];
				const float AX = P.X + B.X - X, AZ = P.Z + B.Z - Z;
				float PX = AX, PZ = AZ;
				if (!Sim.Place(PX, PZ, P.R)) continue;
				const float CX = PX - AX, CZ = PZ - AZ;
				const float D2 = CX * CX + CZ * CZ;
				if (D2 < 1.e-8f) continue;
				if (P.Region != 5 && U * CX + V * CZ < -.12f * FMath::Sqrt(D2))
				{
					Contact.bBraked = true;
					const float K = (P.R + .04f) / FMath::Sqrt(D2);
					Contact.bPier |= Sim.Blocked(PX, PZ, PX - CX * K, PZ - CZ * K);
				}
				if (D2 > Best) { Best = D2; DX = CX; DZ = CZ; }
			}
			if (DX == 0 && DZ == 0) break;
			B.X += DX; B.Z += DZ;
			// The horse can enter an arcade bay end-on, then try to turn
			// across opposing column normals. An attached wheel can also
			// reach the bay with the origin almost four metres further in.
			// A small shift towards the nave breaks alternating projections.
			if (Pass >= 3 && FMath::Abs(B.X) > 10.5f && Best > .000025f)
				B.X += (B.X > 0 ? -1.f : 1.f) * FMath::Min(.18f, FMath::Sqrt(Best));
			Sim.Place(B.X, B.Z, B.Radius);
		}
		if (B.X != X || B.Z != Z)
		{
			for (FVigilWarning& W : Sim.Warnings)
			{
				if (W.By != B.Id) continue;
				W.X = B.X; W.Z = B.Z;
			}
		}
		return Contact;
	}

	static void Candidate(FVigilBody& B, const FSurface& Part, float SX, float SZ)
	{
		const float D = FMath::Max(.0001f, Length(SX - Part.X, SZ - Part.Z));
		B.Enemy.PendingRegion = Part.Region;
		B.Enemy.ImpactX = Part.X + (SX - Part.X) * Part.R / D;
		B.Enemy.ImpactZ = Part.Z + (SZ - Part.Z) * Part.R / D;
		B.Enemy.ImpactY = FMath::Max(.48f, Part.Height - (B.Action == TEXT("staggered") ? .48f : 0.f));
	}

	bool HitRegion(FVigilSim& Sim, const FVigilBody& A, FVigilBody& B, FName Shape,
		float Reach, float Span, int32 Travel, int32 Age)
	{
		B.Enemy.PendingRegion = -1;
		if (B.Kind != TEXT("quadriga"))
			return VigilCombat::Touches(A, B, Shape, Reach, Span, Travel, Age) && !Sim.Blocked(A.X,A.Z,B.X,B.Z);
		const FTeam Team(B);
		float Best = MAX_flt;
		FVigilBody Probe;
		const float U = FMath::Sin(A.Yaw), V = FMath::Cos(A.Yaw);
		for (int32 I = 0; I < Team.Count; ++I)
		{
			const FSurface& P = Team.Parts[I];
			Probe.X = P.X; Probe.Z = P.Z; Probe.Radius = P.R;
			Probe.PrevX = P.X + B.PrevX - B.X;
			Probe.PrevZ = P.Z + B.PrevZ - B.Z;
			if (!VigilCombat::Touches(A, Probe, Shape, Reach, Span, Travel, Age)) continue;
			const float X = P.X - A.X, Z = P.Z - A.Z;
			const float Aim = Shape == TEXT("ring") ? 0.f : FMath::Abs(X * V - Z * U);
			const float Score = Length(X,Z) - P.R + .64f * Aim;
			if (Score >= Best || Sim.Blocked(A.X, A.Z, P.X, P.Z)) continue;
			Best = Score;
			Candidate(B, P, A.X, A.Z);
		}
		return B.Enemy.PendingRegion >= 0;
	}

	float ShotRegion(FVigilBody& B, float AX, float AZ, float BX, float BZ, float R, float Height)
	{
		B.Enemy.PendingRegion = -1;
		const FTeam Team(B, Height > 2.43f ? EContact::High : EContact::Low);
		const float MX = B.X - B.PrevX, MZ = B.Z - B.PrevZ;
		const float DX = BX - AX - MX, DZ = BZ - AZ - MZ;
		const float A = DX * DX + DZ * DZ;
		float First = MAX_flt;
		for (int32 I = 0; I < Team.Count; ++I)
		{
			const FSurface& P = Team.Parts[I];
			const float X = AX - P.X + MX, Z = AZ - P.Z + MZ;
			const float C = X * X + Z * Z - FMath::Square(R + P.R);
			const float Dot = X * DX + Z * DZ;
			const float Disc = Dot * Dot - A * C;
			if (C > 0 && (A <= 1.e-8f || Dot >= 0 || Disc < 0)) continue;
			const float T = C <= 0 ? 0.f : (-Dot - FMath::Sqrt(Disc)) / A;
			if (T >= First || T > 1) continue;
			First = T;
			Candidate(B, P, AX + T * DX + MX, AZ + T * DZ + MZ);
			B.Enemy.ImpactX -= (1.f - T) * MX;
			B.Enemy.ImpactZ -= (1.f - T) * MZ;
		}
		return First;
	}

	static void Turn(FVigilBody& B, float To, float Degrees)
	{
		const float D = Delta(To - B.Yaw);
		const float Step = Degrees * Rad / Hz;
		B.Yaw = Delta(B.Yaw + (FMath::Abs(D) > UE_PI - .0002f ? Step : FMath::Clamp(D, -Step, Step)));
	}

	static bool Advance(FVigilSim& Sim, FVigilBody& B, float Yaw, float Amount)
	{
		return Sim.Move(B, FMath::Sin(Yaw) * Amount, FMath::Cos(Yaw) * Amount);
	}

	int32 Cost(FName Kind) { return VigilMonsters::Find(Kind).Cost; }
	FName Material(FName Kind) { return VigilMonsters::Find(Kind).Material; }
	bool IsBoss(FName Kind) { return VigilMonsters::Find(Kind).bBoss; }
	float Mass(FName Kind) { return VigilMonsters::Find(Kind).Mass; }

	void Init(FVigilBody& B)
	{
		const FHost& Spec = VigilMonsters::Find(B.Kind);
		B.Name = Spec.Name;
		B.Hp = B.MaxHp = Spec.Health;
		B.MaxStagger = Spec.Stagger;
		B.Radius = Spec.Radius;
		B.Height = Spec.Height;
		B.Enemy = FVigilEnemyState();
		B.Phase = 1;
		B.Phases = Spec.bBoss ? 2 : 1;
	}

	static TConstArrayView<FMove> Moves(const FVigilBody& B)
	{
		return B.Kind == TEXT("echo")
			? VigilMonsters::Reflection(B.EchoOf, B.Build.WeaponSet) : VigilMonsters::Find(B.Kind).Moves;
	}

	static const FMove* ById(const FVigilBody& B, FName Action)
	{
		if (!Action.IsNone())
			for (const FMove& M : Moves(B))
				if (M.Id == Action) return &M;
		return nullptr;
	}

	// The Oarsman's lunge and the Hound's leap stay mobile after impact.
	// A hit cancels forward travel, but does not plant the actor in a crowd.
	static bool RunningStrike(FName Id)
	{
		return Id == TEXT("lunge") || Id == TEXT("leap");
	}

	bool Locked(const FVigilBody& B, int32 Tick)
	{
		if (B.Combat.ExecutionOwner || B.Action == TEXT("execute")) return true;
		if (B.Enemy.Move.IsNone() || B.Enemy.AimLock == 0 || Tick < B.Enemy.AimLock) return false;
		if (B.Action == TEXT("foundry_toll")) return Tick < B.ActionTick + B.Duration();
		if (B.Kind == TEXT("keeper")) return B.Enemy.Name.Id || Tick <= B.ActionTick + B.Duration();
		if (B.Kind == TEXT("horologist")) return Tick < B.ActionTick + B.Duration() + (B.Recovery == 6 ? 1 : 0);
		if (B.Kind == TEXT("sounder") && B.Recovery == 6) return Tick <= B.ActionTick + B.Duration();
		return Tick < B.ActionTick + B.Windup + (B.Enemy.Dash > 0 || RunningStrike(B.Action) ? 0 : B.Active);
	}

	// A near target gets a small preference over constantly switching subjects.
	// Once a wind-up is visible it keeps its original target while that hero lives.
	static FVigilBody* Acquire(FVigilSim& Sim, const FVigilBody& B)
	{
		// Each Echo duels its own original. If the player falls, the
		// remaining living heroes can still draw it away from the body.
		if (B.Kind == TEXT("echo") && B.Enemy.Owner && B.Enemy.Move.IsNone())
			if (FVigilBody* Original = Sim.Find(B.Enemy.Owner); Original && Original->Live()) return Original;
		FVigilBody* Focus = nullptr;
		float Best = MAX_flt;
		// After the marked player falls, the anchor can pull multiple
		// survivors flush against the same radius. Resolve floating-point
		// ties by party order instead of jumping between their feet.
		const float Tie = Sim.Original && B.Action == TEXT("anchor") ? .00001f : 0.f;
		for (FVigilBody& P : Sim.Bodies)
		{
			if (!P.IsHero() || !P.Live()) continue;
			const bool bHeld = P.Id == B.Enemy.Target;
			if (bHeld && !B.Enemy.Move.IsNone()) return &P;
			const float Score = Distance(P, B) - (bHeld ? .65f : 0.f);
			if (Score < Best - Tie)
			{
				Focus = &P;
				Best = Score;
			}
		}
		return Focus;
	}

	// A draw reserves its estimated arrival at the victim, not its release tick.
	// A released arrow keeps that reservation even if the archer is interrupted.
	static bool Crossfire(const FVigilSim& Sim, const FVigilBody& B, const FVigilBody& P)
	{
		const auto Arrive = [&P](const FVigilBody& Archer, int32 Release)
		{
			const float Gap = Distance(P, Archer) - FMath::Min(Archer.Radius, .47f) - .25f - P.Radius;
			return Release + FMath::Max(0, FMath::CeilToInt(Gap * Hz / 19.f) - 1);
		};
		const int32 Candidate = Arrive(B, Sim.Tick + Ticks(950));
		for (const FVigilBody& Other : Sim.Bodies)
		{
			if (Other.Id == B.Id || !Other.Live() || Other.Action != TEXT("arrow") ||
				Other.Enemy.Target != P.Id || Other.Enemy.bReleased) continue;
			if (FMath::Abs(Candidate - Arrive(Other, Other.ActionTick + Other.Windup)) <= 10) return true;
		}
		for (const FVigilShot& Shot : Sim.Shots)
		{
			if (Shot.Friendly || Shot.Kind != TEXT("cinder_arrow") || Shot.Combat.Target != P.Id) continue;
			const float Speed = Shot.Combat.Speed;
			if (Speed <= .001f) continue;
			const float DX = P.X - Shot.X, DZ = P.Z - Shot.Z;
			const float Along = (DX * Shot.Vx + DZ * Shot.Vz) / Speed;
			const float Offset = (DX * Shot.Vz - DZ * Shot.Vx) / Speed;
			const float R = Shot.Combat.Radius + P.Radius;
			if (Along <= 0 || FMath::Abs(Offset) > R) continue;
			const float Gap = Along - FMath::Sqrt(FMath::Max(0.f, R * R - Offset * Offset));
			if (Gap > Shot.Combat.Left) continue;
			const int32 Due = Sim.Tick + FMath::Max(0, FMath::CeilToInt(Gap * Hz / Speed) - 1);
			if (FMath::Abs(Candidate - Due) <= 10) return true;
		}
		return false;
	}

	static float MaxSpeed(const FVigilBody& B, const FHost& Spec, int32 Tick)
	{
		if (B.Kind == TEXT("echo") && B.Combat.Haste > Tick) return 1.2f * Spec.Speed;
		if (B.Kind == TEXT("quadriga"))
			return Spec.Speed + (LooseHorse(B) ? 2.f : .48f * LostHeads(B.Variant));
		return Spec.Speed;
	}

	// The body drives its own gait. Drowned drag a foot, bronze plants before
	// turning, archers stop and start, hounds need room to turn their shoulders.
	static void Steer(FVigilSim& Sim, FVigilBody& B, const FHost& Spec, float Angle, float Facing, float Speed)
	{
		const float Phase = float((Sim.Tick + 13 * B.Id) % Spec.Period) / Spec.Period;
		const float Beat = FMath::Sin(2 * UE_PI * Phase);
		const float Top = MaxSpeed(B, Spec, Sim.Tick);
		float Rate = Spec.Turn;
		const bool bHound = B.Kind == TEXT("gilt_hound");
		if (B.Kind == TEXT("drowned_oarsman")) Speed *= .8f + .2f * Beat;
		else if (B.Kind == TEXT("bronze_sentinel"))
		{
			Rate *= .16f + .84f * Beat * Beat;
			Speed *= .78f + .22f * Beat * Beat;
		}
		else if (B.Kind == TEXT("chain_warden")) Speed *= .85f + .15f * Beat;
		else if (B.Kind == TEXT("cinder_archer") && Phase > .68f) Speed = 0;
		else if (B.Kind == TEXT("quadriga"))
		{
			if (LooseHorse(B))
			{
				Rate *= 1.5f;
				Angle += .32f * Beat;
			}
			else
			{
				// The missing outside neck pulls the running line sideways.
				// Losing an inner neck changes how the team plants and turns.
				Angle += ((B.Variant & 1 ? 1.f : 0.f) - (B.Variant & 2 ? 1.f : 0.f)) * .23f;
				if (B.Variant & 4) Rate *= 1.35f;
				if (B.Variant & 8) Speed *= .84f + .16f * Beat;
			}
		}
		float X = FMath::Sin(Angle) * Speed, Z = FMath::Cos(Angle) * Speed;
		for (const FVigilBody& Other : Sim.Bodies)
		{
			if (B.Id == Other.Id || Other.IsHero() || !Other.Live()) continue;
			const float DX = B.X - Other.X, DZ = B.Z - Other.Z;
			const float Gap = B.Radius + Other.Radius + .68f;
			const float D2 = DX * DX + DZ * DZ;
			if (D2 < 1.e-8f || D2 >= Gap * Gap) continue;
			const float D = FMath::Sqrt(D2);
			const float Force = .86f * Top * FMath::Square((Gap - D) / .68f) / D;
			X += DX * Force;
			Z += DZ * Force;
		}
		Angle = FMath::Atan2(X, Z);
		Speed = FMath::Min(Top, Length(X, Z));
		// The arcade and the Empress's columns need a look-ahead steer. Never
		// change a committed strike to squeeze around a newly obstructed lane.
		if (FMath::Abs(B.X) > 8 || !Sim.Fields.IsEmpty())
		{
			static constexpr int32 Turns[] = {0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5};
			for (int32 I : Turns)
			{
				const float Candidate = Angle + I * 30.f * Rad;
				float TestX = B.X + 1.2f * FMath::Sin(Candidate);
				float TestZ = B.Z + 1.2f * FMath::Cos(Candidate);
				if (Sim.Place(TestX, TestZ, B.Radius) || Sim.Blocked(B.X, B.Z, TestX, TestZ)) continue;
				Angle = Candidate;
				break;
			}
		}
		if (bHound && Speed > .2f) Facing = Angle;
		Turn(B, Facing, Rate);
		if (bHound)
		{
			Speed *= FMath::Max(0.f, FMath::Cos(Angle - B.Yaw));
			Angle = B.Yaw;
		}
		else if (B.Kind != TEXT("cinder_archer") && FMath::Cos(Angle - B.Yaw) < 0) Speed *= .35f;
		if (B.Combat.Soaked > Sim.Tick) Speed *= .85f;
		Speed *= Sat(1 - B.Combat.Slow);
		if (B.Combat.Pinned > Sim.Tick) return;
		const float Cap = FMath::Min(1.f, Top / FMath::Max(.001f, Length(B.Vx, B.Vz)));
		const float VX = B.Vx * Cap, VZ = B.Vz * Cap;
		const float DX = FMath::Sin(Angle) * Speed - VX, DZ = FMath::Cos(Angle) * Speed - VZ;
		const float Fraction = FMath::Min(1.f, Spec.Acceleration / (Hz * FMath::Max(.001f, Length(DX, DZ))));
		Sim.Move(B, (VX + DX * Fraction) / Hz, (VZ + DZ * Fraction) / Hz);
	}

	struct FLampSite { float X, Z; };
	static constexpr FLampSite Lamps[] =
	{
		{-7.5f, 15}, {7.5f, 15}, {-10.5f, 5}, {0, 9}, {10.5f, 5}, {-5, 0},
		{5, 0}, {-10.5f, -5}, {0, -9}, {10.5f, -5}, {-7.5f, -15}, {7.5f, -15}
	};

	static void Impact(FVigilSim& Sim, const FVigilBody& B, FName Surface, float X, float Z, float Radius,
		FName Cue = NAME_None)
	{
		FVigilEvent& E = Sim.Emit(TEXT("impact"), B.Id);
		E.X = X; E.Z = Z; E.Radius = Radius;
		E.Material = Surface; E.Move = Cue.IsNone() ? B.Action : Cue; E.Yaw = B.Yaw;
	}

	static void Warn(FVigilSim& Sim, const FVigilBody& B, FName Action, FName Shape,
		float X, float Z, float Yaw, float Reach, float Span, bool bRed, int32 Lands, int32 Lock)
	{
		if (Shape.IsNone()) return;
		FVigilWarning& W = Sim.Warnings.AddDefaulted_GetRef();
		W.Id = Sim.CueId();
		W.By = B.Id; W.Tick = Sim.Tick; W.Move = Action;
		W.Lands = Lands; W.AimLockTick = Lock;
		W.Shape = Shape; W.Red = bRed;
		W.X = X; W.Z = Z; W.Yaw = Yaw;
		if (Shape == TEXT("line")) { W.Length = Reach; W.Width = Span; }
		else { W.Radius = Reach; W.Angle = Span; }
		FVigilEvent& E = Sim.Emit(TEXT("telegraph"), B.Id, B.Target);
		E.Id = W.Id; E.Move = Action; E.Kind = Shape;
		E.X = X; E.Z = Z; E.Yaw = Yaw; E.Radius = Reach;
	}

#include "VigilSounder.inl"

	static void ClearWarnings(FVigilSim& Sim, const FVigilBody& B)
	{
		// A released Water chord or inscribed page stays on the ground.
		// An interrupted cast must leave no warning for an unwritten page.
		const bool bDead = !B.Live();
		const int32 Id = B.Id;
		if (Sim.Warnings.RemoveAll([Id, bDead, &Sim](const FVigilWarning& W)
			{
				if (W.By != Id) return false;
				if (bDead) return true;
				if (W.Move == TEXT("undertow_echo")) return false;
				if (W.Move == TEXT("keeper_oil"))
					return !Sim.Fields.ContainsByPredicate([&W](const FVigilField& F)
						{ return F.Id == W.Id && F.By == W.By && F.Kind == W.Move; });
				if (W.Move != TEXT("illuminate")) return true;
				return !Sim.Fields.FindByPredicate([&W](const FVigilField& F)
					{ return F.By == W.By && F.Kind == W.Move && F.Until == W.Lands && F.Combat.bHostile; });
			}))
			Sim.Emit(TEXT("telegraphEnd"), Id);
		// Death can occur inside the field iterator. Retire the record on
		// its next pass without changing the array while it is in use.
		if (bDead && B.Kind == TEXT("echo"))
			for (FVigilField& F : Sim.Fields)
				if (F.By == Id && F.Combat.bHostile && (F.Kind == TEXT("water_echo") || F.Kind == TEXT("illuminate")))
					F.End = F.Until = Sim.Tick;
		if (bDead && B.Kind == TEXT("sounder"))
			for (FVigilField& F : Sim.Fields)
				if (F.By == Id && (Sounder::Paired(F.Kind) || F.Kind == TEXT("sounder_breaker")))
					F.End = F.Until = Sim.Tick;
	}

	static void SetAnchor(FVigilSim& Sim, FVigilBody& B, float Health, bool bBroken)
	{
		B.Enemy.Anchor = Health;
		FVigilEvent& E = Sim.Emit(TEXT("anchor"), B.Id);
		E.Id = B.Id; E.X = B.X; E.Z = B.Z; E.Yaw = B.Yaw;
		E.On = Health > 0; E.Broken = bBroken;
	}

	static void ReturnLamp(FVigilSim& Sim, FVigilBody& B)
	{
		FVigilEnemyState& AI = B.Enemy;
		if (AI.bLampTaken && AI.Lamp >= 0)
		{
			if (!(VigilKeeper::LockedLamps(Sim) & (1 << AI.Lamp)))
			{
				Sim.Lamps |= 1 << AI.Lamp;
				Impact(Sim, B, TEXT("gold"), Lamps[AI.Lamp].X, Lamps[AI.Lamp].Z, 2.2f);
			}
			AI.Lamp = -1;
			AI.bLampTaken = false;
		}
	}

	namespace Keeper { static void Cancel(FVigilSim& S, FVigilBody& B); }

	void Interrupt(FVigilSim& Sim, FVigilBody& B)
	{
		FVigilEnemyState& AI = B.Enemy;
		ClearWarnings(Sim, B);
		if (B.Kind == TEXT("horologist")) B.Variant = 0;
		if (B.Kind == TEXT("keeper")) Keeper::Cancel(Sim, B);
		if (AI.Anchor > 0) SetAnchor(Sim, B, 0, false);
		if (!B.Live()) ReturnLamp(Sim, B);
		AI.AimLock = 0;
		AI.EruptAt = 0;
		AI.TwinAt = 0;
		AI.LastActive = -1;
		AI.bReleased = false;
		AI.Dash = 0;
		AI.Move = NAME_None;
		B.Y = 0;
	}

	static void RimCue(FVigilSim& Sim, const FVigilBody& B, FName Type, int32 Striker = 0)
	{
		FVigilEvent& E = Sim.Emit(Type, B.Id, Striker);
		E.Id = B.Id; E.Kind = B.Kind; E.Move = TEXT("foundry_echo"); E.Material = TEXT("bronze");
		E.X = B.X; E.Y = 1.3f; E.Z = B.Z; E.Yaw = B.Yaw; E.Radius = B.Radius;
	}

	// The flared lower lip encloses the whole torso at ordinary weapon
	// height. A direct weapon contact from any side can catch its rebound.
	// Opening and closing are tied to the visible animation clock.
	void AnswerBell(FVigilSim& Sim, const FVigilBody& Striker, FVigilBody& Bell)
	{
		if (!Bell.Live() || Bell.Action != TEXT("foundry_echo") || Bell.Enemy.Move != Bell.Action ||
			Sim.Tick < Bell.ActionTick || Sim.Tick >= Bell.ActionTick + Bell.Windup || Bell.Combat.ExecutionOwner) return;
		VigilCombat::KnockDown(Sim, Bell, Ticks(2200));
		if (Bell.Action == TEXT("staggered")) RimCue(Sim, Bell, TEXT("bellSilenced"), Striker.Id);
	}

	void Strain(FVigilSim& Sim, FVigilBody& Boss, float Damage)
	{
		if (Boss.Enemy.Anchor <= 0 || Damage <= 0) return;
		Boss.Enemy.Anchor = FMath::Max(0.f, Boss.Enemy.Anchor - Damage);
		if (Boss.Enemy.Anchor > 0) return;
		SetAnchor(Sim, Boss, 0, true);
		VigilCombat::KnockDown(Sim, Boss, Ticks(4000));
	}

	void ModifyHit(FVigilSim& Sim, FVigilBody& B, float& Damage, float& Stagger, bool Heavy)
	{
		if (B.Enemy.bShrouded)
		{
			Damage *= .65f;
			Stagger *= .8f;
		}
		if (B.Kind == TEXT("marble_mourner") && B.Enemy.bWatching && Heavy)
		{
			Stagger *= 2;
			Damage *= 1.25f;
		}
		if (B.Trait == TEXT("oiled") && Damage > 0 && Sim.Tick >= B.Enemy.SpecialReady)
		{
			B.Enemy.SpecialReady = Sim.Tick + 120;
			VigilCombat::Apply(Sim, B, TEXT("burning"));
		}
		// The first campaign strains a link by the final, rounded hit.
		if (!Sim.Original && B.Kind == TEXT("chain_warden")) Strain(Sim, B, Damage);
		if (B.Kind == TEXT("quadriga"))
		{
			FVigilEnemyState& AI = B.Enemy;
			AI.ImpactRegion = AI.PendingRegion;
			AI.PendingRegion = -1;
			if (AI.ImpactRegion >= 0 && AI.ImpactRegion < 4)
			{
				const int32 Head = AI.ImpactRegion;
				Damage *= Heavy ? 1.22f : 1.13f;
				AI.Wear[Head] += Damage;
				AI.LastHead = Head;
			}
			if (AI.ImpactRegion == 5)
			{
				// The car is armoured, but force on its axle buckles the team.
				Damage *= .83f;
				Stagger *= Heavy ? 2.f : 1.55f;
			}
		}
		if (B.Kind == TEXT("echo") && B.Phase > 1 && Heavy && B.Action == TEXT("locomotion"))
		{
			// A committed blow catches a reflection as it tries to imitate the player.
			Stagger *= 1.35f;
		}
	}

	// Test the same taut four-metre segment that the animated chain occupies.
	// A direct body hit already strains the anchor and must not count twice.
	bool ChainContact(const FVigilSim& Sim, const FVigilBody& A, const FVigilBody& B, FName Shape,
		float Reach, float WidthOrDegrees, int32 Travel, int32 Age, FVigilBody& Probe)
	{
		if (B.Enemy.Anchor <= 0 || !B.Live() || B.Action != TEXT("anchor")) return false;
		const int32 Count = FMath::CeilToInt(BindLength / LinkRadius);
		const float DX = FMath::Sin(B.Yaw) * BindLength / Count;
		const float DZ = FMath::Cos(B.Yaw) * BindLength / Count;
		Probe.Radius = LinkRadius;
		for (int32 I = Count; I >= 0; --I)
		{
			Probe.X = Probe.PrevX = B.X + I * DX;
			Probe.Z = Probe.PrevZ = B.Z + I * DZ;
			if (VigilCombat::Touches(A, Probe, Shape, Reach, WidthOrDegrees, Travel, Age)
				&& !Sim.Blocked(A.X, A.Z, Probe.X, Probe.Z)) return true;
		}
		return false;
	}

	bool HitChain(FVigilSim& Sim, const FVigilBody& A, FVigilBody& B, FName Shape,
		float Reach, float WidthOrDegrees, int32 Travel, int32 Age, float Damage)
	{
		FVigilBody Probe;
		if (!ChainContact(Sim, A, B, Shape, Reach, WidthOrDegrees, Travel, Age, Probe)) return false;
		const float Amount = FMath::Min(B.Enemy.Anchor, FMath::Max(1.f, FMath::RoundToFloat(Damage)));
		FVigilEvent& E = Sim.Emit(TEXT("hit"), A.Id, B.Id);
		E.Move = A.Action; E.Damage = Amount; E.Material = TEXT("bronze");
		E.Weight = Amount >= 20 ? TEXT("heavy") : TEXT("light");
		E.X = Probe.X; E.Z = Probe.Z; E.Y = LinkRadius;
		E.Dx = FMath::Sin(A.Yaw); E.Dz = FMath::Cos(A.Yaw);
		Strain(Sim, B, Amount);
		return true;
	}

	static bool AimedAtFloor(FName Id)
	{
		return Id == TEXT("column") || Id == TEXT("rain") || Id == TEXT("raise_dome") || Id == TEXT("illuminate");
	}

	static bool BellNote(FName Id)
	{
		return Id == TEXT("foundry_toll") || Id == TEXT("foundry_echo");
	}

	static int32 AdditionalRays(const FVigilBody& B, FName Id)
	{
		if (Id == TEXT("shipbreaker") || BellNote(Id)) return 1;
		if (Id == TEXT("vein") && B.Variant == 0) return B.Phase == 3 ? 2 : 1;
		return 0;
	}

	static float RayOffset(FName Id, int32 Index)
	{
		if (Id == TEXT("foundry_sweep")) return -45.f * Rad;
		if (BellNote(Id)) return Index * 42.f * Rad;
		return Index * (Id == TEXT("shipbreaker") ? 24.f : 21.f) * Rad;
	}

	static float AttackSpan(const FVigilBody& B, const FMove& M)
	{
		return M.Id == TEXT("wildfire") && B.Build.Talents.Contains(TEXT("sun_fountain")) ? 64.f : M.Span;
	}

	bool EchoWeapon(FName Move)
	{
		// The reflected kits use shorter combinations than players. Count
		// ordinary weapon releases across combos, never skills or shards.
		return Move == TEXT("thrust_1") || Move == TEXT("sweep_3") || Move == TEXT("shot_1") ||
			Move == TEXT("shove") || Move == TEXT("ember_1") || Move == TEXT("staff_sweep") ||
			Move == TEXT("mattock_1") || Move == TEXT("mattock_2") || Move == TEXT("mattock_check") ||
			Move == TEXT("bolt_1") || Move == TEXT("stock_strike") || Move == TEXT("glyph_1") || Move == TEXT("folio_check") ||
			Move == TEXT("axe_1") || Move == TEXT("axe_2") || Move == TEXT("sabre_1") ||
			Move == TEXT("sabre_3") || Move == TEXT("mace_3") || Move == TEXT("jet_1");
	}

	void EchoContact(FVigilSim& Sim, FVigilBody& B, FVigilBody& Victim, FName Move, bool bFinisher)
	{
		if (!B.Live() || B.Kind != TEXT("echo") || !Victim.IsHero() || !Victim.Live() || !EchoWeapon(Move)) return;
		const bool bCool = B.Boons.Contains(TEXT("cool_blood"));
		// Echoes do not spend stamina. They convert the same two-second
		// reward into faster footwork, only against an already wet target.
		if (bCool && Victim.Combat.Soaked > Sim.Tick && B.Combat.Haste <= Sim.Tick)
		{
			B.Combat.Haste = Sim.Tick + 120;
			FVigilEvent& E = Sim.Emit(TEXT("impact"), B.Id, B.Id);
			E.Move = TEXT("cool_blood"); E.Material = E.Element = TEXT("water"); E.Radius = B.Radius;
		}
		if (!bFinisher) return;
		if (B.Boons.Contains(TEXT("undertow")))
		{
			VigilCombat::Apply(Sim, Victim, TEXT("soaked"), B.Id);
			FVigilEvent& Pull = Sim.Emit(TEXT("impact"), B.Id, Victim.Id);
			Pull.Move = TEXT("undertow"); Pull.Material = Pull.Element = TEXT("water"); Pull.Radius = Victim.Radius;
		}
		if (!VigilDeck::Chord(B, TEXT("water"))) return;
		FVigilField& F = Sim.Fields.AddDefaulted_GetRef();
		F.Id = Sim.Next++;
		F.By = B.Id; F.Kind = TEXT("water_echo"); F.X = Victim.X; F.Z = Victim.Z; F.R = 2.2f;
		F.Warn = F.Start = Sim.Tick; F.End = F.Until = Sim.Tick + 60;
		F.Combat.bHostile = true;
		Warn(Sim, B, TEXT("undertow_echo"), TEXT("ring"), F.X, F.Z, 0, F.R, 0, false, F.End, Sim.Tick);
	}

	void EchoPulse(FVigilSim& Sim, const FVigilField& F)
	{
		const bool bPage = F.Kind == TEXT("illuminate");
		const FName Move = bPage ? TEXT("illuminate") : TEXT("undertow_echo");
		Sim.Warnings.RemoveAll([&F, Move](const FVigilWarning& W)
			{ return W.By == F.By && W.Move == Move && W.Lands == F.Until; });
		FVigilBody* B = Sim.Find(F.By);
		if (!B || B->Kind != TEXT("echo") || !B->Live()) return;
		const FMove* Page = bPage ? ById(*B, Move) : nullptr;
		if (bPage && !Page) return;
		const FName Energy = bPage ? TEXT("fire") : TEXT("water");
		FVigilEvent& E = Sim.Emit(TEXT("impact"), F.By);
		E.Id = F.Id; E.X = F.X; E.Y = 0; E.Z = F.Z; E.Radius = F.R;
		E.Move = Move; E.Element = Energy; E.Material = bPage ? TEXT("glass") : TEXT("water");
		for (FVigilBody& P : Sim.Bodies)
		{
			if (!B->Live()) break;
			if (!P.IsHero() || !P.Live()) continue;
			const float DX = P.X - F.X, DZ = P.Z - F.Z;
			const float D = Length(DX, DZ);
			if (D > F.R + P.Radius || Sim.Blocked(F.X, F.Z, P.X, P.Z)) continue;
			const float Angle = D > .01f ? FMath::Atan2(DX, DZ) : Heading(*B, P);
			VigilCombat::Hit(Sim, *B, P, Move, Page ? Page->Damage : 12.f, 0, Angle, bPage, false, 0, 0, .4f, Energy);
		}
	}

	static const VigilCombat::Detail::FMove* EchoWeapon(const FVigilBody& B, const FMove& M)
	{
		if (B.Kind != TEXT("echo")) return nullptr;
		const auto& Weapon = VigilCombat::Detail::Weapon(B.EchoOf, B.Build.WeaponSet);
		for (const auto& Light : Weapon.Light)
			if (Light.Id == M.Id && Light.Projectile.IsNone()) return &Light;
		return Weapon.Close.Id == M.Id ? &Weapon.Close : nullptr;
	}

	static float StepRoom(const FVigilSim& Sim, const FVigilBody& B, float Wanted)
	{
		if (B.Combat.Pinned > Sim.Tick) return 0;
		for (const FVigilBody& Other : Sim.Bodies)
		{
			if (!Other.IsHero() || !Other.Live() || FMath::Abs(Delta(Heading(B, Other) - B.Yaw)) > 35.f * Rad) continue;
			Wanted = FMath::Min(Wanted, Distance(B, Other) - B.Radius - Other.Radius - .1f);
		}
		return FMath::Max(0.f, Wanted);
	}

	static bool CrossbowShot(FName Id)
	{
		return Id == TEXT("bolt_1") || Id == TEXT("pinning_roll");
	}

	static void AimOrigin(const FVigilBody& B, FName Move, float& X, float& Z)
	{
		X = B.X; Z = B.Z;
		if (!CrossbowShot(Move) && Move != TEXT("glyph_1")) return;
		// The sight line runs parallel to the actor's facing, through the
		// rail or the tracing finger. A moving roll carries that offset.
		const float Rail = VigilCombat::Detail::MuzzleSide(Move == TEXT("glyph_1") ? TEXT("glass_script") : TEXT("bolt"));
		X += Rail * FMath::Cos(B.Yaw);
		Z -= Rail * FMath::Sin(B.Yaw);
	}

	static void PinningStep(FVigilSim& Sim, FVigilBody& B)
	{
		// Another Echo can be planted across the roll. Stop before its
		// collision disc instead of shoving both locked warnings sideways.
		float& Travel = B.Enemy.Dash;
		if (B.Combat.Pinned > Sim.Tick) Travel = 0;
		if (Travel <= 0) return;
		const float U = FMath::Sin(B.Yaw), V = FMath::Cos(B.Yaw);
		for (const FVigilBody& Other : Sim.Bodies)
		{
			if (Other.Id == B.Id || !Other.Live()) continue;
			const float X = Other.X - B.X, Z = Other.Z - B.Z;
			const float Ahead = X * U + Z * V, Across = X * V - Z * U;
			const float R = B.Radius + Other.Radius + .02f;
			if (Ahead <= 0 || Ahead > Travel + R || FMath::Abs(Across) >= R) continue;
			Travel = FMath::Min(Travel, FMath::Max(0.f, Ahead - FMath::Sqrt(R * R - Across * Across)));
		}
		const float Stride = FMath::Min(Travel, 4.f / B.Windup);
		if (Advance(Sim, B, B.Yaw, Stride)) Travel = 0;
		else Travel = FMath::Max(0.f, Travel - Stride);
	}

	static void Start(FVigilSim& Sim, FVigilBody& B, const FMove& M, const FVigilBody& P)
	{
		Interrupt(Sim, B);
		FVigilEnemyState& AI = B.Enemy;
		B.Act(Sim.Tick, M.Id, Ticks(M.WindupMs), Ticks(M.ActiveMs), Ticks(M.RecoveryMs));
		B.Target = AI.Target = P.Id;
		AI.Move = M.Id;
		AI.Dash = M.Dash;
		for (int32& ID : AI.LastStrike) ID = 0;
		AI.AimLock = Sim.Tick + FMath::RoundToInt(.6f * B.Windup);
		if (B.Kind == TEXT("echo") && B.Build.WeaponSet == TEXT("mattock"))
		{
			// The mattock cannot reach as far as the spear. Keep the shoulder
			// and harvest apart so the reflection closes for actual cuts.
			if (M.Id == TEXT("shoulder_break")) B.Cooldowns[0] = Sim.Tick + Ticks(5000);
			if (M.Id == TEXT("harvest")) B.Cooldowns[2] = Sim.Tick + Ticks(10000);
		}
		if (M.Id == TEXT("pinning_roll"))
		{
			AI.AimLock = Sim.Tick;
			AI.Dash = 4;
			B.Combat.Grace = FMath::Max(B.Combat.Grace, Sim.Tick + 17);
			B.Conditions |= VigilCondition::Invulnerable;
			PinningStep(Sim, B);
		}
		if (B.Kind == TEXT("sounder"))
		{
			Sounder::Prepare(Sim, B, M);
			return;
		}
		if (M.Id == TEXT("foundry_toll"))
		{
			// Give both flanking and a ranged reply time to develop. Under
			// half health he closes the gaps, without shortening a tell.
			AI.AimLock = Sim.Tick + Ticks(300);
			AI.SpecialReady = Sim.Tick + Ticks(B.Phase == 1 ? 11000 : B.Phase == 2 ? 7900 : 6300);
		}
		if (M.Id == TEXT("foundry_crush")) AI.AimLock = Sim.Tick + Ticks(250);
		if (M.Id == TEXT("foundry_echo") || M.Id == TEXT("foundry_sweep")) AI.AimLock = Sim.Tick;
		if (M.Id == TEXT("foundry_echo")) RimCue(Sim, B, TEXT("bellOpen"));
		if (M.Id == TEXT("anchor") || M.Id == TEXT("drink"))
		{
			AI.AimLock = Sim.Tick;
			return;
		}
		const bool bGround = AimedAtFloor(M.Id);
		if (bGround) { AI.TX = P.X; AI.TZ = P.Z; }
		else AimOrigin(B, M.Id, AI.TX, AI.TZ);
		// The Sentinel tracks through the first 60% of its stomp wind-up.
		if (bGround || M.Id == TEXT("kick") || (M.Shape == TEXT("ring") && M.Id != TEXT("stomp"))) AI.AimLock = Sim.Tick;
		if (M.Id == TEXT("chariot_charge"))
		{
			AI.AimLock = Sim.Tick + B.Windup / 3;
			if (LooseHorse(B)) AI.Dash *= 1.15f;
		}
		const int32 Rays = AdditionalRays(B, M.Id);
		const auto* Weapon = EchoWeapon(B, M);
		const float Stride = Weapon && Weapon->Step > 0 ? StepRoom(Sim, B, Weapon->Step) : 0;
		for (int32 K = -Rays; K <= Rays; ++K)
		{
			const float Yaw = B.Yaw + (M.Id == TEXT("kick") ? UE_PI : RayOffset(M.Id, K));
			Warn(Sim, B, M.Id, M.Shape, AI.TX, AI.TZ, Yaw, M.Reach + AI.Dash + Stride,
				AttackSpan(B, M), M.bRed, Sim.Tick + B.Windup + (M.Id == TEXT("illuminate") ? 30 : 0), AI.AimLock);
		}
	}

	static void Track(FVigilSim& Sim, FVigilBody& B, const FVigilBody& P, const FMove& M)
	{
		if (B.Kind == TEXT("sounder")) return;
		FVigilEnemyState& AI = B.Enemy;
		const int32 Age = Sim.Tick - B.ActionTick;
		const float Before = B.Yaw;
		if (M.Id == TEXT("pinning_roll") && Age > 0) PinningStep(Sim, B);
		// Displacements from an impact can shift wind-up. Commit the lane at
		// 60 percent and never swivel a floor hazard after its warning appears.
		if (Sim.Tick < AI.AimLock)
		{
			float Aim = Heading(B, P);
			if (AI.bLeading && M.Id == TEXT("hook") && Distance(P, B) > 8)
			{
				const float Lead = (B.Windup - Age) / Hz;
				Aim = FMath::Atan2(P.X - B.X + Lead * P.Vx, P.Z - B.Z + Lead * P.Vz);
			}
			Turn(B, Aim, 32);
		}
		// Carry the weapon with the body. As the Echo steps in, subtract
		// the distance already travelled from its warning. Feet and aim
		// are planted for the last forty percent of the preparation.
		const auto* Weapon = EchoWeapon(B, M);
		float Remaining = 0;
		if (Weapon && Weapon->Step > 0 && Sim.Tick < AI.AimLock && Age > 0)
		{
			const int32 Steps = FMath::Max(1, AI.AimLock - B.ActionTick - 1);
			const float Step = Weapon->Step / Steps;
			Advance(Sim, B, B.Yaw, StepRoom(Sim, B, Step));
			Remaining = StepRoom(Sim, B, Step * (Steps - Age));
		}
		for (FVigilWarning& W : Sim.Warnings)
		{
			if (W.By != B.Id || W.Move != M.Id) continue;
			W.Lands = B.ActionTick + B.Windup + (M.Id == TEXT("illuminate") ? 30 : 0);
			if (!AimedAtFloor(M.Id)) AimOrigin(B, M.Id, W.X, W.Z);
			if (M.Id == TEXT("pinning_roll")) W.Length = M.Reach + AI.Dash;
			if (Weapon && Weapon->Step > 0)
			{
				if (W.Shape == TEXT("line")) W.Length = M.Reach + Remaining;
				else W.Radius = M.Reach + Remaining;
			}
			W.Yaw += Delta(B.Yaw - Before);
		}
	}

	static bool TwoTanks(const FVigilBody& B)
	{
		return B.Kind == TEXT("echo") && B.EchoOf == TEXT("alchemist") && B.Boons.Contains(TEXT("two_tanks"));
	}

	static bool BrineJet(const FVigilBody& B)
	{
		return B.Action == TEXT("jet_1") && B.Combat.bBrine && TwoTanks(B);
	}

	static void Swing(FVigilSim& Sim, const FVigilBody& B, const FMove& M)
	{
		FVigilEvent& E = Sim.Emit(TEXT("swing"), B.Id, B.Target);
		E.Move = M.Id;
		if (M.Id == TEXT("jet_1")) E.Element = BrineJet(B) ? TEXT("water") : TEXT("fire");
		E.Weight = M.Damage >= 20 || M.bRed ? TEXT("heavy") : TEXT("light");
		E.X = B.X; E.Z = B.Z; E.Yaw = B.Yaw;
	}

	// The first campaign commits attack pressure when the Watch starts.
	// The extended campaign keeps adapting pressure as the team changes.
	static int32 EnemyParty(const FVigilSim& Sim)
	{
		return Sim.Original ? Sim.WatchParty() : Sim.Party();
	}

	static void Anchor(FVigilSim& Sim, FVigilBody& B, FVigilBody& P, int32 Age)
	{
		FVigilEnemyState& AI = B.Enemy;
		if (!AI.bReleased && Age >= 0 && Age < B.Active)
		{
			AI.bReleased = true;
			SetAnchor(Sim, B, 140 + 100.f * (EnemyParty(Sim) - 1), false);
		}
		if (Age < 0 || AI.Anchor <= 0) return;
		if (Age >= B.Active)
		{
			SetAnchor(Sim, B, 0, false);
			return;
		}
		for (FVigilBody& A : Sim.Bodies)
		{
			if (!A.IsHero() || !A.Live() || A.Action == TEXT("dodge") || A.FrozenUntil > Sim.Tick) continue;
			const float Pull = FMath::Min(1.1f / Hz, Distance(A, B) - A.Radius - B.Radius);
			if (Pull > 0) Advance(Sim, A, Heading(A, B), Pull);
		}
		const int32 Period = Ticks(1100);
		if (Age % Period == 0 && Age / Period < 6)
		{
			AI.TX = P.X; AI.TZ = P.Z;
			AI.EruptAt = Sim.Tick + Ticks(950);
			Warn(Sim, B, TEXT("anchor"), TEXT("ring"), AI.TX, AI.TZ, 0, 1.7f, 0, true, AI.EruptAt, Sim.Tick);
		}
		if (Sim.Tick != AI.EruptAt) return;
		Impact(Sim, B, TEXT("water"), AI.TX, AI.TZ, 1.7f);
		for (FVigilBody& A : Sim.Bodies)
		{
			if (!A.Live() || !A.IsHero() || Length(A.X - AI.TX, A.Z - AI.TZ) > 1.7f + A.Radius) continue;
			VigilCombat::Hit(Sim, B, A, TEXT("anchor"), 14, 0, Heading(B, A), true, false, 0, 0,
				Sim.Original ? 1.15f : .45f, TEXT("water"));
			if (!B.Live() || AI.Anchor <= 0) break;
		}
		AI.EruptAt = 0;
	}

	static void Column(FVigilSim& Sim, FVigilBody& B)
	{
		float X = B.Enemy.TX, Z = B.Enemy.TZ;
		constexpr float R = .78f;
		Impact(Sim, B, TEXT("marble"), X, Z, 2.25f);
		if (Length(B.X - X, B.Z - Z) < B.Radius + R || Sim.Place(X, Z, R)) return;
		FVigilField& F = Sim.Fields.AddDefaulted_GetRef();
		F.Id = Sim.Next++; F.By = B.Id; F.Kind = TEXT("column");
		F.X = X; F.Z = Z; F.R = R;
		F.Start = Sim.Tick; F.End = F.Until = Sim.Tick + Ticks(12000);
		// A player at the exact centre of a falling column has no normal.
		// Place them on the far side relative to the caster so cover works.
		for (FVigilBody& A : Sim.Bodies)
		{
			if (!A.Live()) continue;
			const float D = Length(A.X - X, A.Z - Z);
			const float Gap = R + A.Radius - D;
			if (Gap < 0) continue;
			Advance(Sim, A, D < .0001f ? B.Yaw : FMath::Atan2(A.X - X, A.Z - Z), Gap + .005f);
		}
	}

	static void Split(FVigilSim& Sim, int32 Id)
	{
		FVigilBody* Queen = Sim.Find(Id);
		if (!Queen || !Queen->Live() || Sim.Bodies.Num() >= 120) return;
		const float X = .58f * Queen->X, Z = .58f * Queen->Z;
		const float Spin = Sim.Random() * (2.f * UE_PI);
		Queen->Enemy.bSplit = false;
		Queen->Enemy.bSunderPending = false;
		Queen->Radius = .74f; Queen->Height = 2.34f;
		// All three smaller bodies appear together. Keep her combat identity
		// and skill clocks, but prevent network and pose interpolation from
		// tracing a path from the old statue to just the true queen.
		Queen->SpawnTick = Sim.Tick;
		// The reflection on the floor is the tell. Discard pre-split marks
		// and homing locks, then let a fresh arrow mark any of the three.
		Queen->Combat.Marker = Queen->Combat.Marked = 0;
		Queen->Combat.bFirstCrit = false;
		Queen->Conditions &= ~VigilCondition::Marked;
		for (FVigilBody& A : Sim.Bodies)
			if (A.IsHero() && A.Input.LockId == Id) A.Input.LockId = 0;
		for (FVigilShot& Shot : Sim.Shots)
		{
			if (!Shot.Friendly || Shot.Combat.Target != Id) continue;
			Shot.Combat.Target = 0;
			Shot.Combat.Seek = 0;
		}
		const int32 StartTick = Queen->ActionTick, Windup = Queen->Windup, Active = Queen->Active, Recovery = Queen->Recovery;
		const int32 Conditions = Queen->Conditions;
		const FVigilCombatState Effects = Queen->Combat;
		// Every figure looks towards the same opponent immediately. Keeping
		// the old yaw on the original, or making only the doubles look at the
		// first member of a party, would reveal the answer above the water.
		const FVigilBody* Focus = Acquire(Sim, *Queen);
		const int32 FocusId = Focus ? Focus->Id : 0;
		const float FX = Focus ? Focus->X : X, FZ = Focus ? Focus->Z : Z;
		const auto FaceOpponent = [FocusId, FX, FZ](FVigilBody& Figure)
		{
			Figure.Target = Figure.Enemy.Target = FocusId;
			Figure.Yaw = FMath::Atan2(FX - Figure.X, FZ - Figure.Z);
			Figure.Vx = Figure.Vz = 0;
		};
		Impact(Sim, *Queen, TEXT("marble"), Queen->X, Queen->Z, 3.8f);
		// No references into the dynamic body array survive a call to Spawn.
		// The original queen is the only figure that leaves a trail in the floor.
		for (int32 I = 0; I < 3; ++I)
		{
			const float Angle = Spin + I * (2.f * UE_PI / 3);
			float PX = X + 5.f * FMath::Sin(Angle), PZ = Z + 5.f * FMath::Cos(Angle);
			Sim.Place(PX, PZ, .74f);
			if (I == 0)
			{
				Queen->PrevX = Queen->X = PX;
				Queen->PrevZ = Queen->Z = PZ;
				FaceOpponent(*Queen);
				continue;
			}
			FVigilBody& Mirror = Sim.Spawn(TEXT("porphyry_empress"), PX, PZ, I);
			FaceOpponent(Mirror);
			Mirror.Phase = Mirror.Phases = 2;
			Mirror.Radius = .74f; Mirror.Height = 2.34f;
			Mirror.Hp = Mirror.MaxHp = 130.f * Sim.HealthScale(false);
			Mirror.MaxStagger = 68;
			// Keep the pose and remaining status clocks identical at the
			// instant of separation. Each figure then takes independent hits.
			Mirror.Act(StartTick, TEXT("sunder"), Windup, Active, Recovery);
			Mirror.Conditions = Conditions;
			Mirror.Combat.Burning = Effects.Burning;
			Mirror.Combat.Bleeding = Effects.Bleeding;
			Mirror.Combat.Rung = Effects.Rung;
			Mirror.Combat.Gilded = Effects.Gilded;
			Mirror.Combat.Soaked = Effects.Soaked;
			Mirror.Combat.LastDot = Effects.LastDot;
			Mirror.Combat.LastBleed = Effects.LastBleed;
			Mirror.Combat.Source = Effects.Source;
			Mirror.Combat.BleedSource = Effects.BleedSource;
			Mirror.Enemy.Owner = Id;
			Mirror.Enemy.Pattern = I;
			Mirror.Enemy.Ready = StartTick + Mirror.Duration() + I * 17;
		}
	}

	static void ShatterDouble(FVigilSim& Sim, FVigilBody& B)
	{
		Interrupt(Sim, B);
		B.Hp = 0;
		B.DeathTick = Sim.Tick;
		B.Paid = true;
		B.Act(Sim.Tick, TEXT("death"));
		FVigilEvent& E = Sim.Emit(TEXT("death"), B.Id);
		E.Id = B.Id; E.Kind = B.Kind; E.X = B.X; E.Z = B.Z; E.Material = TEXT("marble");
		Impact(Sim, B, TEXT("marble"), B.X, B.Z, 1.3f);
	}

	static bool Double(const FVigilBody& B)
	{
		return B.Kind == TEXT("porphyry_empress") && B.Variant != 0;
	}

	static bool HasHead(const FVigilBody& B, FName Move)
	{
		// Each bridle controls a particular attack. The unhitched animal
		// keeps its ordinary bite and charge, regardless of the survivor.
		if (LooseHorse(B)) return Move == TEXT("bite") || Move == TEXT("chariot_charge");
		if (Move == TEXT("furnace")) return !(B.Variant & 1);
		if (Move == TEXT("scream")) return !(B.Variant & 2);
		if (Move == TEXT("kick")) return !(B.Variant & 4);
		if (Move == TEXT("bite")) return !(B.Variant & 8);
		return true;
	}

	static void BreakHeads(FVigilSim& Sim, FVigilBody& B, float Health)
	{
		FVigilEnemyState& AI = B.Enemy;
		const int32 Required = Health <= .17f ? 3 : Health <= .33f ? 2 : 1;
		const float U = FMath::Sin(B.Yaw), V = FMath::Cos(B.Yaw);
		int32 Lost = LostHeads(B.Variant);
		while (Lost < 3)
		{
			int32 Head = -1;
			for (int32 I = 0; I < 4; ++I)
			{
				if (B.Variant & (1 << I)) continue;
				if (Head < 0 || AI.Wear[I] > AI.Wear[Head]) Head = I;
			}
			if (Head < 0) break;
			// A direct blow at the threshold wins. Otherwise remember which
			// surviving neck has taken the most damage throughout the fight.
			if (Lost < Required && AI.LastHead >= 0 && AI.ImpactRegion == AI.LastHead &&
				!(B.Variant & (1 << AI.LastHead))) Head = AI.LastHead;
			if (Lost >= Required && (AI.Wear[Head] < .15f * B.MaxHp || Sim.Tick < AI.LastBreak + 90)) break;
			B.Variant |= 1 << Head;
			++Lost;
			AI.LastBreak = Sim.Tick;
			AI.LastHead = -1;
			const float X = (Head & 1 ? 1.f : -1.f) * (Head < 2 ? 1.12f : .28f);
			FVigilEvent& E = Sim.Emit(TEXT("shatter"), B.Id);
			E.Id = Head; E.Kind = B.Kind; E.Material = E.Element = TEXT("bronze");
			E.X = B.X + X * V + 1.94f * U; E.Z = B.Z + 1.94f * V - X * U;
			E.Y = Head < 2 ? 3.23f : 3.69f; E.Yaw = B.Yaw; E.Radius = 1.4f;
			if (!AI.Move.IsNone() && !HasHead(B, AI.Move))
			{
				Interrupt(Sim, B);
				B.Act(Sim.Tick, TEXT("locomotion"));
				AI.Ready = Sim.Tick + 30;
			}
			if (Lost == 3)
			{
				B.Radius = 1.23f;
				B.Height = 3.8f;
				Impact(Sim, B, TEXT("bronze"), B.X - 2.54f * U, B.Z - 2.54f * V, 2.6f);
			}
		}
	}

	static void PhaseChange(FVigilSim& Sim, FVigilBody& B, FVigilBody& P)
	{
		if (!B.IsBoss() || Double(B) || B.Action == TEXT("staggered") || B.Action == TEXT("executed")) return;
		const float Health = B.Hp / FMath::Max(1.f, B.MaxHp);
		const bool bPhaseTwo = B.Phase == 1 && Health <= .5f;
		const bool bEnrage = B.Phase == 2 && B.Phases >= 3 && Health <= .2f;
		if (bPhaseTwo || bEnrage)
		{
			++B.Phase;
			B.Enemy.bEnraged = bEnrage;
			if (bPhaseTwo) B.Enemy.PhaseStart = Sim.Tick;
			FVigilEvent& E = Sim.Emit(TEXT("bossPhase"), B.Id);
			E.Id = B.Id; E.Phase = B.Phase; E.Kind = B.Kind;
			E.X = B.X; E.Z = B.Z;
			if (B.Kind == TEXT("chain_warden"))
			{
				Start(Sim, B, *ById(B, TEXT("anchor")), P);
				// The half-health anchor interrupts the current combination.
				// Resume at its successor after the chain breaks or retracts.
				if (bEnrage) B.Enemy.Pattern = 0;
			}
			else if (B.Kind == TEXT("bellfounder"))
			{
				// Complete the current pair before changing tempo.
				B.Enemy.Pattern = 0;
				B.Enemy.SpecialReady = FMath::Min(B.Enemy.SpecialReady, Sim.Tick + Ticks(3600));
			}
			else if (B.Kind == TEXT("porphyry_empress") && bPhaseTwo)
			{
				B.Enemy.bSunderPending = !Sim.Original;
				Start(Sim, B, *ById(B, TEXT("sunder")), P);
			}
			else if (B.Kind == TEXT("sounder"))
			{
				// Never cut short a rowing pair. Reverse the opening side
				// and introduce the two-oar breaker on the next cycle.
				B.Enemy.Pattern = 2;
			}
			else if (B.Kind == TEXT("echo"))
			{
				// In the second movement each reflection leads with its ultimate.
				B.Enemy.Pattern = Moves(B).Num() - 1;
				// A phase flare must not masquerade as the in-progress
				// page ignition or bolt release on presentation clients.
				Impact(Sim, B, TEXT("glass"), B.X, B.Z, 1.9f, B.Kind);
			}
		}
		if (B.Kind == TEXT("quadriga") && B.Phase >= 2) BreakHeads(Sim, B, Health);
	}

	static bool AlreadyHit(const FVigilEnemyState& AI, int32 Id)
	{
		for (int32 Hit : AI.LastStrike) if (Hit == Id) return true;
		return false;
	}

	static void Record(FVigilEnemyState& AI, int32 Id)
	{
		for (int32& Hit : AI.LastStrike) if (!Hit) { Hit = Id; break; }
	}

	static bool Touches(const FVigilBody& B, const FVigilBody& P, const FMove& M, int32 Age)
	{
		// A toll is an instant, not a lingering volume. Test the player's
		// feet against the lit strips. The gaps remain safe at close range,
		// and a roll cannot be caught on the first frame after immunity.
		if (BellNote(M.Id))
		{
			if (Age != 0) return false;
			const float DX = P.X - B.X, DZ = P.Z - B.Z;
			for (int32 K = -1; K <= 1; ++K)
			{
				const float A = B.Yaw + RayOffset(M.Id, K);
				const float U = FMath::Sin(A), V = FMath::Cos(A);
				const float Along = DX * U + DZ * V;
				if (Along >= 0 && Along <= M.Reach && FMath::Abs(DX * V - DZ * U) <= .5f * M.Span) return true;
			}
			return false;
		}
		if (M.Id == TEXT("foundry_sweep"))
		{
			// His right arm swings from -105 to +15 degrees. Keep the left
			// shoulder clear instead of adding a centred arc underneath.
			FVigilBody Origin;
			Origin.X = Origin.PrevX = B.X; Origin.Z = Origin.PrevZ = B.Z;
			Origin.Yaw = B.Yaw + RayOffset(M.Id, 0); Origin.Active = B.Active;
			return VigilCombat::Touches(Origin, P, M.Shape, M.Reach, M.Span, M.Travel, Age);
		}
		// Use the same twelve-tick pulse and centre angle as the hero's
		// siphon. A fighter who rolls clear between pulses stays clear.
		if (M.Id == TEXT("wildfire"))
			return Age % 12 == 0 && Distance(B, P) <= M.Reach + P.Radius &&
				FMath::Abs(Delta(Heading(B, P) - B.Yaw)) <= .5f * AttackSpan(B, M) * Rad;
		if (AimedAtFloor(M.Id))
			return Length(P.X - B.Enemy.TX, P.Z - B.Enemy.TZ) <= M.Reach + P.Radius;
		if (M.Id != TEXT("kick") && VigilCombat::Touches(B, P, M.Shape, M.Reach, M.Span, M.Travel, Age)) return true;
		const int32 Count = AdditionalRays(B, M.Id);
		if (!Count && M.Id != TEXT("kick")) return false;
		FVigilBody Probe;
		Probe.X = B.X; Probe.Z = B.Z; Probe.PrevX = B.PrevX; Probe.PrevZ = B.PrevZ;
		Probe.Active = B.Active;
		for (int32 I = -Count; I <= Count; ++I)
		{
			if (!I && Count) continue;
			Probe.Yaw = B.Yaw + (M.Id == TEXT("kick") ? UE_PI : RayOffset(M.Id, I));
			if (VigilCombat::Touches(Probe, P, M.Shape, M.Reach, M.Span, M.Travel, Age)) return true;
		}
		return false;
	}

	static FName Element(const FVigilBody& B)
	{
		if (BrineJet(B)) return TEXT("water");
		if (B.Action == TEXT("furnace") || B.Action == TEXT("singe") ||
			B.Action == TEXT("jet_1") || B.Action == TEXT("wildfire")) return TEXT("fire");
		if (B.Action == TEXT("brine")) return TEXT("water");
		if (B.Action == TEXT("vein")) return TEXT("light");
		if (B.Kind == TEXT("echo")) return TEXT("glass");
		if (B.Kind == TEXT("quadriga") || B.Kind == TEXT("bronze_sentinel") || B.Kind == TEXT("bellfounder"))
			return TEXT("bronze");
		return NAME_None;
	}

	static void Consequences(FVigilSim& Sim, FVigilBody& B, FVigilBody& P, const FMove& M)
	{
		if (B.Trait == TEXT("hollow") || M.Id == TEXT("peal") || M.Id == TEXT("scream") || M.Id == TEXT("great_bell"))
		{
			Impact(Sim, B, TEXT("bronze"), P.X, P.Z, 1.4f);
			VigilCombat::Apply(Sim, P, TEXT("rung"), B.Id);
			P.Stamina = FMath::Max(0.f, P.Stamina - 12.f);
		}
		// Native fire hits already ignite in the common combat resolver.
		if (Element(B) != TEXT("fire") && M.Damage >= 20 && B.Boons.Contains(TEXT("lit_edge")))
			VigilCombat::Apply(Sim, P, TEXT("burning"), B.Id);
		if (M.Id == TEXT("brine") || BrineJet(B)) VigilCombat::Apply(Sim, P, TEXT("soaked"), B.Id);
		if (M.Id == TEXT("sabre_3")) VigilCombat::Apply(Sim, P, TEXT("bleeding"), B.Id);
		if (M.Damage >= 20 && B.Boons.Contains(TEXT("toll"))) VigilCombat::Apply(Sim, P, TEXT("rung"), B.Id);
		if ((M.bFollowUp || M.Id == TEXT("mace_3")) && B.Boons.Contains(TEXT("gilders_hand")))
			VigilCombat::Apply(Sim, P, TEXT("gilded"), B.Id);
	}

	static void CrackGold(FVigilSim& Sim, FVigilBody& B, FVigilBody& P)
	{
		P.Combat.Gilded = 0;
		P.Conditions &= ~VigilCondition::Gilded;
		FVigilEvent& E = Sim.Emit(TEXT("shatter"), B.Id, P.Id);
		E.X = P.X; E.Z = P.Z; E.Radius = 2.8f; E.Element = TEXT("light");
		// A reflected gold set is dangerous in a cluster. Fanning out keeps
		// the shatter to the marked fighter and avoids the nearby fragments.
		if (P.Live() && P.Combat.AssayReady <= Sim.Tick && B.Boons.Contains(TEXT("assay")))
		{
			P.Combat.AssayReady = Sim.Tick + 300;
			const float Amount = VigilCombat::Detail::HurtByBoon(Sim, P, 20.f * Sim.DamageScale(), B, TEXT("light"));
			if (Amount > 0)
			{
				FVigilEvent& Bonus = Sim.Emit(TEXT("impact"), B.Id, P.Id);
				Bonus.Move = TEXT("assay"); Bonus.Material = Bonus.Element = TEXT("light");
				Bonus.X = P.X; Bonus.Y = P.Y + P.Height * .6f; Bonus.Z = P.Z;
				Bonus.Amount = Amount; Bonus.Radius = P.Radius;
			}
		}
		const bool bSet = VigilDeck::Chord(B, TEXT("gold")) && VigilCombat::Detail::GoldenHour(Sim, true);
		for (FVigilBody& Other : Sim.Bodies)
		{
			if (!Other.Live()) continue;
			if (bSet && Other.Kind == TEXT("echo")) VigilCombat::Detail::Heal(Sim, Other, 8);
			if (!Other.IsHero() || Distance(P, Other) > 2.8f || Sim.Blocked(P.X, P.Z, Other.X, Other.Z)) continue;
			VigilCombat::Detail::Hurt(Sim, Other, (Other.Id == P.Id ? 5.f : 9.f) * Sim.DamageScale(), &B, TEXT("light"));
		}
	}

	static void Strike(FVigilSim& Sim, FVigilBody& B, const FMove& M, int32 Age, const FVigilBody& Origin)
	{
		FVigilEnemyState& AI = B.Enemy;
		for (FVigilBody& P : Sim.Bodies)
		{
			if (!P.IsHero() || !P.Live() || AlreadyHit(AI, P.Id) || !Touches(Origin, P, M, Age)) continue;
			if (Sim.Blocked(Origin.X, Origin.Z, P.X, P.Z)) continue;
			float Damage = Double(B) ? M.Damage * .45f : M.Damage;
			// Connect combines Kindling and Thin Glass for direct weapon hits,
			// including missiles. Only apply Kindling here for other attacks.
			if (P.Combat.Burning > Sim.Tick && B.Boons.Contains(TEXT("kindling")) && !EchoWeapon(M.Id))
				Damage *= 1.25f;
			const auto* Weapon = EchoWeapon(B, M);
			// The reflected shoulder hits hard and shoves, but never launches
			// a player into another telegraph without a grounded recovery.
			const float Push = M.Id == TEXT("hook") ? -FMath::Max(0.f, Distance(P, B) - P.Radius - B.Radius)
				: M.Id == TEXT("shoulder_break") ? 1.2f
				: Weapon && !B.Build.WeaponSet.IsNone() ? .5f * Weapon->Push : 0.f;
			const float Height = Weapon ? Weapon->Height : M.Travel && B.Kind == TEXT("chain_warden")
				? (M.Travel > 0 ? .36f : 1.58f) + .11f * FMath::Sin(UE_PI * Age / FMath::Max(1, B.Active - 1))
				: Sim.Original ? 1.15f : FMath::Min(B.Height, 1.15f);
			const FName Result = VigilCombat::Hit(Sim, B, P, M.Id, Damage, 0, Heading(Origin, P), M.bRed,
				false, Push, M.Travel, Height, Element(B));
			if (B.Action != M.Id || !B.Live()) break;
			if (Result.IsNone()) continue;
			Record(AI, P.Id);
			if (M.Dash > 0 && M.Id != TEXT("chariot_charge")) AI.Dash = 0;
			if (Result == TEXT("perfect"))
			{
				// The Echo's mirrored stance opens completely on a timed parry.
				if (B.Kind == TEXT("echo") && B.Combat.Resist <= Sim.Tick)
				{
					VigilCombat::KnockDown(Sim, B, Ticks(2500));
					break;
				}
			}
			else if (Result != TEXT("guarded") && P.Live())
			{
				if (B.Kind == TEXT("echo") && P.Combat.Gilded && (P.Combat.Rung || M.Damage >= 20))
					CrackGold(Sim, B, P);
				if (P.Live()) Consequences(Sim, B, P, M);
			}
		}
	}

	static bool WaterFinisher(const FVigilBody& B, FName Move)
	{
		return B.Enemy.EchoBeat == 3 && EchoWeapon(Move) &&
			(B.Boons.Contains(TEXT("undertow")) || VigilDeck::Chord(B, TEXT("water")));
	}

	static bool Release(FVigilSim& Sim, FVigilBody& B, const FMove& M)
	{
		FVigilEnemyState& AI = B.Enemy;
		AI.bReleased = true;
		if (B.Kind == TEXT("echo") && EchoWeapon(M.Id)) AI.EchoBeat = AI.EchoBeat % 3 + 1;
		if (M.Id == TEXT("drink"))
		{
			if (AI.Lamp >= 0 && (Sim.Lamps & (1 << AI.Lamp)))
			{
				Sim.Lamps &= ~(1 << AI.Lamp);
				AI.bLampTaken = true;
				Impact(Sim, B, TEXT("glass"), B.X, B.Z, 1.f);
			}
			return false;
		}
		Swing(Sim, B, M);
		if (B.Kind == TEXT("sounder"))
		{
			Sounder::Launch(Sim, B, M);
			return true;
		}
		if (M.Id == TEXT("arrow"))
		{
			VigilCombat::EnemyShot(Sim, B, B.Target);
			return false;
		}
		if (M.Id == TEXT("illuminate"))
		{
			VigilCombat::Detail::Zone(Sim, B, M.Id, AI.TX, AI.TZ, M.Reach, 30);
			Sim.Fields.Last().Warn = B.ActionTick;
			FVigilEvent& E = Sim.Emit(TEXT("skill"), B.Id, B.Target);
			E.Move = M.Id; E.Tx = AI.TX; E.Tz = AI.TZ; E.Radius = M.Reach; E.Element = TEXT("glass");
			return false;
		}
		if (CrossbowShot(M.Id) || M.Id == TEXT("glyph_1"))
		{
			const bool bBolt = CrossbowShot(M.Id);
			VigilCombat::EnemyShot(Sim, B, B.Target, bBolt ? TEXT("bolt") : TEXT("glass_script"),
				M.Damage, bBolt ? 27.f : 18.f, M.Span * .5f, M.Reach, TEXT("glass"));
			Sim.Shots.Last().Combat.bFinisher = WaterFinisher(B, M.Id);
			return false;
		}
		if (M.Id == TEXT("shot_1") || M.Id == TEXT("ember_1"))
		{
			const bool bArrow = M.Id == TEXT("shot_1");
			VigilCombat::EnemyShot(Sim, B, B.Target, bArrow ? TEXT("glass_arrow") : TEXT("ember"),
				M.Damage, bArrow ? 21.f : 16.f, M.Span * .5f, M.Reach, bArrow ? TEXT("glass") : TEXT("fire"));
			// A delayed projectile must keep its own place in the phrase.
			Sim.Shots.Last().Combat.bFinisher = WaterFinisher(B, M.Id);
			return false;
		}
		if (M.Id == TEXT("slam"))
		{
			const float U = FMath::Sin(B.Yaw), V = FMath::Cos(B.Yaw);
			for (int32 I = 0; I < UE_ARRAY_COUNT(Lamps); ++I)
			{
				const float DX = Lamps[I].X - B.X, DZ = Lamps[I].Z - B.Z;
				const float Along = DX * U + DZ * V;
				if (Along > 0 && Along < M.Reach && FMath::Abs(DX * V - DZ * U) < M.Span * .5f)
					Sim.Lamps &= ~(1 << I);
			}
			Impact(Sim, B, TEXT("water"), B.X, B.Z, 10.f);
		}
		if (M.Shape == TEXT("ring") && M.Id != TEXT("column"))
			Impact(Sim, B, Material(B.Kind), AI.TX, AI.TZ, M.Reach);
		if (M.Id == TEXT("vein") || M.Id == TEXT("shipbreaker"))
		{
			const int32 Rays = AdditionalRays(B, M.Id);
			for (int32 I = -Rays; I <= Rays; ++I)
			{
				const float Ray = B.Yaw + RayOffset(M.Id, I);
				for (float D = 2; D < M.Reach; D += 4)
				{
					const float X = B.X + D * FMath::Sin(Ray), Z = B.Z + D * FMath::Cos(Ray);
					if (Sim.Blocked(B.X, B.Z, X, Z)) break;
					Impact(Sim, B, M.Id == TEXT("vein") ? TEXT("gold") : TEXT("bronze"), X, Z, M.Span * .6f);
				}
			}
		}
		if (B.Kind == TEXT("echo") && M.bRed &&
			(B.Boons.Contains(TEXT("aftersound")) || VigilDeck::Chord(B, TEXT("bronze"))))
		{
			// A second stroke at the caster's feet, including for a ranged
			// reflection. The position is locked at release like the warning.
			AI.TwinAt = Sim.Tick + Ticks(800);
			Warn(Sim, B, TEXT("aftersound"), TEXT("ring"), B.X, B.Z, B.Yaw, 3.2f, 0, false, AI.TwinAt, Sim.Tick);
		}
		if (B.Trait == TEXT("twinned") && (M.Id == TEXT("stomp") || M.Id == TEXT("chain_3")))
		{
			AI.TwinAt = Sim.Tick + Ticks(750);
			Warn(Sim, B, TEXT("reflection"), M.Shape, B.X, B.Z, B.Yaw, M.Reach, M.Span, M.bRed, AI.TwinAt, Sim.Tick);
		}
		return true;
	}

	static void AfterSound(FVigilSim& Sim, FVigilBody& B)
	{
		const FVigilWarning* W = Sim.Warnings.FindByPredicate([&B](const FVigilWarning& Item)
		{
			return Item.By == B.Id && Item.Move == TEXT("aftersound");
		});
		if (!W) return;
		const float X = W->X, Z = W->Z, R = W->Radius;
		Impact(Sim, B, TEXT("bronze"), X, Z, R);
		const bool bSet = VigilDeck::Chord(B, TEXT("bronze"));
		for (FVigilBody& P : Sim.Bodies)
		{
			if (!P.Live() || !P.IsHero() || Length(P.X - X, P.Z - Z) > R + P.Radius || Sim.Blocked(X, Z, P.X, P.Z)) continue;
			const FName Result = VigilCombat::Hit(Sim, B, P, TEXT("aftersound"), 8, 0, FMath::Atan2(P.X - X, P.Z - Z),
				false, false, .35f, 0, 1.13f, TEXT("bronze"));
			if (Result == TEXT("perfect")) break;
			if (bSet && !Result.IsNone() && Result != TEXT("guarded") && P.Live())
				VigilCombat::Apply(Sim, P, TEXT("rung"), B.Id);
		}
	}

	static void Act(FVigilSim& Sim, FVigilBody& B, FVigilBody& P, const FMove& M)
	{
		FVigilEnemyState& AI = B.Enemy;
		const int32 Age = Sim.Tick - B.ActionTick - B.Windup;
		if (Age < 0)
		{
			Track(Sim, B, P, M);
			return;
		}
		if (M.Id == TEXT("anchor"))
		{
			Anchor(Sim, B, P, Age);
			return;
		}
		if (AI.TwinAt && Sim.Tick >= AI.TwinAt)
		{
			if (B.Kind == TEXT("echo"))
			{
				AI.TwinAt = 0;
				AfterSound(Sim, B);
				if (!B.Live() || B.Action != M.Id) return;
			}
			else
			{
				// Hitstop can postpone a Sentinel's second stroke. Resolve
				// against the locked warning even if it was shoved meanwhile.
				const auto* W = Sim.Warnings.FindByPredicate([&B](const FVigilWarning& Item)
				{
					return Item.By == B.Id && Item.Move == TEXT("reflection");
				});
				AI.TwinAt = W ? W->Lands : 0;
				if (!W || Sim.Tick < W->Lands) return;
				AI.TwinAt = 0;
				FVigilBody Origin;
				Origin.X = Origin.PrevX = W->X;
				Origin.Z = Origin.PrevZ = W->Z;
				Origin.Yaw = W->Yaw;
				Origin.Active = B.Active;
				for (int32& ID : AI.LastStrike) ID = 0;
				Impact(Sim, B, TEXT("glass"), Origin.X, Origin.Z, M.Reach);
				FMove Copy = M;
				Copy.Damage *= .6f;
				Strike(Sim, B, Copy, 0, Origin);
				return;
			}
		}
		if (CrossbowShot(M.Id) && Age == B.Active + B.Recovery / 2 && AI.LastActive != Age)
		{
			VigilCombat::Detail::Windlass(Sim, B);
			AI.LastActive = Age;
		}
		if (Age >= B.Active || Age == AI.LastActive) return;
		AI.LastActive = Age;
		if (!AI.bReleased)
		{
			if (!Release(Sim, B, M)) return;
		}
		else if (M.Id == TEXT("arrow") || M.Id == TEXT("shot_1") || M.Id == TEXT("ember_1")
			|| CrossbowShot(M.Id) || M.Id == TEXT("glyph_1") || M.Id == TEXT("illuminate")
			|| M.Id == TEXT("drink") || M.Id == TEXT("column") || M.Id == TEXT("sunder")) return;
		if (B.Kind == TEXT("sounder"))
		{
			if (M.Id == TEXT("sounder_scull")) Sounder::Scull(Sim, B, M, Age);
			return;
		}
		const float Travel = AI.Dash / FMath::Max(1, B.Active);
		const float DX = Travel * FMath::Sin(B.Yaw), DZ = Travel * FMath::Cos(B.Yaw);
		const float IntendedX = B.X + DX, IntendedZ = B.Z + DZ;
		// The two running attacks take a single, bounded step (at most
		// 5.8 / 19 metres) then slide on the contact normal. Subdividing a
		// grazing leap can put the hound on the other side of its target.
		bool bContact = false;
		if (AI.Dash > 0 && RunningStrike(M.Id) && Travel <= .306f)
		{
			B.X = IntendedX;
			B.Z = IntendedZ;
			Sim.Place(B.X, B.Z, B.Radius);
		}
		else if (AI.Dash > 0) bContact = Sim.Move(B, DX, DZ);
		const FClearance Clearance = AI.Dash > 0 && M.Id == TEXT("chariot_charge") ? FitTeam(Sim, B) : FClearance();
		if (bContact || Clearance.bBraked)
		{
			AI.Dash = 0;
			if (M.Id == TEXT("chariot_charge"))
			{
				// The long recovery is earned by luring it into a pier or a
				// supporting column. A glancing hit on open wall only brakes it.
				Impact(Sim, B, TEXT("bronze"), B.X, B.Z, 3.4f);
				const float NX = IntendedX - B.X, NZ = IntendedZ - B.Z;
				const float Probe = (B.Radius + .06f) / FMath::Max(.00001f, Length(NX, NZ));
				if (Clearance.bPier || Sim.Blocked(B.X, B.Z, B.X + NX * Probe, B.Z + NZ * Probe))
				{
					VigilCombat::KnockDown(Sim, B, Ticks(3700));
					return;
				}
			}
		}
		if (M.Id == TEXT("leap")) B.Y = Age + 1 >= B.Active ? 0 : .85f * FMath::Sin(UE_PI * (Age + 1) / B.Active);
		Strike(Sim, B, M, Age, B);
		if (!B.Live() || B.Action != M.Id) return;
		if (M.Id == TEXT("column")) Column(Sim, B);
		if (M.Id == TEXT("sunder")) AI.bSplit = true;
	}

	static bool Watched(const FVigilSim& Sim, const FVigilBody& B)
	{
		for (const FVigilBody& P : Sim.Bodies)
		{
			if (!P.IsHero() || !P.Live()) continue;
			const float Aim = P.Input.Seq ? P.Input.Aim : P.Yaw;
			if (FMath::Abs(Delta(Heading(P, B) - Aim)) < 43.f * Rad && !Sim.Blocked(P.X, P.Z, B.X, B.Z)) return true;
		}
		return false;
	}

	static int32 FreeLamp(const FVigilSim& Sim, const FVigilBody& B)
	{
		float Best = MAX_flt;
		int32 Slot = -1;
		for (int32 I = 0; I < UE_ARRAY_COUNT(Lamps); ++I)
		{
			if (!(Sim.Lamps & (1 << I))) continue;
			bool Taken = false;
			for (const FVigilBody& Other : Sim.Bodies)
			{
				if (Other.Id != B.Id && Other.Live() && Other.Kind == TEXT("lamp_moth") && Other.Enemy.Lamp == I)
				{
					Taken = true;
					break;
				}
			}
			if (Taken) continue;
			const float D = Length(Lamps[I].X - B.X, Lamps[I].Z - B.Z);
			if (D < Best) { Slot = I; Best = D; }
		}
		return Slot;
	}

	static bool TendLamp(FVigilSim& Sim, FVigilBody& B, FVigilBody& P)
	{
		FVigilEnemyState& AI = B.Enemy;
		if (!AI.bLampTaken)
		{
			if (AI.Lamp < 0 || !(Sim.Lamps & (1 << AI.Lamp))) AI.Lamp = FreeLamp(Sim, B);
			if (AI.Lamp < 0) return false;
			const float DX = Lamps[AI.Lamp].X - B.X, DZ = Lamps[AI.Lamp].Z - B.Z;
			const float D = Length(DX, DZ), Face = FMath::Atan2(DX, DZ);
			if (D < 1.05f)
			{
				if (Sim.Tick >= AI.Ready) Start(Sim, B, *ById(B, TEXT("drink")), P);
				return true;
			}
			const FHost& Spec = VigilMonsters::Find(B.Kind);
			Steer(Sim, B, Spec, Face, Face, Spec.Speed * Sat(D / 2));
			return true;
		}
		bool Support = false;
		for (const FVigilBody& A : Sim.Bodies)
		{
			if (A.Live() && !A.IsHero() && A.Kind != TEXT("lamp_moth") && Distance(A, B) <= 7)
			{
				Support = true;
				break;
			}
		}
		if (!Support || Distance(B, P) < 3.f) return false;
		if (B.Action != TEXT("enshroud")) B.Act(Sim.Tick, TEXT("enshroud"));
		Turn(B, Heading(B, P), 145);
		return true;
	}

	static void Auras(FVigilSim& Sim)
	{
		for (FVigilBody& B : Sim.Bodies)
		{
			if (B.IsHero()) continue;
			if (B.Enemy.bShrouded && B.Shield <= 0) B.Conditions &= ~VigilCondition::Shielded;
			B.Enemy.bShrouded = false;
		}
		for (FVigilBody& B : Sim.Bodies)
		{
			if (B.IsHero()) continue;
			if (!B.Live())
			{
				ReturnLamp(Sim, B);
				continue;
			}
			if (B.Action == TEXT("spawn")) continue;
			if (B.Kind == TEXT("lamp_moth") && B.Enemy.bLampTaken)
			{
				for (FVigilBody& A : Sim.Bodies)
				{
					if (A.IsHero() || !A.Live() || A.Kind == TEXT("lamp_moth") || Distance(B, A) > 7) continue;
					A.Enemy.bShrouded = true;
					A.Conditions |= VigilCondition::Shielded;
				}
			}
			if (B.Kind == TEXT("marble_mourner"))
			{
				for (FVigilBody& P : Sim.Bodies)
					if (P.IsHero() && P.Live() && Distance(B, P) < 3.8f && !Sim.Blocked(B.X, B.Z, P.X, P.Z))
						P.Combat.AuraSlow = FMath::Max(.28f, P.Combat.AuraSlow);
			}
			if (B.Kind == TEXT("chain_warden") && B.Phase >= 2)
				Sim.Flood = FMath::Max(Sim.Flood, .22f * Sat((Sim.Tick - B.Enemy.PhaseStart) / 84.f));
		}
	}

	static bool Allowed(const FVigilBody& B, const FMove& M, float D, float Facing)
	{
		if (M.bFollowUp || D > M.Range) return false;
		if (B.Kind == TEXT("sounder"))
			return B.Phase > 1 || (M.Id != TEXT("sounder_starboard") && M.Id != TEXT("sounder_breaker"));
		if (M.Id == TEXT("lunge") && B.Enemy.Pattern == 0 && B.Id % 3 != 0) return false;
		if (M.Id == TEXT("anchor") && B.Phase < 2) return false;
		if (M.Id == TEXT("column") && (Double(B) || D < 2.6f)) return false;
		if (M.Id == TEXT("pinning_roll") && D < 6.f) return false;
		if (B.Kind == TEXT("quadriga") && !HasHead(B, M.Id)) return false;
		if (M.Id == TEXT("kick")) return FMath::Abs(Delta(Facing - B.Yaw - UE_PI)) < 52.f * Rad;
		if (M.Id == TEXT("chariot_charge") && D < 4.5f && !LooseHorse(B)) return false;
		return FMath::Abs(Delta(Facing - B.Yaw)) <= 9.f * Rad;
	}

	static void MirrorRoll(FVigilSim& Sim, FVigilBody& B, int32 Age)
	{
		if (Age >= B.Active) return;
		if (Age % 10 == 0 && B.Boons.Contains(TEXT("ember_step")))
			VigilCombat::Detail::Zone(Sim, B, TEXT("fire"), B.X, B.Z, 1.25f, 150);
		Advance(Sim, B, B.Yaw, B.Enemy.Dash / B.Active);
	}

	static bool MirrorDefence(FVigilSim& Sim, FVigilBody& B, const FVigilBody& P, float D, float Facing)
	{
		FVigilEnemyState& AI = B.Enemy;
		if (B.Kind != TEXT("echo") || Sim.Tick < AI.SpecialReady || Sim.Tick < AI.Ready) return false;
		const int32 Age = Sim.Tick - P.ActionTick;
		const int32 Lead = P.Windup - Age;
		const bool bFacing = FMath::Abs(Delta(Facing - B.Yaw)) <= 54.f * Rad;
		const bool bGlass = B.Boons.Contains(TEXT("clear_pane"));
		if (bFacing && (bGlass || B.Boons.Contains(TEXT("gold_answer"))))
		{
			bool bIncoming = D < 4.15f && P.Active && Lead > 0 && Lead <= 4 && Age >= 3;
			for (const FVigilShot& Shot : Sim.Shots)
			{
				if (!Shot.Friendly || Shot.By != P.Id) continue;
				const float X = B.X - Shot.X, Z = B.Z - Shot.Z;
				const float Speed2 = Shot.Vx * Shot.Vx + Shot.Vz * Shot.Vz;
				const float T = (X * Shot.Vx + Z * Shot.Vz) / FMath::Max(.001f, Speed2);
				if (T > 0 && T <= .11f && Length(X - Shot.Vx * T, Z - Shot.Vz * T) < B.Radius + Shot.Combat.Radius)
				{
					bIncoming = true;
					break;
				}
			}
			if (bIncoming)
			{
				B.Act(Sim.Tick, TEXT("guard"), 0, 8, 11);
				AI.SpecialReady = Sim.Tick + 330;
				return true;
			}
		}
		// Match the original's roll with a visible delay. A committed
		// overhead can also bait the step, leaving the landing vulnerable.
		const bool bFollow = P.Action == TEXT("dodge") && Age >= 6 && Age <= 14 && D < 8;
		const bool bEvade = D < 3.9f && P.Windup >= 15 && P.Active > 0 && Lead > 4 && Lead <= 11;
		const bool bRiver = B.Boons.Contains(TEXT("river_step"));
		if (!(bFollow || bEvade) || !(bRiver || bGlass || B.Boons.Contains(TEXT("ember_step")) || TwoTanks(B))) return false;
		const float Lane = Facing + Side(B) * 105.f * Rad;
		const float Current = bRiver ? (B.Combat.Soaked > Sim.Tick ? 1.f : .5f) : 0.f;
		const float Travel = 2.8f + .7f * Current;
		const float X = B.X + Travel * FMath::Sin(Lane), Z = B.Z + Travel * FMath::Cos(Lane);
		if (Sim.Blocked(B.X, B.Z, X, Z)) return false;
		AI.Dash = Travel;
		B.Act(Sim.Tick, TEXT("dodge"), 0, 22, 12);
		B.Yaw = Lane;
		B.Combat.Grace = Sim.Tick + 8;
		AI.SpecialReady = Sim.Tick + 330;
		FVigilEvent& E = Sim.Emit(TEXT("dodge"), B.Id);
		E.X = B.X; E.Z = B.Z; E.Yaw = B.Yaw;
		if (bRiver) { E.Move = TEXT("river_step"); E.Element = TEXT("water"); E.Power = Current; }
		if (TwoTanks(B))
		{
			B.Combat.bBrine = !B.Combat.bBrine;
			FVigilEvent& Switch = Sim.Emit(TEXT("impact"), B.Id);
			Switch.Move = TEXT("two_tanks"); Switch.On = B.Combat.bBrine;
			Switch.Element = Switch.Material = Switch.On ? TEXT("water") : TEXT("fire");
			Switch.X = B.X; Switch.Y = B.Y + .6f * B.Height; Switch.Z = B.Z;
		}
		MirrorRoll(Sim, B, 0);
		return true;
	}

	static void Decide(FVigilSim& Sim, FVigilBody& B, FVigilBody& P, int32& Busy, int32 Slots)
	{
		const FHost& Spec = VigilMonsters::Find(B.Kind);
		FVigilEnemyState& AI = B.Enemy;
		B.Target = AI.Target = P.Id;
		if (B.Kind == TEXT("lamp_moth") && TendLamp(Sim, B, P)) return;
		if (B.Action != TEXT("locomotion")) B.Act(Sim.Tick, TEXT("locomotion"));
		const float Facing = Heading(B, P);
		const float D = Distance(B, P);
		const bool bArcher = B.Kind == TEXT("cinder_archer");
		const bool bHound = B.Kind == TEXT("gilt_hound");
		const bool bRanged = bArcher || (B.Kind == TEXT("echo") &&
			(B.EchoOf == TEXT("toxotes") || B.EchoOf == TEXT("kandelaptes") || B.EchoOf == TEXT("alchemist")));
		const bool bBlocked = Sim.Blocked(B.X, B.Z, P.X, P.Z);
		if (!bBlocked && MirrorDefence(Sim, B, P, D, Facing)) return;
		const bool bFree = (Busy < Slots || (B.IsBoss() && !Double(B))) && Sim.Tick >= AI.Ready;
		const TConstArrayView<FMove> List = Moves(B);
		const float Top = MaxSpeed(B, Spec, Sim.Tick);
		if (B.Kind == TEXT("sounder") && !bFree && !bBlocked)
		{
			// Once the buried blades lift, the hull glides into reach.
			// Leave room at the bow and never carry an armed warning.
			Steer(Sim, B, Spec, Facing, Facing, Top * Sat((D - 1.95f) / 1.35f));
			return;
		}
		if (bFree && !bBlocked)
		{
			for (int32 J = 0; J < List.Num(); ++J)
			{
				const int32 Index = (AI.Pattern + J) % List.Num();
				const FMove& M = List[Index];
				if (M.Id == TEXT("foundry_toll") && Sim.Tick < AI.SpecialReady) continue;
				if (M.Id == TEXT("shoulder_break") && Sim.Tick < B.Cooldowns[0]) continue;
				if (M.Id == TEXT("harvest") && Sim.Tick < B.Cooldowns[2]) continue;
				if (!Allowed(B, M, D, Facing)) continue;
				if (bArcher && D < 6.5f && Sim.Tick - AI.Ready < Reposition) break;
				const float Speed = FMath::Min(Top, Length(B.Vx, B.Vz));
				const float Brake = Spec.Acceleration * 1.8f / Hz;
				if (Speed > Brake && B.Combat.Pinned <= Sim.Tick)
				{
					Turn(B, Facing, Spec.Turn);
					Advance(Sim, B, FMath::Atan2(B.Vx, B.Vz), (Speed - Brake) / Hz);
					return;
				}
				if (bArcher && Crossfire(Sim, B, P)) { Turn(B, Facing, Spec.Turn); return; }
				if (B.Kind == TEXT("sounder"))
				{
					// Bring a flank to bear before sculling. Once planted,
					// neither the warnings nor the prow follow the target.
					float Aim = Facing;
					if (M.Id == TEXT("sounder_scull"))
						Aim += (Delta(B.Yaw - Facing) < 0 ? -1.f : 1.f) * 70.f * Rad;
					if (FMath::Abs(Delta(Aim - B.Yaw)) > 3.f * Rad)
					{
						Turn(B, Aim, Spec.Turn);
						return;
					}
					B.Yaw = Delta(Aim);
				}
				AI.bLeading = M.Id == TEXT("hook") && AI.Pattern == Index + 1;
				AI.Pattern = Index + 1;
				Start(Sim, B, M, P);
				++Busy;
				return;
			}
		}
		const float Flank = Side(B);
		const float Near = bRanged ? (bArcher ? 10.f : 6.f) : NearLane + (B.Id % 3) * .48f;
		float Angle = Facing, Speed = Top;
		if (bBlocked) Angle += Flank * UE_PI / 4;
		else if (bRanged && D < Near)
		{
			Angle += UE_PI + Flank * UE_PI / 6;
			Speed *= Sat((Near - D) / 1.45f);
		}
		else if (!bFree && D < Near + NearLane)
		{
			Angle += Flank * (UE_PI / 2 + FMath::Clamp(Near - D, -1.f, 1.f));
			Speed *= .65f;
		}
		else
		{
			Speed *= Sat((D - B.Radius - P.Radius) / 1.45f);
			if (bHound) Angle += Flank * .64f * Sat((D - List[0].Range) / 3);
		}
		Steer(Sim, B, Spec, Angle, Facing, Speed);
	}

#include "VigilHour.inl"
#include "VigilKeeper.inl"

	static bool WeaponAfterHeroes(FName Kind)
	{
		return Kind == TEXT("drowned_oarsman") || Kind == TEXT("cinder_archer") ||
			Kind == TEXT("gilt_hound") || Kind == TEXT("bronze_sentinel") || Kind == TEXT("chain_warden");
	}

	static void Think(FVigilSim& Sim, FVigilBody& B, int32& Busy, int32 Slots, FPendingAttacks* Pending)
	{
		FVigilEnemyState& AI = B.Enemy;
		if (Double(B))
		{
			const FVigilBody* Queen = Sim.Find(AI.Owner);
			if (!Queen || !Queen->Live()) { ShatterDouble(Sim, B); return; }
		}
		if (B.Combat.ExecutionOwner || B.FrozenUntil > Sim.Tick) return;
		if (!AI.Move.IsNone() && AI.Move != B.Action) Interrupt(Sim, B);
		// A downed solo player waits for second wind. The Keeper must
		// finish his steps on time even with no current attack target.
		if (B.Kind == TEXT("keeper") &&
			(B.Action == TEXT("keeper_snuff") || B.Action == TEXT("keeper_draw")))
		{
			Keeper::AdvanceRitual(Sim, B);
			return;
		}
		FVigilBody* P = Acquire(Sim, B);
		if (!P) return;
		const int32 Age = Sim.Tick - B.ActionTick;
		if (B.Action == TEXT("spawn") && Age < B.Duration()) return;
		if (B.Kind == TEXT("keeper"))
		{
			Keeper::Step(Sim, B, *P, Age);
			return;
		}
		if (B.Kind == TEXT("horologist"))
		{
			Hour::Step(Sim, B, *P, Age);
			return;
		}
		PhaseChange(Sim, B, *P);
		if (B.Kind == TEXT("marble_mourner"))
		{
			AI.bWatching = Watched(Sim, B);
			if (AI.bWatching && (B.Action == TEXT("locomotion") || B.Action == TEXT("petrified")
				|| (B.Action == TEXT("lament") && Age < B.Windup) || Age >= B.Duration()))
			{
				if (!AI.Move.IsNone()) Interrupt(Sim, B);
				if (B.Action != TEXT("petrified")) B.Act(Sim.Tick, TEXT("petrified"));
				return;
			}
		}
		const FMove* M = ById(B, AI.Move);
		if (Sim.Tick - B.ActionTick < B.Duration())
		{
			// In the first roster all fighters move before weapon contact, then
			// hero attacks can interrupt an incoming blow on its first active tick.
			// The Warden's continuous pull and eruptions belong to the AI pass.
			const int32 ActiveAge = Sim.Tick - B.ActionTick - B.Windup;
			if (M && Pending && ActiveAge >= 0 && ActiveAge < B.Active &&
				M->Id != TEXT("anchor") && WeaponAfterHeroes(B.Kind)) Pending->Add(B.Id);
			else if (M) Act(Sim, B, *P, *M);
			else if (B.Action == TEXT("dodge") && B.Kind == TEXT("echo")) MirrorRoll(Sim, B, Age);
			return;
		}
		if (M && B.Kind == TEXT("sounder") && Sounder::Paired(M->Id) && B.Recovery == 6)
		{
			const FName Reply = M->Id == TEXT("sounder_port") ? TEXT("sounder_starboard") : TEXT("sounder_port");
			Start(Sim, B, *ById(B, Reply), *P);
			B.Recovery = Ticks(1600);
			return;
		}
		if (M && !M->Next.IsNone())
		{
			if (const FMove* Follow = ById(B, M->Next))
			{
				Start(Sim, B, *Follow, *P);
				return;
			}
		}
		if (B.Action == TEXT("staggered")) B.Stagger = 0;
		if (B.Action == TEXT("spawn") && B.Kind == TEXT("gilt_hound")) AI.Ready = Sim.Tick + Reposition;
		if (M)
		{
			if (!B.IsBoss() || Double(B)) AI.Ready = Sim.Tick + Reposition;
			if (B.Kind == TEXT("sounder") && Sounder::Paired(M->Id) && Distance(B, *P) > 3.05f)
				AI.Ready = Sim.Tick + Ticks(B.Phase == 1 ? 1200 : 900);
			Interrupt(Sim, B);
		}
		// A stagger or execution during the wind-up earns its entire window.
		// On recovery, give the phase transition a fresh, fully warned cast.
		if (AI.bSunderPending && !AI.bSplit)
		{
			Start(Sim, B, *ById(B, TEXT("sunder")), *P);
			return;
		}
		Decide(Sim, B, *P, Busy, Slots);
	}

	void Step(FVigilSim& Sim, FPendingAttacks* Pending)
	{
		if (Pending) Pending->Reset();
		Sim.Warnings.RemoveAll([&Sim](const FVigilWarning& W){ return W.Lands < Sim.Tick; });
		Auras(Sim);
		int32 Busy = 0;
		const int32 Members = EnemyParty(Sim);
		const int32 Extra = Sim.Practice.IsNone() && Sim.Oaths.Contains(TEXT("all_at_once")) ? (Members >= 3 ? 2 : 1) : 0;
		const int32 Slots = 2 + FMath::Max(0, Members - 1) + Extra;
		for (const FVigilBody& B : Sim.Bodies)
			if (B.Live() && !B.Enemy.Move.IsNone() &&
				Sim.Tick - B.ActionTick < B.Windup + B.Active + FMath::Min(B.Recovery, TokenRest)) ++Busy;
		TArray<int32, TInlineAllocator<2>> Splits;
		for (FVigilBody& B : Sim.Bodies)
		{
			if (B.IsHero() || !B.Live()) continue;
			if (!B.Combat.ExecutionOwner) B.Enemy.PendingRegion = -1;
			// Earlier fighters steer around the later fighters' old positions.
			if (Sim.Original && !B.Combat.ExecutionOwner && B.Action != TEXT("spawn"))
				VigilCombat::ApplyPush(Sim, B);
			Think(Sim, B, Busy, Slots, Pending);
			if (B.Kind == TEXT("sounder") && B.Live()) Sounder::Wake(Sim, B);
			if (B.Kind == TEXT("quadriga")) FitTeam(Sim, B);
			if (B.Enemy.bSplit) Splits.Add(B.Id);
		}
		for (int32 Id : Splits) Split(Sim, Id);
	}

	void Contacts(FVigilSim& Sim, const FPendingAttacks& Pending)
	{
		for (int32 Id : Pending)
		{
			FVigilBody* B = Sim.Find(Id);
			if (!B || !B->Live() || B->Combat.ExecutionOwner || B->FrozenUntil > Sim.Tick ||
				B->Enemy.Move.IsNone() || B->Enemy.Move != B->Action) continue;
			const int32 Age = Sim.Tick - B->ActionTick - B->Windup;
			if (Age < 0 || Age >= B->Active) continue;
			const FMove* M = ById(*B, B->Action);
			if (!M) continue;
			if (FVigilBody* P = Acquire(Sim, *B)) Act(Sim, *B, *P, *M);
		}
	}

	// The carriage can block movement even when its axle is more than two
	// metres from the rider's target. Preserve free space alongside the flanks.
	static bool Overlap(const FVigilBody& A, const FVigilBody& B, float& X, float& Z, float& R)
	{
		const bool bTeamA = A.Kind == TEXT("quadriga"), bTeamB = B.Kind == TEXT("quadriga");
		if (bTeamA == bTeamB) return X * X + Z * Z < R * R - 1.e-6f;
		const FVigilBody& TeamBody = bTeamA ? A : B;
		const float S = bTeamA ? -1.f : 1.f;
		const float Radius = bTeamA ? B.Radius : A.Radius;
		if (X * X + Z * Z > FMath::Square(Radius + 4.3f)) return false;
		const FTeam Team(TeamBody, EContact::Floor);
		const float CX = X, CZ = Z;
		float Depth = 0;
		for (int32 I = 0; I < Team.Count; ++I)
		{
			const FSurface& P = Team.Parts[I];
			const float DX = CX - (P.X - TeamBody.X) * S, DZ = CZ - (P.Z - TeamBody.Z) * S;
			const float D2 = DX * DX + DZ * DZ, Sum = Radius + P.R;
			if (D2 >= Sum * Sum - 1.e-6f) continue;
			const float D = Sum - FMath::Sqrt(D2);
			if (D <= Depth) continue;
			Depth = D;
			X = DX; Z = DZ; R = Sum;
		}
		return Depth > 0;
	}

	// Discrete contacts are resolved after all relative sweeps. The first pass
	// favours a heavy body. Later passes share work so a wall cannot trap it.
	static bool FreeLocation(FVigilSim& Sim, FVigilBody& B)
	{
		const float X = B.X, Z = B.Z;
		for (int32 I = 1; I < 160; ++I)
		{
			const float R = I * .025f;
			for (int32 J = 0; J < 16; ++J)
			{
				const float Angle = J * (UE_PI / 8);
				float PX = X + FMath::Sin(Angle) * R, PZ = Z + FMath::Cos(Angle) * R;
				Sim.Place(PX, PZ, B.Radius);
				bool bFree = true;
				for (const FVigilBody& Other : Sim.Bodies)
				{
					float DX = PX - Other.X, DZ = PZ - Other.Z, RSum = B.Radius + Other.Radius;
					if (Other.Id != B.Id && Other.Live() && Overlap(B, Other, DX, DZ, RSum))
					{
						bFree = false;
						break;
					}
				}
				if (bFree) { B.X = PX; B.Z = PZ; return true; }
			}
		}
		return false;
	}

	static void SeparateBodies(FVigilSim& Sim)
	{
		for (int32 Pass = 0; Pass < 40; ++Pass)
		{
			bool Moved = false;
			for (int32 I = 1; I < Sim.Bodies.Num(); ++I)
			{
				FVigilBody& A = Sim.Bodies[I];
				if (!A.Live()) continue;
				for (int32 J = 0; J < I; ++J)
				{
					FVigilBody& B = Sim.Bodies[J];
					if (!B.Live()) continue;
					float X = A.X - B.X, Z = A.Z - B.Z, R = A.Radius + B.Radius;
					if (!Overlap(A, B, X, Z, R)) continue;
					const float D2 = X * X + Z * Z;
					Moved = true;
					const float D = FMath::Sqrt(D2);
					const float Gap = R - D + (Pass > 20 ? .025f : .001f);
					const float DX = D > .00001f ? X * Gap / D : Gap, DZ = D > .00001f ? Z * Gap / D : 0.f;
					const bool FixedA = Locked(A, Sim.Tick), FixedB = Locked(B, Sim.Tick);
					float Share = .5f;
					if (FixedA != FixedB) Share = FixedA ? 0.f : 1.f;
					else if (Pass == 0)
					{
						if (A.IsBoss() || A.FrozenUntil > Sim.Tick) Share = 0;
						else if (B.IsBoss() || B.FrozenUntil > Sim.Tick) Share = 1;
					}
					// A planted player can push a wheel or the exposed tail
					// into a column even after AI movement has been resolved.
					if (Share > 0)
					{
						Sim.Move(A, DX * Share, DZ * Share);
						if (A.Kind == TEXT("quadriga")) FitTeam(Sim, A);
					}
					if (Share < 1)
					{
						Sim.Move(B, DX * (Share - 1), DZ * (Share - 1));
						if (B.Kind == TEXT("quadriga")) FitTeam(Sim, B);
					}
				}
			}
			if (!Moved) return;
		}
		// Only reach this for a pinned pair beside a pier, or a dense, locked
		// crowd. Search locally before moving an attacker off a fixed warning.
		for (int32 I = 1; I < Sim.Bodies.Num(); ++I)
		{
			FVigilBody& A = Sim.Bodies[I];
			if (!A.Live()) continue;
			for (int32 J = 0; J < I; ++J)
			{
				FVigilBody& B = Sim.Bodies[J];
				float X = A.X - B.X, Z = A.Z - B.Z, R = A.Radius + B.Radius;
				if (!B.Live() || !Overlap(A, B, X, Z, R)) continue;
				const bool Fixed = Locked(A, Sim.Tick);
				if (!FreeLocation(Sim, Fixed ? B : A)) FreeLocation(Sim, Fixed ? A : B);
			}
		}
	}

	void Separate(FVigilSim& Sim)
	{
		SeparateBodies(Sim);
		// Final player positions include knockback, rolls and any deaths from
		// projectile resolution. Arbitrate the one shared flame exactly once.
		for (FVigilBody& B : Sim.Bodies)
			if (B.Kind == TEXT("keeper")) Keeper::Resolve(Sim, B);
		for (FVigilBody& B : Sim.Bodies)
			if (B.Action == TEXT("hour_noon") && B.Live()) Hour::Latch(Sim, B);
		// Melee charges and evasions can displace a reader after the AI
		// step. Publish the final muzzle line on that same frame.
		for (FVigilWarning& W : Sim.Warnings)
		{
			if (W.Lands > Sim.Tick && (W.Move == TEXT("hour_sight") || Hour::Sweep(W.Move)))
			{
				if (const auto* Keeper = Sim.Find(W.By))
				{
					const float R = W.Move == TEXT("hour_sight") ? VigilHour::BladeInner : 0.f;
					W.X = Keeper->X + R * FMath::Sin(Keeper->Yaw);
					W.Z = Keeper->Z + R * FMath::Cos(Keeper->Yaw);
				}
				continue;
			}
			if (W.Lands <= Sim.Tick || (!CrossbowShot(W.Move) && W.Move != TEXT("glyph_1"))) continue;
			const FVigilBody* B = Sim.Find(W.By);
			if (B && B->Kind == TEXT("echo") && B->Action == W.Move)
				AimOrigin(*B, W.Move, W.X, W.Z);
		}
	}

	static bool CheckWeaponContact(FString& Error)
	{
		const auto Fail = [&Error](const TCHAR* What){ Error = FString(TEXT("Weapon contact: ")) + What; return false; };
		FVigilSim S;
		S.Reset(311, TEXT("gilded"), TEXT("dusk"), false);
		S.Phase = TEXT("wave");
		S.Tick = 180;
		FVigilBody& P = S.AddHero(FVigilBuild(), TEXT("Witness"));
		P.X = P.PrevX = 0; P.Z = P.PrevZ = 3; P.Yaw = UE_PI;
		FVigilBody& B = S.Spawn(TEXT("echo"), 0, 0);
		B.EchoOf = TEXT("martim");
		B.Enemy.Owner = P.Id;
		const FMove& Thrust = Moves(B)[0];
		Start(S, B, Thrust, P);
		const auto& Weapon = VigilCombat::Detail::Weapon(B.EchoOf).Light[0];
		for (int32 I = 0; I < B.Windup; ++I)
		{
			if (I) { ++S.Tick; Track(S, B, P, Thrust); }
			if (S.Warnings.Num() != 1 || FMath::Abs(S.Warnings[0].Length + B.Z - Weapon.Reach - Weapon.Step) > .001f)
				return Fail(TEXT("spear step and telegraph disagree"));
		}
		if (FMath::Abs(B.Z - Weapon.Step) > .001f || !Touches(B, P, Thrust, 0))
			return Fail(TEXT("Echo spear did not arrive at full reach"));
		P.Z = P.PrevZ = B.Z + Weapon.Reach + P.Radius + .05f;
		B.PrevZ = B.Z;
		if (Touches(B, P, Thrust, 0)) return Fail(TEXT("Echo thrust beyond the spearhead"));
		B.EchoOf = TEXT("alchemist");
		const FMove& Flame = Moves(B).Last();
		P.X = B.X + 1.f; P.Z = B.Z + 2.f;
		Start(S, B, Flame, P);
		if (S.Warnings.Num() != 1 || S.Warnings[0].Angle != 40 || S.Warnings[0].Radius != 9 || Touches(B, P, Flame, 0))
			return Fail(TEXT("Wildfire reached outside its cone"));
		B.Build.Talents.Add(TEXT("sun_fountain"));
		Start(S, B, Flame, P);
		if (S.Warnings.Num() != 1 || S.Warnings[0].Angle != 64 || !Touches(B, P, Flame, 0) ||
			Touches(B, P, Flame, 11) || !Touches(B, P, Flame, 12))
			return Fail(TEXT("Sun Fountain angle or pulse timing"));
		P.X = P.PrevX = 0;
		B.Kind = TEXT("bronze_sentinel"); Init(B);
		B.X = B.PrevX = B.Z = B.PrevZ = B.Yaw = 0;
		B.Trait = TEXT("twinned");
		P.Z = P.PrevZ = 6;
		const FMove& Stomp = *ById(B, TEXT("stomp"));
		Start(S, B, Stomp, P);
		S.Tick += B.Windup;
		Step(S);
		if (!B.Enemy.TwinAt) return Fail(TEXT("missing mirrored stomp"));
		// Simulate a brief hitstop followed by a shove during recovery.
		for (FVigilWarning& W : S.Warnings) if (W.Move == TEXT("reflection")) W.Lands += 4;
		B.ActionTick += 4;
		B.X = B.PrevX = 8;
		P.Z = P.PrevZ = 3;
		const float Before = P.Hp;
		S.Tick = B.Enemy.TwinAt;
		Step(S);
		if (P.Hp != Before || B.Enemy.TwinAt != S.Tick + 4) return Fail(TEXT("reflection fired before its warning"));
		S.Tick += 4;
		Step(S);
		if (P.Hp >= Before || B.Enemy.TwinAt) return Fail(TEXT("reflection left the marked floor"));
		return true;
	}

	static bool CheckMirror(FString& Error)
	{
		const auto Fail = [&Error](const TCHAR* What){ Error = FString(TEXT("Echo: ")) + What; return false; };
		FVigilSim S;
		S.Reset(139, TEXT("gilded"), TEXT("dusk"), false);
		S.Watch = 12;
		S.Phase = TEXT("wave");
		S.Tick = 100;
		FVigilBody& P = S.AddHero(FVigilBuild(), TEXT("Witness"));
		P.X = P.PrevX = 0; P.Z = P.PrevZ = 3; P.Yaw = UE_PI;
		FVigilBody& B = S.Spawn(TEXT("echo"), 0, 0);
		B.EchoOf = P.Kind; B.Enemy.Owner = P.Id;
		S.Tick += B.Duration();
		B.Act(S.Tick, TEXT("locomotion"));
		for (const TCHAR* Name : {TEXT("ember_step"), TEXT("kindling"), TEXT("lit_edge"), TEXT("gold_answer"),
			TEXT("last_leaf"), TEXT("gilders_hand"), TEXT("deep_voice"), TEXT("toll"), TEXT("aftersound")})
			B.Boons.Add(Name);
		P.Act(S.Tick - 6, TEXT("dodge"), 0, 30);
		Step(S);
		if (B.Action != TEXT("dodge") || S.Fields.Num() != 1 || !S.Fields[0].Combat.bHostile)
			return Fail(TEXT("ember trail on mirrored dodge"));
		S.Tick += 10;
		Step(S);
		if (S.Fields.Num() != 2) return Fail(TEXT("trail spacing"));
		S.Tick += 360;
		B.X = B.Z = B.PrevX = B.PrevZ = B.Yaw = 0;
		P.Act(S.Tick - 9, TEXT("thrust_1"), 12, 8, 10);
		Step(S);
		if (B.Action != TEXT("guard") || B.Active != 8) return Fail(TEXT("timed guard"));
		B.EchoOf = TEXT("martim");
		const FMove& Ultimate = Moves(B).Last();
		P.Act(S.Tick, TEXT("locomotion"));
		P.Z = P.PrevZ = 6;
		Start(S, B, Ultimate, P);
		S.Tick += B.Windup;
		Step(S);
		if (B.Enemy.TwinAt != S.Tick + 48 || !S.Warnings.FindByPredicate([](const FVigilWarning& W)
			{ return W.Move == TEXT("aftersound") && W.Radius == 3.2f; })) return Fail(TEXT("delayed bell warning"));
		P.Z = P.PrevZ = 2;
		S.Tick += 48;
		Step(S);
		if (P.Hp >= P.MaxHp || !P.Combat.Rung) return Fail(TEXT("reflected bronze set"));
		B.Hp = B.MaxHp * .31f;
		VigilCombat::Detail::Hurt(S, B, .02f * B.MaxHp, &P);
		Step(S);
		if (B.Shield != 40) return Fail(TEXT("single Last Leaf shield"));
		// Reflections share a side clock, separate from the heroes. Hitting
		// at full health cannot spend it, and every shatter still deals damage.
		FVigilBody& Ally = S.Spawn(TEXT("echo"), -1, 0);
		B.Hp = B.MaxHp; Ally.Hp = Ally.MaxHp; P.Hp = P.MaxHp;
		P.Act(S.Tick, TEXT("locomotion"));
		CrackGold(S, B, P);
		if (S.EchoGoldenHourReady != 0) return Fail(TEXT("wasted Golden Hour on full health"));
		Ally.Hp -= 30; B.Hp -= 30;
		CrackGold(S, B, P);
		const int32 Ready = S.Tick + 180;
		if (Ally.Hp != Ally.MaxHp - 22 || B.Hp != B.MaxHp - 22 ||
			S.EchoGoldenHourReady != Ready || S.GoldenHourReady != 0)
			return Fail(TEXT("reflections did not share a Golden Hour"));
		Ally.Boons = B.Boons;
		const float Health = P.Hp;
		S.Tick = Ready - 1;
		CrackGold(S, Ally, P);
		if (B.Hp != B.MaxHp - 22 || P.Hp >= Health) return Fail(TEXT("early heal or lost shatter"));
		S.Tick = Ready;
		CrackGold(S, Ally, P);
		if (B.Hp != B.MaxHp - 14 || S.EchoGoldenHourReady != Ready + 180)
			return Fail(TEXT("Golden Hour did not reopen for a different Echo"));
		return true;
	}

	static bool CheckEchoChords(FString& Error)
	{
		const auto Fail = [&Error](const TCHAR* Why){ Error = FString(TEXT("Echo chord: ")) + Why; return false; };
		FVigilSim S;
		S.Reset(924, TEXT("gilded"), TEXT("dusk"));
		S.Watch = 12; S.Tick = 180; S.Phase = TEXT("wave");
		FVigilBody& P = S.AddHero(FVigilBuild(), TEXT("First"));
		FVigilBody& Q = S.AddHero(FVigilBuild(), TEXT("Second"));
		P.X = P.PrevX = 0; P.Z = P.PrevZ = 2;
		Q.X = Q.PrevX = .1f; Q.Z = Q.PrevZ = 2.7f;
		FVigilBody& B = S.Spawn(TEXT("echo"), 0, 0);
		B.EchoOf = P.Kind; B.Enemy.Owner = P.Id;
		B.Boons.Add(TEXT("undertow"));
		B.Boons.Add(TEXT("river_step"));
		B.Boons.Add(TEXT("cool_blood"));
		const FMove* Spear = ById(B, TEXT("thrust_1"));
		if (!Spear || EchoWeapon(TEXT("glass_shard")) || EchoWeapon(TEXT("undertow_echo")))
			return Fail(TEXT("wrong weapon list"));
		for (int32 N = 1; N <= 3; ++N)
		{
			Start(S, B, *Spear, P);
			S.Tick += B.Windup;
			Step(S);
			if (B.Enemy.EchoBeat != N || (N < 3 && (P.Combat.Soaked || !S.Fields.IsEmpty())))
				return Fail(TEXT("undertow before the third release"));
		}
		if (P.Combat.Soaked != S.Tick + 360 || P.Combat.PushZ >= 0 || Q.Combat.Soaked || B.Combat.Haste ||
			S.Fields.Num() != 1 || !S.Fields[0].Combat.bHostile || S.Fields[0].Until != S.Tick + 60)
			return Fail(TEXT("single target, pull and wet eligibility"));
		Interrupt(S, B);
		if (S.Warnings.Num() != 1 || S.Warnings[0].Move != TEXT("undertow_echo") ||
			S.Warnings[0].Lands != S.Tick + 60 || S.Warnings[0].Radius != 2.2f)
			return Fail(TEXT("lost the detached warning"));
		EchoContact(S, B, P, Spear->Id, false);
		const int32 Until = B.Combat.Haste;
		if (Until != S.Tick + 120 || MaxSpeed(B, VigilMonsters::Find(B.Kind), S.Tick) <= VigilMonsters::Find(B.Kind).Speed)
			return Fail(TEXT("wet contact did not accelerate the Echo"));
		S.Tick += 59;
		EchoContact(S, B, P, Spear->Id, false);
		if (B.Combat.Haste != Until) return Fail(TEXT("wet reward refreshed too soon"));
		FVigilField& Pier = S.Fields.AddDefaulted_GetRef();
		Pier.Kind = TEXT("column"); Pier.R = .36f; Pier.X = 0; Pier.Z = 3; Pier.Until = S.Tick + 30;
		P.Z = P.PrevZ = 4;
		Q.X = Q.PrevX = 0; Q.Z = Q.PrevZ = 2;
		const float First = P.Hp, Second = Q.Hp;
		VigilCombat::Fields(S);
		if (Q.Hp != Second) return Fail(TEXT("early pulse"));
		++S.Tick;
		VigilCombat::Fields(S);
		if (P.Hp != First || Q.Hp != Second - 12 || !S.Warnings.IsEmpty())
			return Fail(TEXT("pulse left its warning or crossed a column"));
		S.Fields.Reset();
		B.Act(S.Tick, TEXT("locomotion"));
		B.Combat.Soaked = S.Tick + 1;
		P.Act(S.Tick - 6, TEXT("dodge"), 0, 30);
		if (!MirrorDefence(S, B, P, 4, 0)) return Fail(TEXT("no River Step"));
		if (S.Events.Last().Move != TEXT("river_step") || S.Events.Last().Power != 1.f)
			return Fail(TEXT("soaked River Step cue"));
		for (int32 Age = 1; Age < B.Active; ++Age) { ++S.Tick; MirrorRoll(S, B, Age); }
		if (FMath::Abs(Length(B.X, B.Z) - 3.5f) > .001f || !S.Fields.IsEmpty())
			return Fail(TEXT("River Step changed length or left fire"));
		S.Tick += 360;
		B.X = B.Z = B.PrevX = B.PrevZ = B.Yaw = 0;
		P.Act(S.Tick - 6, TEXT("dodge"), 0, 30);
		if (!MirrorDefence(S, B, P, 4, 0) || S.Events.Last().Move != TEXT("river_step") ||
			S.Events.Last().Power != .5f) return Fail(TEXT("dry River Step cue"));
		for (int32 Age = 1; Age < B.Active; ++Age) { ++S.Tick; MirrorRoll(S, B, Age); }
		if (FMath::Abs(Length(B.X, B.Z) - 3.15f) > .001f || !S.Fields.IsEmpty())
			return Fail(TEXT("dry River Step range"));
		S.Tick += 360;
		B.X = B.Z = B.PrevX = B.PrevZ = B.Yaw = 0;
		B.Boons.Reset(); B.Boons.Add(TEXT("clear_pane"));
		P.Act(S.Tick - 9, TEXT("thrust_1"), 12, 8, 10);
		if (!MirrorDefence(S, B, P, 4, 0) || B.Action != TEXT("guard"))
			return Fail(TEXT("Clear Pane could not raise a guard"));
		B.EchoOf = TEXT("toxotes"); B.Enemy.EchoBeat = 2;
		B.Boons.Add(TEXT("undertow"));
		P.Act(S.Tick, TEXT("locomotion"));
		const FMove* Arrow = ById(B, TEXT("shot_1"));
		if (!Arrow) return Fail(TEXT("missing reflected shot"));
		Start(S, B, *Arrow, P);
		Release(S, B, *Arrow);
		B.Enemy.EchoBeat = 1;
		if (S.Shots.Num() != 1 || !S.Shots[0].Combat.bFinisher)
			return Fail(TEXT("delayed arrow did not keep its beat"));
		return true;
	}

	// Send one ordinary attack after a 450 ms reaction. The farthest
	// station is just inside the first toll's maximum selection range.
	// No preloaded shot, hit callback or weapon timing override is used.
	static bool CheckBellReply(FName Hero, float DistanceMetres)
	{
		FVigilSim S;
		S.Reset(418, TEXT("gilded"), TEXT("dusk"));
		S.Tick = 180; S.Phase = TEXT("wave");
		FVigilBuild Build;
		Build.Hero = Hero;
		FVigilBody& P = S.AddHero(Build, TEXT("Witness"));
		P.X = P.PrevX = DistanceMetres * FMath::Sin(21.f * Rad);
		P.Z = P.PrevZ = DistanceMetres * FMath::Cos(21.f * Rad);
		FVigilBody& B = S.Spawn(TEXT("bellfounder"), 0, 0);
		B.Yaw = 0;
		P.Yaw = Heading(P, B);
		Start(S, B, *ById(B, TEXT("foundry_echo")), P);
		const int32 Opens = S.Tick;
		const int32 Lands = Opens + B.Windup;
		while (S.Tick + 1 < Lands)
		{
			FVigilInput C;
			C.Aim = P.Yaw; C.LockId = B.Id;
			if (S.Tick + 1 == Opens + Ticks(450)) C.Buttons = VigilButton::Light;
			S.Input(P.Id, C);
			S.Events.Reset();
			S.Step();
			for (const FVigilEvent& E : S.Events)
				if (E.Type == TEXT("bellSilenced") && E.Target == P.Id && E.By == B.Id)
					return B.Action == TEXT("staggered") && S.Warnings.IsEmpty();
		}
		return false;
	}

	static bool CheckBellfounder(FString& Error)
	{
		const auto Fail = [&Error](const TCHAR* Why){ Error = FString(TEXT("Bellfounder: ")) + Why; return false; };
		FVigilSim S;
		S.Reset(418, TEXT("gilded"), TEXT("dusk"));
		S.Tick = 180; S.Phase = TEXT("wave");
		FVigilBody& P = S.AddHero(FVigilBuild(), TEXT("Witness"));
		P.X = P.PrevX = 0; P.Z = P.PrevZ = 7; P.Yaw = UE_PI;
		FVigilBody& B = S.Spawn(TEXT("bellfounder"), 0, 0);
		const FMove* Toll = ById(B, TEXT("foundry_toll"));
		const FMove* Echo = ById(B, TEXT("foundry_echo"));
		const FMove* Sweep = ById(B, TEXT("foundry_sweep"));
		const FMove* Crush = ById(B, TEXT("foundry_crush"));
		if (!B.IsBoss() || !Toll || !Echo || !Sweep || !Crush) return Fail(TEXT("incomplete boss"));
		const auto CueCount = [&S, &B](FName Type)
		{
			int32 Count = 0;
			for (const FVigilEvent& E : S.Events)
				if (E.By == B.Id && E.Type == Type) ++Count;
			return Count;
		};
		const auto Place = [&P](float Degrees, float D)
		{
			P.X = P.PrevX = D * FMath::Sin(Degrees * Rad);
			P.Z = P.PrevZ = D * FMath::Cos(Degrees * Rad);
		};
		Start(S, B, *Toll, P);
		if (B.Windup != 90 || S.Warnings.Num() != 3 || B.Enemy.AimLock != S.Tick + 18)
			return Fail(TEXT("first toll timing"));
		for (int32 I = 0; I < 3; ++I)
		{
			const auto& W = S.Warnings[I];
			const float Degrees = 42.f * (I - 1);
			if (W.Red || W.Shape != TEXT("line") || W.Length != 15 || W.Width != 1.2f ||
				FMath::Abs(W.Yaw - Degrees * Rad) > .0001f) return Fail(TEXT("incorrect lane"));
			Place(Degrees, 6);
			if (!Touches(B, P, *Toll, 0) || Touches(B, P, *Toll, 1)) return Fail(TEXT("pulse lasted beyond the beat"));
			Place(Degrees + 21, 2);
			if (Touches(B, P, *Toll, 0)) return Fail(TEXT("gap between lanes is unsafe"));
		}
		Place(0, 7);
		S.Tick += B.Windup;
		Step(S);
		if (P.Hp >= P.MaxHp || CueCount(TEXT("swing")) != 1) return Fail(TEXT("toll contact"));
		Place(90, 2.5f);
		S.Tick += B.Active + B.Recovery;
		Step(S);
		if (B.Action != Echo->Id || B.Windup != 81 || B.Enemy.AimLock != S.Tick ||
			S.Warnings.Num() != 3 || CueCount(TEXT("bellOpen")) != 1) return Fail(TEXT("unmarked rebound"));
		S.Tick += 45;
		Step(S);
		if (B.Yaw != 0 || S.Warnings[1].Yaw != 0) return Fail(TEXT("rebound re-aimed"));
		VigilCombat::Detail::FImpact H{TEXT("ember_1"), 5, 0, -UE_HALF_PI};
		H.bWeapon = H.bSplash = H.bRanged = true;
		VigilCombat::Detail::Connect(S, P, B, H);
		if (B.Action != Echo->Id) return Fail(TEXT("splash answered the bell"));
		H.bSplash = false;
		S.Tick = B.ActionTick + B.Windup - 1;
		VigilCombat::Detail::Connect(S, P, B, H);
		if (B.Action != TEXT("staggered") || B.Duration() != 132 || !S.Warnings.IsEmpty() ||
			CueCount(TEXT("bellSilenced")) != 1) return Fail(TEXT("last-tick reply missed"));
		Step(S);
		if (CueCount(TEXT("swing")) != 1) return Fail(TEXT("silenced pulse returned"));

		Start(S, B, *Echo, P);
		S.Tick += B.Windup;
		Step(S);
		H.bRanged = false;
		VigilCombat::Detail::Connect(S, P, B, H);
		if (B.Action != Echo->Id || CueCount(TEXT("swing")) != 2 || CueCount(TEXT("bellSilenced")) != 1)
			return Fail(TEXT("late contact cancelled a released echo"));
		Start(S, B, *Sweep, P);
		if (S.Warnings.Num() != 1 || FMath::Abs(S.Warnings[0].Yaw + 45.f * Rad) > .0001f)
			return Fail(TEXT("mallet warning misses the right shoulder"));
		bool bCrossed = false;
		for (int32 Age = 0; Age < B.Active; ++Age)
		{
			Place(55, 1.6f);
			if (Touches(B, P, *Sweep, Age)) return Fail(TEXT("left shoulder is unsafe"));
			Place(-55, 4);
			bCrossed |= Touches(B, P, *Sweep, Age);
		}
		if (!bCrossed) return Fail(TEXT("mallet never passes the right shoulder"));
		Start(S, B, *Crush, P);
		Place(-80, 1.6f);
		if (S.Warnings.Num() != 1 || !S.Warnings[0].Red || B.Windup != 75 || Touches(B, P, *Crush, 0))
			return Fail(TEXT("crush lacks a close escape"));
		for (const TCHAR* Hero : {TEXT("martim"), TEXT("toxotes"), TEXT("kandelaptes"), TEXT("varangian"),
			TEXT("spatharios"), TEXT("melodos"), TEXT("alchemist")})
			if (!CheckBellReply(Hero, 2.1f)) return Fail(TEXT("close weapon cannot answer the bell"));
		if (!CheckBellReply(TEXT("toxotes"), 13.9f) || !CheckBellReply(TEXT("kandelaptes"), 13.9f) ||
			!CheckBellReply(TEXT("alchemist"), 7.9f)) return Fail(TEXT("a distant weapon cannot answer the bell"));
		return true;
	}

#include "VigilSounder.Check.inl"
#include "VigilHour.Check.inl"
#include "VigilEchoArms.Check.inl"
#include "VigilGuard.Check.inl"
#include "VigilKeeper.Check.inl"
#include "VigilIdentity.Check.inl"

	bool Check(FString& Error)
	{
		const auto Fail = [&Error](const TCHAR* What){ Error = FString(TEXT("Host: ")) + What; return false; };
		for (const TCHAR* Id : {TEXT("drowned_oarsman"), TEXT("gilt_hound"), TEXT("cinder_archer"),
			TEXT("bronze_sentinel"), TEXT("chain_warden"), TEXT("porphyry_empress"), TEXT("quadriga"),
			TEXT("echo"), TEXT("lamp_moth"), TEXT("marble_mourner"), TEXT("bellfounder"), TEXT("sounder"),
			TEXT("horologist"), TEXT("keeper")})
		{
			const FHost& Host = VigilMonsters::Find(Id);
			if (Host.Id != Id || Host.Moves.IsEmpty() || Host.Cost <= 0) return Fail(TEXT("missing enemy definition"));
			for (const FMove& M : Host.Moves)
				if (M.WindupMs < (M.bRed ? 700 : 450) || M.ActiveMs <= 0 || M.RecoveryMs <= 0)
					return Fail(TEXT("unreadable enemy attack"));
		}
		for (const TCHAR* Id : {TEXT("martim"), TEXT("toxotes"), TEXT("kandelaptes"), TEXT("varangian"),
			TEXT("spatharios"), TEXT("melodos"), TEXT("alchemist")})
		{
			const TConstArrayView<FMove> List = VigilMonsters::Reflection(Id);
			if (List.Num() < 3 || !List.Last().bRed) return Fail(TEXT("incomplete Echo repertoire"));
			for (const FMove& M : List)
				if (M.WindupMs < (M.bRed ? 700 : 450) || M.Shape.IsNone() || M.Reach <= 0)
					return Fail(TEXT("missing or unreadable Echo attack"));
		}
		FVigilSim S;
		S.Reset(307, TEXT("gilded"), TEXT("dusk"), false);
		S.Phase = TEXT("wave");
		S.Bodies.Reserve(12);
		S.Tick = 100;
		FVigilBody& P = S.AddHero(FVigilBuild(), TEXT("Witness"));
		P.X = P.PrevX = 0; P.Z = P.PrevZ = 5; P.Yaw = UE_PI;
		FVigilBody& W = S.Spawn(TEXT("chain_warden"), 0, 0);
		W.Yaw = 0;
		W.Act(S.Tick, TEXT("locomotion"));
		W.Hp = .49f * W.MaxHp;
		Step(S);
		if (W.Phase != 2 || W.Action != TEXT("anchor") || W.Windup != 84) return Fail(TEXT("Warden phase and timing"));
		S.Tick += W.Windup;
		Step(S);
		if (W.Enemy.Anchor != 140 || S.Warnings.Num() != 1 || !S.Warnings[0].Red ||
			S.Warnings[0].Lands != S.Tick + 57 || P.Z >= 5) return Fail(TEXT("Warden pull and eruption"));
		if (!HitChain(S, P, W, TEXT("line"), 1.6f, .4f, 0, 0, 140) || W.Action != TEXT("staggered") ||
			W.Duration() != 240 || !S.Warnings.IsEmpty()) return Fail(TEXT("physical chain counter"));
		W.Kind = TEXT("quadriga"); Init(W);
		W.X = W.PrevX = 10.99f; W.Z = W.PrevZ = 11.5f; W.Yaw = UE_PI * .5f;
		Start(S, W, *ById(W, TEXT("chariot_charge")), P);
		S.Tick += W.Windup;
		Step(S);
		if (W.Action != TEXT("staggered") || W.Duration() != 222) return Fail(TEXT("Quadriga pier counter"));
		W.Act(S.Tick, TEXT("locomotion"));
		W.X = W.Z = W.PrevX = W.PrevZ = W.Yaw = 0;
		P.X = P.PrevX = .735f; P.Z = P.PrevZ = 3.8f;
		for (int32 I = 0; I < 4; ++I)
		{
			const float X = ((I & 1) ? 1.f : -1.f) * (I < 2 ? 1.54f : .36f);
			if (ShotRegion(W, X, 4.f, X, 1.f, .08f, 3.f) >= 1 || W.Enemy.PendingRegion != I)
				return Fail(TEXT("Quadriga individual muzzle contact"));
		}
		float AxleX = 0, AxleZ = -3.81f, Gap = W.Radius + P.Radius;
		if (!Overlap(P, W, AxleX, AxleZ, Gap)) return Fail(TEXT("Quadriga cart blocks movement"));
		if (ShotRegion(W, 0, -5, 0, -2, .1f) >= 1 || W.Enemy.PendingRegion != 5)
			return Fail(TEXT("Quadriga protected axle"));
		float Damage = 20, Force = 20;
		ModifyHit(S, W, Damage, Force, true);
		if (Damage >= 20 || Force < 40 || W.Enemy.PendingRegion >= 0) return Fail(TEXT("Quadriga axle armour"));
		if (ShotRegion(W, -2, 0, 2, 0, .1f) >= 1 || W.Enemy.PendingRegion != 4)
			return Fail(TEXT("Quadriga flank"));
		Start(S, W, *ById(W, TEXT("scream")), P);
		if (!HitRegion(S, P, W, TEXT("line"), 2.5f, .25f, 0, 0) || W.Enemy.PendingRegion != 1)
			return Fail(TEXT("Quadriga outer bridle"));
		Damage = 20;
		ModifyHit(S, W, Damage, Force, true);
		W.Hp = .49f * W.MaxHp;
		PhaseChange(S, W, P);
		if (W.Variant != 2 || Damage <= 20 || HasHead(W, TEXT("scream")) || W.Action == TEXT("scream") ||
			!S.Warnings.IsEmpty()) return Fail(TEXT("Quadriga focused break and interrupted shout"));
		P.X = P.PrevX = 0; P.Z = P.PrevZ = 5;
		W.Hp = .15f * W.MaxHp;
		Step(S);
		if (!LooseHorse(W) || W.Phase < 2 || ShotRegion(W, 0, -5, 0, -2, .1f) <= 1)
			return Fail(TEXT("Quadriga surviving horse and detached chariot"));
		AxleZ = -3.81f;
		if (Overlap(P, W, AxleX, AxleZ, Gap)) return Fail(TEXT("detached cart blocks movement"));
		W.X = -14.15f; W.Z = -4.81f; W.Yaw = -.45f;
		FitTeam(S, W);
		const FTeam Turned(W, EContact::Structure);
		for (int32 I = 0; I < Turned.Count; ++I)
		{
			const FSurface& Part = Turned.Parts[I];
			float X = Part.X, Z = Part.Z;
			if (S.Place(X, Z, Part.R) && Length(X - Part.X, Z - Part.Z) > .01f)
				return Fail(TEXT("Quadriga wedged in arcade bay"));
		}
		// Last horse beside a side column. A planted execution owns the
		// hero's position, so body separation must also clear the tail.
		Interrupt(S, W);
		W.Act(S.Tick, TEXT("locomotion"));
		W.Variant = 14;
		W.X = W.PrevX = -12.9755f; W.Z = W.PrevZ = -4.47966f; W.Yaw = .292663f;
		P.X = P.PrevX = -11.718f; P.Z = P.PrevZ = -3.46781f;
		P.Act(S.Tick, TEXT("execute"), 7, 1, 12);
		FitTeam(S, W);
		Separate(S);
		const FTeam BesidePillar(W, EContact::Structure);
		for (int32 I = 0; I < BesidePillar.Count; ++I)
		{
			const FSurface& Part = BesidePillar.Parts[I];
			float X = Part.X, Z = Part.Z;
			if (S.Place(X, Z, Part.R) && Length(X - Part.X, Z - Part.Z) > .01f)
				return Fail(TEXT("execution pushes the surviving horse through a column"));
		}
		P.X = P.PrevX = 0; P.Z = P.PrevZ = 5;
		P.Act(S.Tick, TEXT("locomotion"));
		W.Kind = TEXT("marble_mourner"); W.Variant = 0; Init(W);
		W.X = W.PrevX = 0; W.Z = W.PrevZ = 2;
		W.Act(S.Tick, TEXT("locomotion"));
		Step(S);
		if (W.Action != TEXT("petrified") || P.Combat.AuraSlow <= 0) return Fail(TEXT("Mourner gaze and aura"));
		W.Kind = TEXT("lamp_moth"); Init(W);
		W.X = Lamps[3].X; W.Z = Lamps[3].Z; W.Enemy.Lamp = 3;
		Start(S, W, *ById(W, TEXT("drink")), P);
		S.Tick += W.Windup;
		Step(S);
		if (S.Lamps & 8) return Fail(TEXT("lamp did not go out"));
		W.Hp = 0;
		Step(S);
		if (!(S.Lamps & 8)) return Fail(TEXT("lamp was not restored"));
		W.Kind = TEXT("porphyry_empress"); W.Variant = 0; Init(W);
		// The reused test body still carries the Quadriga's poise resistance.
		W.Combat = FVigilCombatState();
		W.Stagger = 0;
		W.X = 0; W.Z = 0; W.Yaw = 0;
		Start(S, W, *ById(W, TEXT("column")), P);
		S.Tick += W.Windup;
		P.X = P.PrevX = 5;
		Step(S);
		if (!S.Blocked(0, 0, 0, 9)) return Fail(TEXT("fallen column does not provide cover"));
		W.Hp = .49f * W.MaxHp;
		Step(S);
		if (W.Action != TEXT("sunder")) return Fail(TEXT("Empress transition"));
		// Stagger once, then force an interruption on the last wind-up frame.
		// The queen owes one split, with no duplicate phase cue or stale ring.
		const int32 PhaseStart = W.Enemy.PhaseStart;
		for (int32 I = 0; I < 2; ++I)
		{
			S.Tick += I == 0 ? 36 : W.Windup - 1;
			if (I == 0) VigilCombat::Poise(S, W, W.MaxStagger + 1, P.Id);
			else VigilCombat::KnockDown(S, W);
			if (W.Action != TEXT("staggered") || !S.Warnings.IsEmpty())
				return Fail(TEXT("Empress interrupted warning"));
			S.Tick += W.Duration() - 1;
			Step(S);
			if (W.Action != TEXT("staggered") || S.Bodies.Num() != 2)
				return Fail(TEXT("Empress lost stagger window"));
			++S.Tick;
			Step(S);
			if (W.Action != TEXT("sunder") || W.Windup != 93 || W.ActionTick != S.Tick ||
				W.Enemy.PhaseStart != PhaseStart || S.Warnings.Num() != 1 || S.Warnings[0].Lands != S.Tick + 93)
				return Fail(TEXT("Empress failed to re-warn after stagger"));
		}
		W.Combat.Marked = S.Tick + 480; W.Combat.Marker = P.Id; W.Combat.bFirstCrit = true;
		W.Combat.Gilded = S.Tick + 240;
		W.Conditions |= VigilCondition::Marked | VigilCondition::Gilded;
		P.Input.LockId = W.Id;
		FVigilShot& OldShot = S.Shots.AddDefaulted_GetRef();
		OldShot.Friendly = true; OldShot.Combat.Target = W.Id; OldShot.Combat.Seek = 34;
		S.Tick += W.Windup;
		Step(S);
		if (S.Bodies.Num() != 4 || S.Bodies[1].Enemy.bSunderPending ||
			S.Bodies[2].Variant != 1 || S.Bodies[3].Variant != 2)
			return Fail(TEXT("Empress doubles"));
		for (int32 I = 1; I <= 3; ++I)
		{
			const FVigilBody& Figure = S.Bodies[I];
			if (Figure.Combat.Marked || Figure.Combat.Marker || Figure.Combat.bFirstCrit ||
				(Figure.Conditions & VigilCondition::Marked) || Figure.Combat.Gilded != S.Bodies[1].Combat.Gilded ||
				Figure.Action != TEXT("sunder") || Figure.ActionTick != S.Bodies[1].ActionTick)
				return Fail(TEXT("stale mark or distinct pose reveals the Empress"));
			if (Figure.Target != S.Bodies[0].Id || Figure.Enemy.Target != Figure.Target ||
				FMath::Abs(Delta(Figure.Yaw - Heading(Figure, S.Bodies[0]))) > .0001f)
				return Fail(TEXT("distinct facing reveals the Empress"));
			if (Figure.SpawnTick != S.Tick || Figure.ActionTick + Figure.Windup != S.Tick ||
				Figure.X != Figure.PrevX || Figure.Z != Figure.PrevZ)
				return Fail(TEXT("Empress split interpolates or resets her skill clock"));
		}
		if (S.Bodies[0].Input.LockId || S.Shots[0].Combat.Target || S.Shots[0].Combat.Seek > 0)
			return Fail(TEXT("stale lock reveals the Empress"));
		S.Bodies[1].Hp = 0;
		Step(S);
		if (S.Bodies[2].Live() || S.Bodies[3].Live()) return Fail(TEXT("doubles outlived the Empress"));
		return CheckIdentity(Error) && CheckWeaponContact(Error) && CheckMirror(Error) && CheckBellfounder(Error) &&
			CheckEchoChords(Error) && CheckSounder(Error) && CheckEchoArms(Error) && CheckHour(Error) &&
			CheckGuard(Error) && CheckEchoDeck(Error) && CheckKeeper(Error);
	}
}
