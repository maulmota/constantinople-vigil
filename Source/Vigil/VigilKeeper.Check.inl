// Compiled into the normal -VigilTests path. No scene, render thread or
// actor assets are required for testing the authoritative 60 Hz contract.
static bool CheckKeeper(FString& Error)
{
	using namespace VigilKeeper;
	const auto Fail = [&Error](const TCHAR* Label)
	{
		Error = FString(TEXT("Keeper: ")) + Label;
		return false;
	};
	const auto At = [](FVigilBody& Hero, float X, float Z)
	{
		Hero.X = Hero.PrevX = X;
		Hero.Z = Hero.PrevZ = Z;
	};
	const auto Occurrences = [](const FVigilSim& S, FName Move)
	{
		int32 Count = 0;
		for (const auto& E : S.Events) if (E.Move == Move && E.Type == TEXT("impact")) ++Count;
		return Count;
	};
	const auto Setup = [&At](FVigilSim& S, FName Nave, int32 Team)
	{
		S.Reset(41, Nave, TEXT("dusk"));
		S.Phase = TEXT("wave"); S.Tick = 240; S.Keeper = S.Boss = true;
		for (int32 J = 0; J < Team; ++J)
			At(S.AddHero(FVigilBuild(), TEXT("Reader")), -8.9f + J * 1.5f, 4);
		FVigilBody& B = S.Spawn(TEXT("keeper"), -8.9f, -5);
		B.Act(S.Tick, TEXT("locomotion"));
		B.Yaw = -UE_PI * .5f;
		B.Phase = 2;
		FVigilNameState& V = B.Enemy.Name;
		V.Station = 7; V.NX = 1; V.NZ = 0;
		V.DropX = -8.f; V.DropZ = 2.f;
		Keeper::Plant(S, B, S.Bodies[0]);
	};
	for (int32 J = 0; J < 12; ++J)
	{
		const auto L = VigilKeeper::Lamps[J];
		if (L.X != VigilEnemies::Lamps[J].X || L.Z != VigilEnemies::Lamps[J].Z ||
			L.X != VigilCombat::Detail::Lamps[J].X || L.Z != VigilCombat::Detail::Lamps[J].Z ||
			((LowLamps & (1 << J)) != 0) != (L.Y == 7.f)) return Fail(TEXT("lamp coordinates"));
	}
	// Entire high reach, exact radial tool length, and contact with the
	// flared metal hood on both sides of the projected fan.
	const float Reach2 = FMath::Square(.525f) + FMath::Square(Pendant - 3.982f) + FMath::Square(1.6f - .75093051f);
	if (FMath::Abs(Reach2 - 7.84f) > .0001f) return Fail(TEXT("snuffer grip"));
	{
		FVigilSim S;
		Setup(S, TEXT("gilded"), 1);
		FVigilBody& B = S.Bodies[1];
		FVigilBody& P = S.Bodies[0];
		Interrupt(S, B);
		At(B, 0, 0); B.Yaw = .52f;
		for (int32 Tick = 0; Tick <= SweepTicks; ++Tick)
		{
			const bool bPress = Tick == SweepTicks;
			const FPoint Grip = Tool(bPress, float(Tick), 0), Tip = Tool(bPress, float(Tick));
			const float D2 = FMath::Square(Keeper::Gap(Grip, Tip)) + FMath::Square(Tip.Y - Grip.Y);
			if (FMath::Abs(D2 - 7.84f) > .0001f) return Fail(TEXT("moving tool length"));
			if (bPress)
			{
				if (FMath::Abs(Tip.X + .25f) > .001f || FMath::Abs(Tip.Z - 3.003769f) > .001f ||
					FMath::Abs(Tip.Y - .03f) > .001f) return Fail(TEXT("tamp contact"));
				continue;
			}
			const FPoint Q = Keeper::World(B, Tool(false, float(Tick), 2.42f));
			At(P, Q.X, Q.Z);
			float H = 0;
			if (!Keeper::SweptTool(S, B, P, Tick, H) || FMath::Abs(H - Q.Y) > .02f)
				return Fail(TEXT("hood sample"));
		}
		At(B, 13, 2.2f); B.Yaw = UE_PI * .5f;
		At(P, 15.4f, 2.2f);
		float H = 0;
		if (!S.Blocked(B.X, B.Z, P.X, P.Z) || Keeper::SweptTool(S, B, P, 11, H))
			return Fail(TEXT("snuffer through a column"));
	}
	for (const TCHAR* Nave : {TEXT("gilded"), TEXT("drowned"), TEXT("burning")})
		for (int32 Mask : {4095, 0xDB6, 0})
		{
			FVigilSim S;
			Setup(S, Nave, 4);
			S.Lamps = Mask;
			FVigilBody& B = S.Bodies[4];
			auto& V = B.Enemy.Name;
			const int32 Start = V.T;
			const int32 I = LampIndex(B, 0), J = LampIndex(B, 1);
			if (I != 7 || I == J || J < 0 || !(LowLamps & (1 << J))) return Fail(TEXT("reflected lamp"));
			const int32 Pair = (1 << I) | (1 << J);
			for (int32 Age = 0; Age <= Landing; ++Age)
			{
				S.Tick = Start + Age;
				Keeper::AdvanceRitual(S, B);
				const int32 Dark = Age < Snuff ? 0 : Age < Reflection ? (1 << I) : Pair;
				if (LockedLamps(S) != Dark || S.Lamps != (Mask & ~Dark)) return Fail(TEXT("reservation clock"));
				const float Expected = 1.6f + 4.6f * Sat(float(Age - 132) / 96.f);
				const FPoint Tip = Keeper::World(B, {0, Expected});
				if (Keeper::Gap(Tip, VigilKeeper::Lamps[I]) > .001f || !Locked(B, S.Tick))
					return Fail(TEXT("retreat or anchor drift"));
				float X = 0, Z = 0, Y = 0;
				if ((Age >= Fall) != GazePoint(S, B, X, Z, Y) ||
					(Age == Fall && FMath::Abs(Y - Wick) > .001f) ||
					(Age == Landing && FMath::Abs(Y - Surface(S) - .54f) > .001f))
					return Fail(TEXT("fall and gaze"));
			}
			if (Occurrences(S, TEXT("name_snuff")) != 2 || Occurrences(S, TEXT("name_fall")) != 1)
				return Fail(TEXT("one name for two lamps"));
			const int32 NameId = V.Id;
			FVigilBody& A = S.Bodies[0];
			FVigilBody& C = S.Bodies[1];
			FVigilBody& D = S.Bodies[2];
			FVigilBody& E = S.Bodies[3];
			At(A, V.X - .5f, V.Z); At(C, V.X + .5f, V.Z);
			At(D, V.X, V.Z); D.RungOut = true;
			At(E, V.X, V.Z); E.bSuspended = true;
			A.Hp = 1;
			Keeper::Resolve(S, B);
			if (V.Carrier != A.Id || Occurrences(S, TEXT("name_catch")) != 1 || A.Hp != 1)
				return Fail(TEXT("simultaneous first contact"));
			const int32 Until = V.Deadline;
			if (Until < S.Tick + Carry || Until > S.Tick + Carry + CornerGrace) return Fail(TEXT("fixed deadline"));
			// Drop at a pier while the carrier is being pushed. An inert
			// reconnect seat and a spectator cannot claim it. Repeated
			// passes keep the original deadline.
			At(A, 12.54f, 11.5f);
			A.Combat.PushX = 3;
			++S.Tick; VigilCombat::Status(S, A); Keeper::Resolve(S, B);
			const float SafeX = V.X, SafeZ = V.Z;
			if (SafeX > 12.58f || SafeX < 12.f) return Fail(TEXT("pier collision"));
			At(C, SafeX - 3, SafeZ); At(D, SafeX, SafeZ); At(E, SafeX, SafeZ);
			A.bSuspended = true; At(A, 0, 0);
			++S.Tick; Keeper::Resolve(S, B);
			const FVigilField* Loose = NameField(S);
			if (!Loose || Loose->Id != NameId || Loose->Kind != TEXT("lost_name") || V.Carrier ||
				Loose->By != B.Id || Loose->X != SafeX || Loose->Z != SafeZ || Loose->Until != Until ||
				Loose->Warn != S.Tick || Loose->Start != S.Tick || Loose->End != S.Tick)
				return Fail(TEXT("drop and reconnect"));
			At(C, SafeX - .9f, SafeZ); C.Hp = 1;
			++S.Tick; Keeper::Resolve(S, B);
			if (V.Carrier != C.Id || V.Deadline != Until || V.Id != NameId) return Fail(TEXT("rescue clock"));
			C.DownUntil = S.Tick + 600;
			++S.Tick; Keeper::Resolve(S, B);
			if (V.Carrier || Occurrences(S, TEXT("name_drop")) != 2) return Fail(TEXT("downed runner"));
			C.DownUntil = 0; C.Hp = 1;
			++S.Tick; Keeper::Resolve(S, B);
			if (V.Carrier != C.Id || V.Deadline != Until) return Fail(TEXT("revival recapture"));
			// The carrier crosses the reflected disc on a large step.
			const FPoint Goal = VigilKeeper::Lamps[J];
			C.PrevX = Goal.X - 2.25f; C.X = Goal.X + 2.25f; C.PrevZ = C.Z = Goal.Z;
			++S.Tick; Keeper::Resolve(S, B);
			if (NameField(S) || V.Id || LockedLamps(S) || B.Action != TEXT("staggered") ||
				B.Duration() != Jam || S.Lamps != (Mask | Pair) || C.Hp != 1 || Occurrences(S, TEXT("name_home")) != 1)
				return Fail(TEXT("shared reflected return"));
		}
	// Remove the actual carrier from the array, invalidating references,
	// and let the ordinary field step remove the expired record first.
	{
		FVigilSim S;
		Setup(S, TEXT("gilded"), 2);
		const int32 Id = S.Bodies[2].Id;
		const int32 Hero = S.Bodies[0].Id;
		S.Tick += Landing;
		Keeper::AdvanceRitual(S, S.Bodies[2]);
		At(S.Bodies[0], S.Bodies[2].Enemy.Name.X, S.Bodies[2].Enemy.Name.Z);
		Keeper::Resolve(S, S.Bodies[2]);
		S.RemoveHero(Hero);
		FVigilBody* B = S.Find(Id);
		if (!B) return Fail(TEXT("missing Keeper"));
		++S.Tick;
		At(S.Bodies[0], 0, 0);
		Keeper::Resolve(S, *B);
		if (B->Enemy.Name.Carrier || Occurrences(S, TEXT("name_drop")) != 1)
			return Fail(TEXT("departed carrier"));
		S.Tick = B->Enemy.Name.Deadline;
		B->FrozenUntil = S.Tick + 30;
		VigilCombat::Fields(S);
		Keeper::Resolve(S, *B);
		if (NameField(S) || B->Variant != (1 << 12) || B->Action != TEXT("keeper_loss") ||
			Occurrences(S, TEXT("name_lost")) != 1 || S.Warnings.Num() != 1 ||
			S.Warnings[0].Lands != S.Tick + 75 || S.Warnings[0].Red || S.Warnings[0].Radius != 3.2f)
			return Fail(TEXT("loss after field expiry"));
		for (int32 Age = 1; Age < 82; ++Age)
		{
			++S.Tick;
			Keeper::Step(S, *B, S.Bodies[0], Age);
		}
		if (Occurrences(S, TEXT("keeper_loss")) != 1) return Fail(TEXT("single loss contact"));
	}
	// A cold primary, a second lamp relit just before contact, and an
	// unrelated toggle must all retain the correct state after rollback.
	{
		FVigilSim S;
		Setup(S, TEXT("burning"), 1);
		FVigilBody& B = S.Bodies[1];
		const int32 I = LampIndex(B, 0), J = LampIndex(B, 1);
		S.Lamps = 0;
		S.Tick += Snuff;
		Keeper::AdvanceRitual(S, B);
		S.Lamps |= 1 << J;
		S.Tick += Reflection - Snuff;
		Keeper::AdvanceRitual(S, B);
		S.Lamps |= 1 << 3;
		FVigilBody Moth;
		Moth.Kind = TEXT("lamp_moth"); Init(Moth);
		Moth.Enemy.Lamp = I; Moth.Enemy.bLampTaken = true;
		ReturnLamp(S, Moth);
		if (S.Lamps != (1 << 3)) return Fail(TEXT("moth bypassed the lamp lock"));
		S.Tick += Fall - Reflection;
		Keeper::AdvanceRitual(S, B);
		B.Hp = 0;
		Keeper::Resolve(S, B);
		if (S.Lamps != ((1 << J) | (1 << 3)) || B.Variant || !S.Fields.IsEmpty())
			return Fail(TEXT("rollback touched an unrelated lamp"));
	}
	// Release each globule individually. An interruption retires unused
	// warnings while existing arcs retain exactly their own landing cues.
	for (int32 Releases = 0; Releases <= 3; ++Releases)
	{
		FVigilSim S;
		Setup(S, TEXT("gilded"), 1);
		FVigilBody& B = S.Bodies[1]; FVigilBody& H = S.Bodies[0];
		Interrupt(S, B);
		At(B, 0, 0); At(H, 0, 5); B.Yaw = 0;
		const int32 T = S.Tick;
		Keeper::Begin(S, B, TEXT("keeper_oil"), H.Id);
		if (S.Warnings.Num() != 3) return Fail(TEXT("oil count"));
		for (int32 I = 0; I < 3; ++I)
		{
			const auto& W = S.Warnings[I];
			if (W.Red || W.Lands != T + 132 + 12 * I || W.Radius != 1.35f || W.AimLockTick != T)
				return Fail(TEXT("oil warning"));
		}
		const float Before = H.Hp;
		for (int32 Age = 1; Age <= 157; ++Age)
		{
			++S.Tick;
			if (Releases < 3 && Age == 84 + Releases * 12)
			{
				VigilCombat::KnockDown(S, B, 180);
				if (S.Warnings.Num() != Releases) return Fail(TEXT("released oil cancelled"));
			}
			if (B.Action == TEXT("keeper_oil")) Keeper::Step(S, B, H, Age);
			for (const auto& F : S.Fields)
			{
				if (F.Kind != TEXT("keeper_oil")) continue;
				if (F.End != F.Start + 48 || F.Until != F.End + 1 || F.By != B.Id ||
					FMath::Abs(F.X + 1.162f) > .001f || FMath::Abs(F.Z - .994f) > .001f)
					return Fail(TEXT("rim release"));
				if (F.End == S.Tick) At(H, F.Tx, F.Tz);
			}
			Keeper::Resolve(S, B);
		}
		if (Occurrences(S, TEXT("keeper_oil")) != Releases || !S.Fields.IsEmpty() ||
			Before - H.Hp != (Releases ? 17.f : 0.f)) return Fail(TEXT("one oil hit per fighter"));
	}
	return true;
}
