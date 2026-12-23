// Included in VigilEnemies, alongside the other optional bosses.
namespace Keeper
{
	using namespace VigilKeeper;
	using FSpot = VigilKeeper::FPoint;

	static FSpot Point(const FVigilBody& B) { return {B.X, B.Z, B.Y}; }
	static FSpot Plus(FSpot A, FSpot D, float Scale) { return {A.X + Scale * D.X, A.Z + Scale * D.Z}; }
	static FSpot Mix(FSpot A, FSpot B, float U) { return {A.X + U * (B.X - A.X), A.Z + U * (B.Z - A.Z)}; }
	static float Gap(FSpot A, FSpot B) { return Length(A.X - B.X, A.Z - B.Z); }
	static float Bearing(FSpot A, FSpot B) { return FMath::Atan2(B.X - A.X, B.Z - A.Z); }
	static FSpot Normal(float A) { return {FMath::Sin(A), FMath::Cos(A)}; }
	static FSpot World(const FVigilBody& B, FSpot V)
	{
		const float U = FMath::Sin(B.Yaw), W = FMath::Cos(B.Yaw);
		return {B.X + W * V.X + U * V.Z, B.Z - U * V.X + W * V.Z, B.Y + V.Y};
	}

	static float Project(FSpot P, FSpot A, FSpot Z)
	{
		const float X = Z.X - A.X, Y = Z.Z - A.Z;
		return Sat(((P.X - A.X) * X + (P.Z - A.Z) * Y) / FMath::Max(.000001f, X*X + Y*Y));
	}

	static float Span(FSpot P, FSpot A, FSpot Z) { return Gap(P, Mix(A, Z, Project(P, A, Z))); }

	static bool Open(const FVigilSim& S, FSpot A, FSpot Z, float R)
	{
		if (S.Blocked(A.X, A.Z, Z.X, Z.Z)) return false;
		// Expanded probes cover the whole straight segment, even for a
		// near-tangent brush with a round column between two samples.
		const int32 N = FMath::Max(1, FMath::CeilToInt(Gap(A, Z) / .35f));
		for (int32 I = 1; I <= N; ++I)
		{
			FSpot Q = Mix(A, Z, float(I) / N);
			if (S.Place(Q.X, Q.Z, R)) return false;
		}
		return true;
	}

	// The burning cross-river is periodic. Test the actual walking and
	// return corridor over the remaining offer, including the grace clock.
	static bool Dry(const FVigilSim& S, FSpot A, FSpot Z, int32 Age)
	{
		if (S.State != TEXT("burning")) return true;
		const int32 First = S.HazardTicks + Landing - Age;
		const int32 Last = S.HazardTicks + Lost + Carry + CornerGrace - Age;
		const int32 River = FMath::Max(1, (First + 750) / 1080);
		if (1080 * River + 90 > Last) return true;
		const float Water = VigilArena::Rivers[River % 4];
		return FMath::Max(A.Z, Z.Z) < Water - 1.15f || FMath::Min(A.Z, Z.Z) > Water + 1.15f;
	}

	struct FStation
	{
		int32 Lamp = -1;
		FSpot A{}, Z{}, D{}, N{};
		float Score = BIG_NUMBER;
		int32 Second = -1;
	};

	static FStation Site(int32 Lamp, FSpot N)
	{
		const FSpot L = VigilKeeper::Lamps[Lamp];
		return {Lamp, Plus(L, N, LowRadius), Plus(L, N, FarRadius), {}, N};
	}

	static bool Safe(const FVigilSim& S, const FStation& Site, FSpot D, int32 Age)
	{
		const FSpot L = VigilKeeper::Lamps[Site.Lamp], Z = Site.Z;
		const float G = Gap(D, Z);
		if (G < 5.08f || G > 10.5f || Gap(D, L) > 8.8f || Gap(D, L) < 3.25f ||
			Span(Z, D, L) < 2.3f || !Dry(S, D, L, Age)) return false;
		const FSpot E = Mix(D, Z, 3.45f / G);
		// Even the edge of a catch disc must remain outside either
		// receiving disc. Keep a real journey after a late pickup.
		return Span(L, D, E) >= 3.25f &&
			(Site.Second < 0 || Span(VigilKeeper::Lamps[Site.Second], D, E) >= 3.25f) &&
			Span(Z, E, L) >= 1.55f && Dry(S, E, L, Age) &&
			Open(S, L, D, .58f) && Open(S, D, Z, .50f) && Open(S, E, L, .55f);
	}

	// Prefer a clear sightline from the locked camera. The low side of
	// each pier also admits a short turn round the column before pickup.
	static void Propose(const FVigilSim& S, FStation& Site, FSpot P, float Cost, int32 Age, const FVigilBody* Viewer)
	{
		const float G = Gap(P, Site.Z);
		const FSpot L = VigilKeeper::Lamps[Site.Lamp];
		if (G < 6.10f || G > 14.f || Gap(P, L) > 13.1f || Span(P, Site.A, Site.Z) < 1.72f ||
			S.Blocked(P.X, P.Z, Site.Z.X, Site.Z.Z)) return;
		const float A = Bearing(P, Site.Z);
		for (float Range : {1.35f, 2.20f, 3.10f, 3.95f, 4.30f})
			for (float OffsetDeg : {0.f, 22.5f, -22.5f, 40.f, -40.f, 55.f, -55.f, 70.f, -70.f, 85.f, -85.f})
			{
				if (!Viewer && FMath::Abs(OffsetDeg) > 40.f) break;
				const FSpot D = Plus(P, Normal(A + OffsetDeg * Rad), Range);
				if (Viewer && (Gap(D, Point(*Viewer)) > 4.3f || S.Blocked(Viewer->X, Viewer->Z, D.X, D.Z))) continue;
				const float Score = Cost + .6f * FMath::Abs(G - 9.2f) + .22f * FMath::Abs(Gap(D, L) - 4.7f)
					+ .42f * Range + .03f * FMath::Abs(OffsetDeg);
				if (Score >= Site.Score || !Safe(S, Site, D, Age) || !Open(S, P, D, Viewer ? .45f : .43f)) continue;
				Site.D = D; Site.Score = Score;
			}
	}

	static FStation Choose(const FVigilSim& S, const FVigilBody& B, const FVigilBody& P)
	{
		FStation Best;
		for (int32 Bend = 0; Bend < 2 && Best.Lamp < 0; ++Bend)
		{
			FSpot H = Point(P);
			if (Bend)
			{
				H.X += H.X < 0 ? .30f : -.30f;
				H.Z += H.Z < 0 ? -.75f : .75f;
				if (!Open(S, Point(P), H, .43f)) continue;
			}
			for (int32 I = 0; I < 12; ++I)
			{
				if (!(LowLamps & (1 << I)) || Gap(H, VigilKeeper::Lamps[I]) > 13.1f) continue;
				for (int32 J = 0; J < 24; ++J)
				{
					FStation Candidate = Site(I, Normal(15.f * J * Rad));
					const float WalkTo = Gap(Point(B), Candidate.A);
					const float Cost = .82f * WalkTo + ((S.Lamps & (1 << I)) ? 0.f : 5.f);
					if (Cost >= Best.Score || !Dry(S, Candidate.A, VigilKeeper::Lamps[I], 0) ||
						S.Place(Candidate.A.X, Candidate.A.Z, 1.20f) ||
						!Open(S, Candidate.A, Candidate.Z, 1.20f)) continue;
					Candidate.Score = Best.Score;
					Propose(S, Candidate, H, Cost, 0, Bend ? &P : nullptr);
					if (Candidate.Score < Best.Score) Best = Candidate;
				}
			}
		}
		return Best;
	}

	// The approach can take several seconds. Re-seat the offer on the
	// nearest live participant as the flame separates from the lamp.
	static FSpot LandingSpot(const FVigilSim& S, const FVigilBody& B)
	{
		const FVigilNameState& V = B.Enemy.Name;
		FStation Choice = Site(V.Station, {V.NX, V.NZ});
		Choice.Second = LampIndex(B, 1);
		for (const FVigilBody& P : S.Bodies)
		{
			if (!P.IsHero() || !P.Live() || P.bSuspended) continue;
			Propose(S, Choice, Point(P), P.Id == B.Target ? 0.f : .5f, Fall, nullptr);
		}
		if (Choice.Score < BIG_NUMBER) return Choice.D;

		// Reproduce the short approach round a column before trying a
		// wider arc. Otherwise a straight but distant alternative could
		// replace a reachable near-side pickup behind the arcade.
		for (const FVigilBody& P : S.Bodies)
		{
			if (!P.IsHero() || !P.Live() || P.bSuspended) continue;
			FSpot Elbow = Point(P);
			Elbow.X += P.X < 0 ? .30f : -.30f;
			Elbow.Z += P.Z < 0 ? -.75f : .75f;
			if (Open(S, Point(P), Elbow, .43f)) Propose(S, Choice, Elbow, 0.f, Fall, &P);
		}
		if (Choice.Score < BIG_NUMBER) return Choice.D;

		// A player already standing at the retreat point needs the near
		// edge of the same arc. Keep the name outside the Keeper's body.
		for (const FVigilBody& P : S.Bodies)
		{
			if (!P.IsHero() || !P.Live() || P.bSuspended) continue;
			const FSpot Planned = {V.DropX, V.DropZ};
			const float Travel = Gap(Planned, Point(P));
			if (Travel < Choice.Score && Travel <= 5.2f && Safe(S, Choice, Planned, Fall))
			{
				Choice.D = Planned; Choice.Score = Travel;
			}
			for (int32 I = 0; I < 24; ++I)
			{
				const FSpot D = Plus(Choice.Z, Normal(15.f * I * Rad), 5.15f);
				const float Score = Gap(D, Point(P));
				if (Score >= Choice.Score || !Safe(S, Choice, D, Fall) || !Open(S, Point(P), D, .43f)) continue;
				Choice.D = D; Choice.Score = Score;
			}
		}
		return Choice.Score < BIG_NUMBER ? Choice.D : FSpot{V.DropX, V.DropZ};
	}

	static void Cue(FVigilSim& S, const FVigilBody& B, FName Move, FSpot Q, int32 Lamp, int32 Hero = 0,
		bool bSecond = false, bool bLit = false)
	{
		const FSpot L = VigilKeeper::Lamps[Lamp];
		FVigilEvent& E = S.Emit(TEXT("impact"), B.Id, Hero);
		E.Move = Move; E.Id = Lamp + 1; E.Material = E.Element = TEXT("light");
		E.X = Q.X; E.Z = Q.Z; E.Y = Q.Y; E.Tx = L.X; E.Tz = L.Z;
		E.On = bSecond; E.Amount = bLit ? 1.f : 0.f; E.Yaw = B.Yaw;
	}

	static void SnuffLamp(FVigilSim& S, FVigilBody& B, int32 Slot)
	{
		const int32 Id = LampIndex(B, Slot);
		if (Id < 0 || (B.Variant & (1 << (8 + Slot)))) return;
		const bool bWasLit = (S.Lamps & (1 << Id)) != 0;
		if (bWasLit) B.Variant |= 1 << (10 + Slot);
		B.Variant |= 1 << (8 + Slot);
		S.Lamps &= ~(1 << Id);
		FSpot Q = VigilKeeper::Lamps[Id]; Q.Y = Pendant;
		Cue(S, B, TEXT("name_snuff"), Q, Id, B.Target, Slot != 0, bWasLit);
	}

	enum class EFinish : uint8 { Cancel, Returned, Stolen };

	static void Finish(FVigilSim& S, FVigilBody& B, EFinish Reason)
	{
		FVigilNameState& V = B.Enemy.Name;
		for (int32 J = 0; J < 2; ++J)
		{
			const int32 Id = LampIndex(B, J);
			if (Id < 0 || !(B.Variant & (1 << (8 + J)))) continue;
			const bool bRestore = Reason == EFinish::Returned ||
				(Reason == EFinish::Cancel && (B.Variant & (1 << (10 + J))));
			if (bRestore) S.Lamps |= 1 << Id;
			else S.Lamps &= ~(1 << Id);
		}
		// A death callback can run inside the generic field pass. Retire
		// by clock now and erase after all hit callbacks have unwound.
		if (V.Id)
			for (FVigilField& F : S.Fields) if (F.Id == V.Id) F.Until = S.Tick;
		int32 Stolen = (B.Variant >> 12) & 15;
		if (Reason == EFinish::Stolen) Stolen = FMath::Min(12, Stolen + 1);
		B.Variant = Stolen << 12;
		V.Station = -1; V.SeekUntil = V.T = V.Id = V.Deadline = V.Carrier = 0;
		V.bRescue = false;
		B.Enemy.SpecialReady = S.Tick + (Reason == EFinish::Cancel ? 510 : 690);
	}

	static void Cancel(FVigilSim& S, FVigilBody& B)
	{
		FVigilNameState& V = B.Enemy.Name;
		if (V.T || V.Id || (B.Variant & 4095)) Finish(S, B, EFinish::Cancel);
		V.Station = -1;
		if (!B.Live())
			for (FVigilField& F : S.Fields)
				if (F.By == B.Id && F.Kind == TEXT("keeper_oil")) F.Until = S.Tick;
	}

	static void FallName(FVigilSim& S, FVigilBody& B)
	{
		FVigilNameState& V = B.Enemy.Name;
		if (V.Id) return;
		const FSpot D = LandingSpot(S, B);
		V.X = V.DropX = D.X; V.Z = V.DropZ = D.Z;
		V.Id = S.Next++; V.Deadline = V.T + Lost;
		FVigilField& F = S.Fields.AddDefaulted_GetRef();
		F.Kind = TEXT("lost_name"); F.Id = V.Id; F.By = B.Id;
		F.Warn = V.T + Fall; F.Start = V.T + Landing; F.End = V.T + Walk; F.Until = V.Deadline;
		F.X = F.Tx = V.X; F.Z = F.Tz = V.Z; F.R = Pickup;
		FSpot Q = VigilKeeper::Lamps[V.Station]; Q.Y = Wick;
		Cue(S, B, TEXT("name_fall"), Q, V.Station, B.Target);
	}

	// Segment entry, including a roll or a knockback crossing the disc
	// between two samples. A wall cannot be crossed to catch or deliver.
	static float Cross(const FVigilSim& S, const FVigilBody& P, FSpot From, FSpot To, float R, bool bMoved)
	{
		const FSpot A = bMoved ? FSpot{P.PrevX, P.PrevZ} : Point(P);
		const float X = A.X - From.X, Z = A.Z - From.Z;
		const float DX = P.X - To.X - X, DZ = P.Z - To.Z - Z;
		const float Length2 = DX * DX + DZ * DZ, C = X * X + Z * Z - R * R;
		float At = 0;
		if (C > 0)
		{
			const float D = X * DX + Z * DZ, Disc = D * D - C * Length2;
			if (D >= 0 || Disc < 0 || Length2 < 1.e-8f) return 2;
			At = (-D - FMath::Sqrt(Disc)) / Length2;
			if (At > 1) return 2;
		}
		const FSpot H = Mix(A, Point(P), At), Q = Mix(From, To, At);
		if (!S.Blocked(H.X, H.Z, Q.X, Q.Z) && !S.Blocked(A.X, A.Z, H.X, H.Z)) return At;
		if (Gap(Point(P), To) <= R && !S.Blocked(P.X, P.Z, To.X, To.Z)) return 1;
		return 2;
	}

	static int32 HomeLamp(const FVigilSim& S, const FVigilBody& B, const FVigilBody& P, bool bMoved, bool& bHome)
	{
		int32 Chosen = -1;
		float Best = BIG_NUMBER;
		for (int32 Slot = 0; Slot < 2; ++Slot)
		{
			const int32 Id = LampIndex(B, Slot);
			if (Id < 0 || !(B.Variant & (1 << (8 + Slot)))) continue;
			const FSpot L = VigilKeeper::Lamps[Id];
			const float At = Cross(S, P, L, L, Home, bMoved);
			const float Score = At <= 1 ? At : 2.f + Gap(Point(P), L);
			if (Score < Best) { Best = Score; Chosen = Id; }
		}
		bHome = Best <= 1;
		return Chosen;
	}

	static FVigilBody* Catch(FVigilSim& S, FSpot From, FSpot To, bool bMoved)
	{
		FVigilBody* Best = nullptr;
		float First = 2, Distance2 = BIG_NUMBER;
		for (FVigilBody& P : S.Bodies)
		{
			if (!P.IsHero() || !P.Live() || P.bSuspended) continue;
			const float At = Cross(S, P, From, To, Pickup, bMoved);
			if (At > 1) continue;
			const float D2 = FMath::Square(P.X - To.X) + FMath::Square(P.Z - To.Z);
			if (At < First || (At == First && (D2 < Distance2 || (D2 == Distance2 && Best && P.Id < Best->Id))))
			{
				Best = &P; First = At; Distance2 = D2;
			}
		}
		return Best;
	}

	static void Begin(FVigilSim& S, FVigilBody& B, FName Id, int32 Target);

	static void ResolveName(FVigilSim& S, FVigilBody& B)
	{
		FVigilNameState& V = B.Enemy.Name;
		if (!V.Id) return;
		FVigilField* F = S.Fields.FindByPredicate([&V](const FVigilField& Sample){ return Sample.Id == V.Id; });
		const int32 Age = S.Tick - V.T;
		if (S.Tick >= V.Deadline)
		{
			Cue(S, B, TEXT("name_lost"), {V.X, V.Z, V.Carrier ? 1.25f : Surface(S) + .54f}, V.Station, V.Carrier);
			Finish(S, B, EFinish::Stolen);
			Begin(S, B, TEXT("keeper_loss"), B.Target);
			return;
		}
		if (!F || Age < Landing) return;

		FVigilBody* Owner = V.Carrier ? S.Find(V.Carrier) : nullptr;
		if (V.Carrier && (!Owner || !Owner->IsHero() || !Owner->Live() || Owner->bSuspended))
		{
			// Leave it on the last valid floor sample. A downed fighter's
			// teleport, disconnection or future revive cannot move it.
			Cue(S, B, TEXT("name_drop"), {V.X, V.Z, Surface(S) + .54f}, V.Station, V.Carrier);
			V.bRescue = true; V.Carrier = 0; Owner = nullptr;
			F->Kind = TEXT("lost_name"); F->By = B.Id; F->R = Pickup;
			F->Warn = F->Start = F->End = S.Tick;
			F->Tx = F->X = V.X; F->Tz = F->Z = V.Z;
		}
		const bool bCarried = Owner != nullptr;
		if (!Owner)
		{
			const FSpot Last = {V.X, V.Z};
			if (!V.bRescue && Age >= Walk)
			{
				const FSpot D = {V.DropX, V.DropZ};
				const float U = Sat((Age - Walk + 1) * (NameSpeed / Hz) / FMath::Max(.01f, Gap(D, Point(B))));
				const FSpot Q = Mix(D, Point(B), U);
				F->X = V.X = Q.X; F->Z = V.Z = Q.Z;
			}
			Owner = Catch(S, Last, {V.X, V.Z}, S.Tick > F->Start);
			if (!Owner) return;
			V.Carrier = Owner->Id;
			if (!V.bRescue)
			{
				bool bAtHome = false;
				const int32 Target = HomeLamp(S, B, *Owner, false, bAtHome);
				if (Target < 0) { Interrupt(S, B); return; }
				const FSpot L = VigilKeeper::Lamps[Target];
				const bool bTurn = !Open(S, Point(*Owner), L, .44f) ||
					Span(Point(B), Point(*Owner), L) < B.Radius + Owner->Radius + .18f;
				V.Deadline = S.Tick + Carry + (bTurn ? CornerGrace : 0);
			}
			F->Kind = TEXT("carried_name"); F->By = V.Carrier; F->R = Home;
			F->Start = S.Tick; F->End = F->Until = V.Deadline;
			Cue(S, B, TEXT("name_catch"), {V.X, V.Z, Surface(S) + .54f}, V.Station, V.Carrier);
		}

		FSpot Q = Point(*Owner);
		S.Place(Q.X, Q.Z, Owner->Radius);
		F->X = V.X = Q.X; F->Z = V.Z = Q.Z;
		bool bHome = false;
		const int32 Lamp = HomeLamp(S, B, *Owner, bCarried, bHome);
		if (Lamp < 0) { Interrupt(S, B); return; }
		F->Tx = VigilKeeper::Lamps[Lamp].X; F->Tz = VigilKeeper::Lamps[Lamp].Z;
		if (!bHome) return;
		Q.Y = Owner->Y + 1.25f;
		Cue(S, B, TEXT("name_home"), Q, Lamp, V.Carrier);
		Finish(S, B, EFinish::Returned);
		VigilCombat::KnockDown(S, B, Jam);
	}

	static void ContactCue(FVigilSim& S, const FVigilBody& B, FName Type, FName Move, FName Material,
		int32 Id, FSpot Origin, FSpot Target, float Radius)
	{
		FVigilEvent& E = S.Emit(Type, B.Id, B.Target);
		E.Id = Id; E.Kind = B.Kind; E.Move = Move; E.Material = E.Element = Material;
		E.X = Origin.X; E.Z = Origin.Z; E.Y = Origin.Y; E.Yaw = B.Yaw;
		E.Tx = Target.X; E.Tz = Target.Z; E.Radius = Radius;
	}

	static void Ring(FVigilSim& S, FVigilBody& B, const FMove& M, FSpot Q)
	{
		const bool bOil = M.Id == TEXT("keeper_oil");
		for (FVigilBody& P : S.Bodies)
		{
			if (!P.IsHero() || !P.Live() || Gap(Q, Point(P)) > M.Reach || S.Blocked(Q.X, Q.Z, P.X, P.Z)) continue;
			int32* Slot = nullptr;
			if (bOil)
			{
				for (int32& Hit : B.Enemy.Name.OilHits)
				{
					if (Hit == P.Id) { Slot = nullptr; break; }
					if (!Hit && !Slot) Slot = &Hit;
				}
				if (!Slot) continue;
			}
			const FName Result = VigilCombat::Hit(S, B, P, M.Id, M.Damage, 0, Heading(B, P), M.bRed,
				bOil, 0, 0, .65f, M.bRed ? NAME_None : FName(TEXT("fire")));
			if (!B.Live()) return;
			if (Slot && !Result.IsNone()) *Slot = P.Id;
		}
	}

	static void Release(FVigilSim& S, const FVigilBody& B, const FVigilWarning& W)
	{
		const FSpot Rim = World(B, {-1.162f, .994f, 3.49872423f});
		FVigilField& F = S.Fields.AddDefaulted_GetRef();
		F.Id = W.Id; F.By = B.Id; F.Kind = W.Move;
		F.X = Rim.X; F.Z = Rim.Z; F.Tx = W.X; F.Tz = W.Z; F.R = W.Radius;
		F.Warn = W.Tick; F.Start = S.Tick; F.End = W.Lands; F.Until = F.End + 1;
		ContactCue(S, B, TEXT("swing"), W.Move, TEXT("fire"), W.Id, Rim, {W.X, W.Z}, W.Radius);
	}

	static void Oil(FVigilSim& S, FVigilBody& B)
	{
		const FMove* M = ById(B, TEXT("keeper_oil"));
		if (!M) return;
		for (int32 I = S.Fields.Num() - 1; I >= 0; --I)
		{
			const FVigilField& F = S.Fields[I];
			if (F.Kind != M->Id || F.By != B.Id || F.End != S.Tick || F.Until <= S.Tick) continue;
			const FSpot Q{F.Tx, F.Tz, Surface(S)};
			ContactCue(S, B, TEXT("impact"), M->Id, TEXT("fire"), F.Id, Q, Q, F.R);
			Ring(S, B, *M, Q);
			if (!B.Live()) return;
		}
	}

	// The shaft and the hood have very different widths. Sweep the actual
	// shifted grip-to-tip line, including its leading and trailing edges.
	static bool SweptTool(const FVigilSim& S, const FVigilBody& B, const FVigilBody& P, int32 Tick, float& Y)
	{
		if (Tick < 0 || Tick >= SweepTicks || Distance(B, P) > 4.75f || S.Blocked(B.X, B.Z, P.X, P.Z)) return false;
		const FSpot Last = {P.PrevX, P.PrevZ};
		const int32 Steps = Tick > 0 ? 6 : 0;
		for (int32 I = 0; I <= Steps; ++I)
		{
			const float U = Steps ? float(I) / Steps : 1.f, At = Tick - 1 + U;
			const FSpot Q = Mix(Last, Point(P), U);
			const FSpot Join = World(B, Tool(false, At, 1.98f));
			const auto Meets = [&](FSpot A, FSpot Z, float R)
			{
				const float T = Project(Q, A, Z);
				const FSpot Close = Mix(A, Z, T);
				if (Gap(Q, Close) > R + P.Radius || S.Blocked(B.X, B.Z, Close.X, Close.Z) ||
					S.Blocked(Close.X, Close.Z, Q.X, Q.Z)) return false;
				Y = A.Y + T * (Z.Y - A.Y);
				return true;
			};
			if (Meets(Join, World(B, Tool(false, At)), .24f) ||
				Meets(World(B, Tool(false, At, 0)), Join, .06f)) return true;
		}
		return false;
	}

	static void Active(FVigilSim& S, FVigilBody& B, const FMove& M, int32 Elapsed)
	{
		if (Elapsed < 0 || Elapsed >= B.Active) return;
		if (M.Id == TEXT("keeper_oil"))
		{
			for (const FVigilWarning& W : S.Warnings)
				if (W.By == B.Id && W.Move == M.Id && W.Lands == S.Tick + 48) Release(S, B, W);
			return;
		}
		const bool bSweep = M.Id == TEXT("keeper_sweep");
		if (!Elapsed)
		{
			const bool bLoss = M.Id == TEXT("keeper_loss");
			const FName SurfaceName = bLoss ? TEXT("fire") : TEXT("bronze");
			FSpot Q = bLoss ? Point(B) : World(B, Tool(!bSweep, 0));
			if (bLoss) Q.Y = Surface(S);
			int32 Id = 0;
			for (const FVigilWarning& W : S.Warnings)
				if (W.By == B.Id && W.Move == M.Id && W.Lands == S.Tick) { Id = W.Id; break; }
			ContactCue(S, B, TEXT("swing"), M.Id, SurfaceName, Id, Q, Q, M.Reach);
			if (!bSweep)
			{
				ContactCue(S, B, TEXT("impact"), M.Id, SurfaceName, Id, Q, Q, M.Reach);
				Ring(S, B, M, Q);
			}
		}
		if (!bSweep) return;
		for (FVigilBody& P : S.Bodies)
		{
			float Y = 0;
			if (!P.IsHero() || !P.Live() || AlreadyHit(B.Enemy, P.Id) || !SweptTool(S, B, P, Elapsed, Y)) continue;
			const FName Result = VigilCombat::Hit(S, B, P, M.Id, M.Damage, 0, Heading(B, P), false, false, 0, 0, Y);
			if (!B.Live() || B.Action != M.Id) return;
			if (!Result.IsNone()) Record(B.Enemy, P.Id);
		}
	}

	static void Begin(FVigilSim& S, FVigilBody& B, FName Id, int32 Target)
	{
		const FMove* M = ById(B, Id);
		if (!M) return;
		FVigilEnemyState& AI = B.Enemy;
		B.Target = AI.Target = Target;
		AI.Move = Id; AI.AimLock = S.Tick;
		for (int32& Hit : AI.LastStrike) Hit = 0;
		B.Act(S.Tick, Id, Ticks(M->WindupMs), Ticks(M->ActiveMs), Ticks(M->RecoveryMs));
		if (Id == TEXT("keeper_open"))
		{
			++B.Phase;
			AI.PhaseStart = S.Tick; AI.SpecialReady = S.Tick + B.Duration();
			auto& E = S.Emit(TEXT("bossPhase"), B.Id);
			E.Id = B.Id; E.Kind = B.Kind; E.Phase = B.Phase; E.X = B.X; E.Z = B.Z;
			return;
		}
		if (M->Shape.IsNone()) return;
		if (Id == TEXT("keeper_oil"))
		{
			for (int32& Hit : AI.Name.OilHits) Hit = 0;
			const FVigilBody* P = S.Find(Target);
			const FSpot Centre = P ? Point(*P) : Plus(Point(B), Normal(B.Yaw), 5.f);
			const FSpot Sideways = Normal(B.Yaw + UE_PI * .5f);
			for (int32 I = 0; I < 3; ++I)
			{
				FSpot Q = Plus(Centre, Sideways, (I - 1) * (B.Enemy.Pattern & 1 ? 2.45f : -2.45f));
				S.Place(Q.X, Q.Z, .35f);
				// Clip a side drop to this side of an intervening pier.
				for (int32 J = 0; J < 10 && S.Blocked(B.X, B.Z, Q.X, Q.Z); ++J)
					Q = Mix(Point(B), Q, .85f);
				Warn(S, B, Id, M->Shape, Q.X, Q.Z, B.Yaw, M->Reach, 0, false, S.Tick + 132 + 12 * I, S.Tick);
			}
			return;
		}
		const FSpot Q = Id == TEXT("keeper_tamp") ? World(B, Tool(true, 0)) : Point(B);
		const float Yaw = B.Yaw + (Id == TEXT("keeper_sweep") ? FMath::Atan2(Offset, 3.49128f) : 0.f);
		Warn(S, B, Id, M->Shape, Q.X, Q.Z, Yaw, M->Reach, M->Span, M->bRed, S.Tick + B.Windup, S.Tick);
	}

	static void Plant(FVigilSim& S, FVigilBody& B, const FVigilBody& P)
	{
		FVigilNameState& V = B.Enemy.Name;
		const int32 Id = V.Station;
		V.T = S.Tick;
		B.Variant = (B.Variant & 0xF000) | (Id + 1);
		if (B.Phase >= 2)
		{
			int32 Other = -1;
			float Best = BIG_NUMBER;
			const FSpot D{V.DropX, V.DropZ};
			const FSpot Z = Site(Id, {V.NX, V.NZ}).Z;
			const FSpot E = Mix(D, Z, 3.45f / FMath::Max(.01f, Gap(D, Z)));
			for (int32 I = 0; I < 12; ++I)
			{
				if (!(LowLamps & (1 << I)) || I == Id) continue;
				const FSpot L = VigilKeeper::Lamps[I];
				if (Span(L, D, E) < 3.25f) continue;
				const float Cost = Gap(L, {V.DropX, V.DropZ}) + ((S.Lamps & (1 << I)) ? 0.f : 6.f) +
					(S.Blocked(L.X, L.Z, V.DropX, V.DropZ) ? 12.f : 0.f);
				if (Cost < Best) { Best = Cost; Other = I; }
			}
			if (Other >= 0) B.Variant |= (Other + 1) << 4;
		}
		B.Yaw = FMath::Atan2(-V.NX, -V.NZ);
		Begin(S, B, TEXT("keeper_snuff"), P.Id);
	}

	static void AdvanceRitual(FVigilSim& S, FVigilBody& B)
	{
		const FVigilNameState& V = B.Enemy.Name;
		const int32 Age = S.Tick - V.T;
		if (V.Station < 0) return;
		if (Age >= Snuff) SnuffLamp(S, B, 0);
		if (Age >= Reflection) SnuffLamp(S, B, 1);
		if (Age <= Landing)
		{
			const float U = Sat(float(Age - Retreat) / (Landing - Retreat));
			const FSpot Q = Plus(VigilKeeper::Lamps[V.Station], {V.NX, V.NZ}, LowRadius + (FarRadius - LowRadius) * U);
			B.X = Q.X; B.Z = Q.Z;
		}
		if (Age >= Fall && !V.Id) FallName(S, B);
		if (Age < Landing) return;
		if (B.Action != TEXT("keeper_draw") || S.Tick - B.ActionTick >= B.Duration())
			Begin(S, B, TEXT("keeper_draw"), B.Target);
		if (Age > Landing && V.Id)
			Turn(B, Bearing(Point(B), {V.X, V.Z}), 80);
	}

	static bool Seek(FVigilSim& S, FVigilBody& B, const FVigilBody& P)
	{
		FVigilNameState& V = B.Enemy.Name;
		if (V.Station < 0)
		{
			const FStation Selected = Choose(S, B, P);
			if (Selected.Lamp < 0)
			{
				B.Enemy.SpecialReady = S.Tick + 100;
				return false;
			}
			V.Station = Selected.Lamp;
			V.NX = Selected.N.X; V.NZ = Selected.N.Z;
			V.DropX = Selected.D.X; V.DropZ = Selected.D.Z;
			V.SeekUntil = S.Tick + FMath::Min(450, 135 + FMath::CeilToInt(32.f * Gap(Point(B), Selected.A)));
		}
		const FStation Current = Site(V.Station, {V.NX, V.NZ});
		const float D = Gap(Point(B), Current.A);
		const float Facing = FMath::Atan2(-V.NX, -V.NZ);
		if (V.SeekUntil <= S.Tick || (D <= .09f && !Safe(S, Current, {V.DropX, V.DropZ}, 0)))
		{
			V.Station = -1;
			B.Enemy.SpecialReady = S.Tick + 180;
			return false;
		}
		if (D <= .05f)
		{
			Turn(B, Facing, 175);
			if (FMath::Abs(Delta(B.Yaw - Facing)) > 3.f * Rad) return true;
			S.Move(B, Current.A.X - B.X, Current.A.Z - B.Z);
			if (Gap(Point(B), Current.A) < .0001f) Plant(S, B, P);
			return true;
		}
		const float Angle = Bearing(Point(B), Current.A);
		const FHost& Spec = VigilMonsters::Find(B.Kind);
		if (D < 1.4f && Open(S, Point(B), Current.A, B.Radius))
		{
			Turn(B, Facing, 145);
			if (B.Combat.Pinned <= S.Tick)
				Advance(S, B, Angle, FMath::Min(D, Spec.Speed * Sat(1 - B.Combat.Slow) / Hz));
		}
		else Steer(S, B, Spec, Angle, Angle, Spec.Speed);
		return true;
	}

	static void Step(FVigilSim& S, FVigilBody& B, FVigilBody& P, int32 Age)
	{
		FVigilEnemyState& AI = B.Enemy;
		if (Age < B.Duration())
		{
			if (const FMove* M = ById(B, AI.Move); M && !M->Shape.IsNone())
				Active(S, B, *M, Age - B.Windup);
			return;
		}
		if (B.Action != TEXT("locomotion"))
		{
			if (B.Action == TEXT("staggered")) B.Stagger = 0;
			if (!AI.Move.IsNone()) Interrupt(S, B);
			B.Act(S.Tick, TEXT("locomotion"));
			AI.Ready = S.Tick + 20;
		}
		if ((B.Phase == 1 && B.Hp <= .5f * B.MaxHp) ||
			(B.Phase == 2 && B.Phases >= 3 && B.Hp <= .2f * B.MaxHp))
		{
			AI.Name.Station = -1;
			Begin(S, B, TEXT("keeper_open"), P.Id);
			return;
		}
		if (S.Tick >= AI.SpecialReady && Seek(S, B, P)) return;
		const FHost& Spec = VigilMonsters::Find(B.Kind);
		const float D = Distance(B, P), A = Heading(B, P);
		const bool bSight = !S.Blocked(P.X, P.Z, B.X, B.Z);
		const bool bReady = bSight && S.Tick >= AI.Ready;
		// Alternate a close stroke with a planted press. After the pair
		// throw oil across the party, even when a shield hugs the coat.
		const int32 Beat = AI.Pattern % 4;
		const bool bOil = Beat == 2 || (D > 4.1f && D <= 17.f && (Beat == 0 || S.Tick > AI.Ready + 102));
		if (bReady && (D <= 4.1f || bOil))
		{
			Turn(B, A, 160);
			if (FMath::Abs(Delta(B.Yaw - A)) > 6.f * Rad) return;
			const bool bPress = !bOil && Beat == 1;
			if (bPress && D < 2.35f && S.Tick <= AI.Ready + 40 && B.Combat.Pinned <= S.Tick)
			{
				const float Amount = FMath::Min(2.35f - D, Spec.Speed * Sat(1 - B.Combat.Slow) / Hz);
				if (Amount > .001f && !Advance(S, B, A + UE_PI, Amount)) return;
			}
			const FSpot Cap = World(B, Tool(true, 0));
			const bool bTamp = bPress && D >= 1.8f && !S.Blocked(B.X, B.Z, Cap.X, Cap.Z);
			Begin(S, B, bOil ? TEXT("keeper_oil") : bTamp ? TEXT("keeper_tamp") : TEXT("keeper_sweep"), P.Id);
			++AI.Pattern;
		}
		else Steer(S, B, Spec, A, A, D < 2.f && bSight ? 0.f : Spec.Speed);
	}

	static void Resolve(FVigilSim& S, FVigilBody& B)
	{
		if (B.Live())
		{
			Oil(S, B);
			if (B.Live()) ResolveName(S, B);
		}
		if (!B.Live() && (!B.Enemy.Move.IsNone() || B.Enemy.Name.Id || (B.Variant & 4095))) Interrupt(S, B);
		S.Fields.RemoveAll([&S](const FVigilField& F)
		{
			return F.Until <= S.Tick && (F.Kind == TEXT("lost_name") || F.Kind == TEXT("carried_name") ||
				F.Kind == TEXT("keeper_oil"));
		});
	}
}
