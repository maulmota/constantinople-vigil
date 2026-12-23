// Keep party limits, encounter accounting and reflected signatures in the
// gameplay suite. All clocks and bodies live in a fresh simulation per case.
static bool CheckGuard(FString& Error)
{
	const auto Fail = [&Error](const TCHAR* Why){ Error = FString(TEXT("Honour Guard: ")) + Why; return false; };
	for (int32 Players = 1; Players <= 4; ++Players)
	{
		for (int32 Mode = 0; Mode < 3; ++Mode)
		{
			FVigilSim S;
			S.Reset(303, TEXT("gilded"), TEXT("lamplight"));
			S.Tick = 300; S.Phase = TEXT("wave");
			if (Mode) S.Oaths.Add(TEXT("all_at_once"));
			if (Mode == 2) S.Practice = TEXT("bellfounder");
			for (int32 I = 0; I < Players; ++I)
			{
				auto& P = S.AddHero(FVigilBuild(), TEXT("Pilot"));
				P.X = P.Z = P.PrevX = P.PrevZ = 0;
			}
			for (int32 I = 0; I < 9; ++I)
			{
				const float Angle = I * 2.f * UE_PI / 9.f;
				S.Spawn(TEXT("drowned_oarsman"), 1.8f * FMath::Sin(Angle), 1.8f * FMath::Cos(Angle));
			}
			S.Tick += 61;
			Step(S);
			const int32 Expected = Players + 1 + (Mode == 1 ? (Players > 2 ? 2 : 1) : 0);
			if (S.Warnings.Num() != Expected) return Fail(TEXT("ordinary attack slots"));
			for (const auto& W : S.Warnings)
				if (W.Lands - W.Tick < 36) return Fail(TEXT("shortened attack warning"));
		}
	}
	for (int32 Mode = 0; Mode < 3; ++Mode)
	{
		const int32 Players = Mode == 1 ? 4 : 1;
		const int32 Escorted = Mode == 2 ? 0 : 4;
		FVigilSim S;
		S.Reset(263, TEXT("gilded"), TEXT("lamplight"));
		S.Bellfounder = true;
		if (Mode == 2) S.Practice = TEXT("bellfounder");
		S.Oaths.Add(TEXT("honour_guard"));
		S.Oaths.Add(TEXT("second_breath"));
		for (int32 I = 0; I < Players; ++I) S.AddHero(FVigilBuild(), TEXT("Watch"));
		S.Start(Mode == 1 ? 12 : 3, true);
		for (int32 Tick = 0; Tick < 179; ++Tick) S.Step();
		if (S.Bodies.Num() != Players || S.Phase != TEXT("breath")) return Fail(TEXT("premature escort"));
		S.Step();
		if (S.EnemiesLeft != Players + Escorted) return Fail(TEXT("escort size"));
		for (auto& B : S.Bodies)
		{
			if (B.IsHero()) continue;
			if (B.SpawnWave != 2 || B.SpawnTick != S.Tick || B.Action != TEXT("spawn") ||
				(!B.IsBoss() && B.Kind != TEXT("drowned_oarsman"))) return Fail(TEXT("wrong entrance"));
			if (!B.IsBoss())
			{
				bool OnRiver = false;
				for (float Z : VigilArena::Rivers) OnRiver |= FMath::Abs(Z - B.Z) < .01f;
				if (!OnRiver) return Fail(TEXT("escort outside the green river"));
				for (const auto& Other : S.Bodies)
					if (B.Id != Other.Id && Distance(B, Other) < B.Radius + Other.Radius + (Other.IsHero() ? 4.f : .6f))
						return Fail(TEXT("escort spawn clearance"));
			}
			if (B.IsBoss() == (Mode != 0)) B.Hp = 0;
		}
		S.Step();
		if (Mode != 2)
		{
			if (!S.Fighting() || S.EnemiesLeft != (Mode ? Escorted : Players))
				return Fail(TEXT("partial kill ended or restarted the fight"));
			for (auto& B : S.Bodies) if (!B.IsHero()) B.Hp = 0;
			S.Step();
		}
		if (S.Fighting() || S.EnemiesLeft) return Fail(TEXT("extra wave after the last kill"));
		for (const auto& P : S.Bodies)
			if (P.IsHero() && (P.Experience != (Mode == 2 ? 0 : 400) || P.BaseLoot != (Mode == 2 ? 0 : 145)))
				return Fail(TEXT("changed boss reward budget"));
	}
	return true;
}

// The hostile jet is a committed line. A rejected sidestep must not
// silently switch the liquid which the player sees in the canister.
static bool CheckEchoDeck(FString& Error)
{
	const auto Fail = [&Error](const TCHAR* Why){ Error = FString(TEXT("Echo deck: ")) + Why; return false; };
	FVigilSim S;
	S.Reset(256, TEXT("gilded"), TEXT("dusk"));
	S.Watch = 12; S.Tick = 300; S.Phase = TEXT("wave");
	auto& P = S.AddHero(FVigilBuild(), TEXT("Witness"));
	auto& B = S.Spawn(TEXT("echo"), 0, 0);
	P.X = P.PrevX = 0; P.Z = P.PrevZ = 3;
	B.EchoOf = TEXT("alchemist"); B.Enemy.Owner = P.Id;
	B.Boons.Add(TEXT("two_tanks"));
	S.Tick += 120;
	P.Act(S.Tick - 6, TEXT("dodge"), 0, 30);
	B.Act(S.Tick, TEXT("locomotion"));
	auto& Pier = S.Fields.AddDefaulted_GetRef();
	Pier.Kind = TEXT("column"); Pier.R = .7f; Pier.Until = S.Tick + 44;
	Pier.X = 1.5f * FMath::Sin(Side(B) * 105.f * Rad);
	Pier.Z = 1.5f * FMath::Cos(Side(B) * 105.f * Rad);
	if (MirrorDefence(S, B, P, 3, 0) || B.Combat.bBrine) return Fail(TEXT("blocked dodge toggled tank"));
	S.Fields.Reset();
	B.FrozenUntil = S.Tick + 1;
	Step(S);
	if (B.Combat.bBrine) return Fail(TEXT("frozen Echo toggled tank"));
	++S.Tick;
	Step(S);
	if (!B.Combat.bBrine || B.Action != TEXT("dodge") || S.Events.Last().Move != TEXT("two_tanks") ||
		!S.Events.Last().On || S.Events.Last().Element != TEXT("water")) return Fail(TEXT("missing brine cue"));
	for (int32 Age = 1; Age < B.Active; ++Age) { ++S.Tick; MirrorRoll(S, B, Age); }
	if (!B.Combat.bBrine) return Fail(TEXT("tank changed while rolling"));
	const FMove* Jet = ById(B, TEXT("jet_1"));
	if (!Jet) return Fail(TEXT("missing jet"));
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		B.X = B.Z = B.PrevX = B.PrevZ = B.Yaw = 0;
		P.Act(S.Tick, TEXT("locomotion"));
		P.Combat.Soaked = P.Combat.Burning = 0; P.Conditions = 0;
		P.FrozenUntil = B.FrozenUntil = 0;
		S.Events.Reset();
		Start(S, B, *Jet, P);
		S.Tick += B.Windup;
		Step(S);
		const FName Fluid = Pass == 0 ? TEXT("water") : TEXT("fire");
		if (!S.Events.FindByPredicate([Fluid](const FVigilEvent& E)
			{ return E.Type == TEXT("swing") && E.Move == TEXT("jet_1") && E.Element == Fluid; }))
			return Fail(TEXT("jet cue did not follow tank"));
		if ((P.Combat.Soaked > S.Tick) != (Pass == 0) || (P.Combat.Burning > S.Tick) != (Pass == 1))
			return Fail(TEXT("jet applied the wrong condition"));
		if (Pass == 0)
		{
			S.Tick += 360;
			Interrupt(S, B);
			P.Act(S.Tick - 6, TEXT("dodge"), 0, 30);
			if (!MirrorDefence(S, B, P, 3, 0) || B.Combat.bBrine || S.Events.Last().On)
				return Fail(TEXT("second dodge did not restore fire"));
		}
	}

	B.Boons.Add(TEXT("river_step")); B.Boons.Add(TEXT("backwash"));
	B.Enemy.EchoBeat = 3; P.Combat.Soaked = 0;
	S.Fields.Reset(); S.Warnings.Reset();
	EchoContact(S, B, P, TEXT("jet_1"), true);
	if (!WaterFinisher(B, TEXT("bolt_1")) || WaterFinisher(B, TEXT("pinning_roll")) ||
		P.Combat.Soaked || S.Fields.Num() != 1 || S.Fields[0].Kind != TEXT("water_echo") ||
		!S.Fields[0].Combat.bHostile) return Fail(TEXT("water without Undertow"));
	B.Boons.Reset();
	B.Boons.Add(TEXT("gold_answer")); B.Boons.Add(TEXT("last_leaf")); B.Boons.Add(TEXT("assay"));
	B.Hp -= 20; P.Hp = P.MaxHp; P.Shield = 0;
	const float Before = B.Hp;
	CrackGold(S, B, P);
	if (P.Hp != P.MaxHp - 25 || B.Hp != Before + 8 || P.Combat.AssayReady != S.Tick + 300)
		return Fail(TEXT("Assay and Golden Hour"));
	CrackGold(S, B, P);
	if (P.Hp != P.MaxHp - 30 || B.Hp != Before + 8)
		return Fail(TEXT("duplicate Assay"));
	return true;
}
