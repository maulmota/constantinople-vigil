// First roster. Times and positions are shared with the paired simulation traces.
static bool CheckIdentity(FString& Error)
{
	const auto Fail = [&Error](const TCHAR* What){ Error = FString(TEXT("Enemy timing: ")) + What; return false; };
	FVigilSim S;
	const auto Stage = [&S](float HeroX, float HeroZ)
	{
		S.Reset(41, TEXT("gilded"), TEXT("dusk"));
		FVigilBuild Build;
		Build.CritChance = 0;
		S.AddHero(Build, TEXT("Witness"));
		S.Start(3, true);
		S.Phase = TEXT("wave"); S.Wave = 2; S.Next = 6;
		auto& Hero = S.Bodies[0];
		Hero.X = Hero.PrevX = HeroX;
		Hero.Z = Hero.PrevZ = HeroZ;
		Hero.Input.Aim = Hero.Yaw = UE_PI;
	};
	for (int32 Sign : {-1, 1})
		for (FName Kind : {FName(TEXT("drowned_oarsman")), FName(TEXT("gilt_hound"))})
		{
			Stage(Sign * 13.84f, 4.45f);
			auto& B = S.Spawn(Kind, Sign * 13.84f, .23f);
			B.Act(0, TEXT("locomotion")); B.Enemy.Ready = 0; B.Yaw = 0;
			const bool Hound = Kind == TEXT("gilt_hound");
			const auto& Hero = S.Bodies[0];
			const int32 Due = Hound ? 40 : 53;
			while (S.Tick < Due - 1) S.Step();
			if (Hero.Hp != Hero.MaxHp) return Fail(TEXT("early hit through arcade column"));
			S.Step();
			if (Hero.Hp != Hero.MaxHp - (Hound ? 15 : 17) || B.Enemy.Dash != 0 || Locked(B, S.Tick))
				return Fail(TEXT("glancing stride stopped at column or planted on impact"));
		}
	for (int32 Late = 0; Late <= 1; ++Late)
	{
		Stage(0, 1.74f);
		auto& B = S.Spawn(TEXT("gilt_hound"), 0, 0);
		auto& Hero = S.Bodies[0];
		Start(S, B, *ById(B, TEXT("leap")), Hero);
		while (S.Tick < 31)
		{
			FVigilInput Command;
			Command.Seq = S.Tick + 1;
			Command.Buttons = Command.Seq == 20 + Late ? 1 : 0;
			S.Input(Hero.Id, Command);
			S.Step();
		}
		if (!Late && (Hero.Hp != Hero.MaxHp || B.Live() || S.Phase != TEXT("boon")))
			return Fail(TEXT("same-tick spear failed to stop a leaping hound"));
		if (Late && (Hero.Hp != Hero.MaxHp - 15 || !B.Live()))
			return Fail(TEXT("late spear pre-empted a landed bite"));
	}
	Stage(0, 7);
	{
		auto& W = S.Spawn(TEXT("chain_warden"), 0, 0);
		W.Act(0, TEXT("locomotion")); W.Enemy.Ready = 0;
		S.Tick = 1; Step(S);
		if (W.Action != TEXT("slam")) return Fail(TEXT("missing opening slam"));
		W.Hp = .5f * W.MaxHp;
		S.Tick = 34; Step(S);
		if (W.Action != TEXT("anchor")) return Fail(TEXT("anchor did not interrupt slam"));
		S.Tick = W.ActionTick + W.Duration(); Step(S);
		if (W.Action != TEXT("hook")) return Fail(TEXT("anchor reset Warden combination"));
		S.Bodies[0].Z = W.Radius + S.Bodies[0].Radius - .01f;
		S.Tick += W.Windup; Step(S);
		if (S.Bodies[0].Hp != S.Bodies[0].MaxHp - 20 || S.Bodies[0].Combat.PushZ != 0)
			return Fail(TEXT("point-blank hook pushed outward"));
	}
	// Death side effects can append fields and events, or cause other deaths.
	// Never carry pointers to an actor from AI selection into the weapon pass.
	Stage(0, 1.8f);
	S.Oaths.Add(TEXT("oil_on_water"));
	for (int32 I = 0; I < 2; ++I)
	{
		auto& B = S.Spawn(TEXT("drowned_oarsman"), 0, 0);
		Start(S, B, *ById(B, TEXT("overhead")), S.Bodies[0]);
	}
	S.Tick = 45;
	FPendingAttacks Pending;
	Step(S, &Pending);
	if (Pending.Num() != 2) return Fail(TEXT("missing queued overhead"));
	VigilCombat::Hit(S, S.Bodies[0], S.Bodies[1], TEXT("thrust_1"), 100, 0, UE_PI);
	S.Bodies.Reserve(256);
	Contacts(S, Pending);
	if (S.Bodies[1].Live() || S.Fields.IsEmpty() || S.Bodies[0].Hp != S.Bodies[0].MaxHp - 14)
		return Fail(TEXT("stale strike after death and oil spill"));
	for (bool Original : {false, true})
	{
		const auto LastFighter = [&S, Original]()
		{
			S.Reset(41, TEXT("gilded"), TEXT("dusk"));
			S.Original = Original;
			for (int32 I = 0; I < 4; ++I) S.AddHero(FVigilBuild(), TEXT("Witness"));
			S.Start(3, true);
			for (int32 I = 4; I >= 2; --I) S.RemoveHero(I);
			S.Phase = TEXT("wave"); S.Wave = 2; S.Tick = 1;
			S.Bodies[0].Z = 1.8f;
		};
		LastFighter();
		auto& W = S.Spawn(TEXT("chain_warden"), 0, 0);
		W.Act(0, TEXT("locomotion")); W.Hp *= .5f;
		Step(S);
		S.Tick += W.Windup; Step(S);
		if (W.Enemy.Anchor != (Original ? 440.f : 140.f)) return Fail(TEXT("anchor lost party policy"));
		LastFighter();
		for (int32 I = 0; I < 4; ++I)
		{
			auto& B = S.Spawn(TEXT("drowned_oarsman"), 0, 0);
			B.Act(0, TEXT("locomotion")); B.Enemy.Ready = 0;
		}
		const int32 Next = S.Next;
		Step(S);
		if (S.Warnings.Num() != (Original ? 4 : 2) || S.Next != Next + (Original ? 0 : 2))
			return Fail(TEXT("attack pressure or warning ids after departures"));
		Stage(.23f, 1.25f);
		S.Original = Original;
		auto& Hound = S.Spawn(TEXT("gilt_hound"), 0, 0);
		Hound.Yaw = 0; S.Tick = 30;
		Start(S, Hound, *ById(Hound, TEXT("leap")), S.Bodies[0]);
		S.Tick += Hound.Windup;
		Step(S);
		const auto* Contact = S.Events.FindByPredicate([](const FVigilEvent& E)
		{
			return E.Type == TEXT("hit") && E.Move == TEXT("leap");
		});
		if (!Contact || FMath::Abs(Contact->X) > .0001f || FMath::Abs(Contact->Y - (Original ? 1.15f : .95f)) > .0001f)
			return Fail(TEXT("off-axis bite contact"));
		Stage(0, 2);
		S.Original = Original;
		auto& Sentinel = S.Spawn(TEXT("bronze_sentinel"), 0, 0);
		S.Tick = 1;
		Start(S, Sentinel, *ById(Sentinel, TEXT("chain_1")), S.Bodies[0]);
		S.Tick = 23;
		VigilCombat::Hit(S, S.Bodies[0], Sentinel, TEXT("thrust_1"), 18, 0, UE_PI);
		if (S.Warnings.Num() != 1 || S.Warnings[0].Lands != 46 || Sentinel.Enemy.AimLock != (Original ? 26 : 29) ||
			S.Warnings[0].AimLockTick != Sentinel.Enemy.AimLock)
			return Fail(TEXT("wind-up hitstop moved the wrong warning clock"));
		Stage(0, 6.4f);
		S.Original = Original;
		S.Bodies[0].Build.CritChance = 1;
		auto& Warden = S.Spawn(TEXT("chain_warden"), 0, 0);
		Warden.Act(0, TEXT("locomotion"));
		Warden.Hp *= .5f;
		const float Before = Warden.Hp;
		while (S.Tick < 105)
		{
			FVigilInput Command;
			Command.Seq = S.Tick + 1;
			Command.Buttons = Command.Seq == 90 ? 1 : 0;
			S.Input(S.Bodies[0].Id, Command);
			S.Step();
		}
		if (Warden.Hp != Before || Warden.Enemy.Anchor != (Original ? 111.f : 122.f) || S.Bodies[0].Fervour != 5)
			return Fail(TEXT("exposed anchor link charged the wrong health or fervour"));
	}
	return true;
}
