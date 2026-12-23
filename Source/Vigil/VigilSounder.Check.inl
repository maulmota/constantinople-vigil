// The moving gate must be reachable on a controller at ordinary walking
// speed, after a reaction, without stamina, class skills or a perfect input.
static bool CheckPassage(FName Hero, float Depth, int32 Port)
{
	FVigilSim S;
	S.Reset(418, TEXT("gilded"), TEXT("dusk"));
	S.Tick = 180; S.Phase = TEXT("wave"); S.Watch = 6; S.Waves = S.Wave = 2; S.Boss = true;
	FVigilBuild Build;
	Build.Hero = Hero;
	FVigilBody& P = S.AddHero(Build, TEXT("Pilot"));
	P.X = P.PrevX = 0; P.Z = P.PrevZ = Depth;
	FVigilBody& B = S.Spawn(TEXT("sounder"), 0, 0);
	B.Yaw = 0;
	const FName First = Port > 0 ? TEXT("sounder_port") : TEXT("sounder_starboard");
	Start(S, B, *ById(B, First), P);
	const auto& Kit = VigilCombat::Kit(Hero);
	const float Stick = Kit.WalkSpeed / Kit.RunSpeed;
	const int32 Arrives = S.Tick + 75 + FMath::RoundToInt((Depth - .85f) * 6.f);
	const int32 React = S.Tick + 36;
	for (int32 Frame = 0; Frame < 250; ++Frame)
	{
		FVigilInput Input;
		Input.Aim = Heading(P, B); Input.LockId = B.Id;
		if (S.Tick >= React)
		{
			const float Goal = (S.Tick < Arrives + 36 ? .8f : -.8f) * Port;
			Input.Mx = FMath::Clamp((Goal - P.X) * 2.4f, -Stick, Stick);
		}
		S.Input(P.Id, Input);
		S.Step();
		if (S.Tick == Arrives && P.X * Port <= .3f) return false;
		if (S.Tick == Arrives + 90 && P.X * Port >= -.3f) return false;
		if (P.Hp != P.MaxHp || P.Stamina != P.MaxStamina || B.X != 0 || B.Z != 0 || B.Yaw != 0) return false;
	}
	return B.Recovery == 96 && Sounder::Paired(B.Action) && B.Action != First;
}

static bool CheckSounder(FString& Error)
{
	const auto Fail = [&Error](const TCHAR* Why){ Error = FString(TEXT("Sounder: ")) + Why; return false; };
	FVigilSim S;
	S.Reset(619, TEXT("gilded"), TEXT("dusk"));
	S.Tick = 180; S.Phase = TEXT("wave"); S.Watch = 6; S.Wave = S.Waves = 2; S.Boss = true;
	FVigilBody& Pilot = S.AddHero(FVigilBuild(), TEXT("Gap"));
	FVigilBody& Wake = S.AddHero(FVigilBuild(), TEXT("Wake"));
	FVigilBody& Guard = S.AddHero(FVigilBuild(), TEXT("Guard"));
	FVigilBody& Dodge = S.AddHero(FVigilBuild(), TEXT("Dodge"));
	const auto Place = [](FVigilBody& P, float X, float Z)
	{
		P.X = P.PrevX = X; P.Z = P.PrevZ = Z; P.Yaw = UE_PI;
		P.Act(0, TEXT("locomotion")); P.Conditions = 0; P.Hp = P.MaxHp;
	};
	Place(Pilot, 1.4f, 5); Place(Wake, 0, 5); Place(Guard, -1, 5); Place(Dodge, 3, 5);
	FVigilBody& B = S.Spawn(TEXT("sounder"), 0, 0);
	B.Yaw = 0;
	const FMove* Port = ById(B, TEXT("sounder_port"));
	const FMove* Starboard = ById(B, TEXT("sounder_starboard"));
	const FMove* Scull = ById(B, TEXT("sounder_scull"));
	const FMove* Breaker = ById(B, TEXT("sounder_breaker"));
	if (!B.IsBoss() || !Port || !Starboard || !Scull || !Breaker) return Fail(TEXT("missing pilot or oars"));
	Start(S, B, *Port, Pilot);
	if (B.Windup != 75 || B.Active != 9 || B.Recovery != 6 || S.Warnings.Num() != 2 ||
		B.Enemy.AimLock != S.Tick || !Locked(B, S.Tick + 90)) return Fail(TEXT("pair timing or commitment"));
	for (int32 I = 0; I < 2; ++I)
	{
		const auto& W = S.Warnings[I];
		if (W.Red || W.Shape != TEXT("line") || W.Length != 14 || W.Z != .85f ||
			FMath::Abs(W.X - (I ? 3.35f : -1.95f)) > .0001f ||
			FMath::Abs(W.Width - (I ? 1.7f : 4.5f)) > .0001f) return Fail(TEXT("the gate and warning disagree"));
	}
	S.Tick += B.Windup;
	Step(S);
	if (S.Fields.Num() != 1 || Wake.Hp != Wake.MaxHp) return Fail(TEXT("wave arrived at range in one tick"));
	const FVigilField F = S.Fields[0];
	if (F.Start != S.Tick || F.Until != S.Tick + 84 || F.Kind != Port->Id || F.X != 0 ||
		F.Z != .85f || F.Tx != 0 || F.Tz != 14.85f || F.R != 4.2f) return Fail(TEXT("crest travel"));
	const auto* FirstSplash = S.Events.FindByPredicate([](const FVigilEvent& E)
		{ return E.Type == TEXT("impact") && E.Move == TEXT("sounder_port"); });
	if (!FirstSplash || FirstSplash->X != -2.6f || FMath::Abs(FirstSplash->Z - 1.31590272f) > .0001f)
		return Fail(TEXT("blade contact on raised side"));
	// Change phase with the original target off-axis. The reply still
	// points down the original bearing while the first crest passes the party.
	B.Hp = .49f * B.MaxHp;
	S.Tick += 15;
	Step(S);
	if (B.Phase != 2 || B.Action != Starboard->Id || B.Yaw != 0 || B.Recovery != 96 || S.Warnings.Num() != 2 ||
		FMath::Abs(S.Warnings[0].X - 1.95f) > .0001f) return Fail(TEXT("phase cut the pair short or re-aimed it"));
	S.Tick += 9;
	Guard.Act(S.Tick, TEXT("guard")); Guard.Combat.GuardStart = S.Tick;
	Dodge.Conditions = VigilCondition::Invulnerable;
	Step(S);
	if (Pilot.Hp != Pilot.MaxHp || Wake.Hp != Wake.MaxHp - 17 || Dodge.Hp != Dodge.MaxHp ||
		Guard.Hp != Guard.MaxHp || Guard.Stamina != Guard.MaxStamina || !S.Events.FindByPredicate([&Guard](const FVigilEvent& E)
			{ return E.Target == Guard.Id && E.Type == TEXT("hit") && E.Weight == TEXT("perfect"); }))
		return Fail(TEXT("four-fighter contact or parry at the moving front"));
	Dodge.Conditions = 0;
	++S.Tick;
	Step(S);
	if (Dodge.Hp != Dodge.MaxHp || Wake.Hp != Wake.MaxHp - 17) return Fail(TEXT("crest struck twice or caught a spent dodge"));
	// Sweep the hero's path as well as the wave. Test the far edge, both
	// clear shoulders, a fast crossing between ticks and longitudinal cover.
	Place(Pilot, 0, 14.84f);
	if (!Sounder::Crossed(S, Pilot, F, *Port, 0, 1, 83)) return Fail(TEXT("missing last tick"));
	Place(Pilot, 0, 5.6f); Pilot.PrevZ = 4.5f;
	if (!Sounder::Crossed(S, Pilot, F, *Port, 0, 1, 24)) return Fail(TEXT("crossing skipped between ticks"));
	Place(Pilot, 0, 5);
	FVigilField& Column = S.Fields.AddDefaulted_GetRef();
	Column.Kind = TEXT("column"); Column.X = 0; Column.Z = 3; Column.R = .6f; Column.Until = S.Tick + 600;
	if (Sounder::Crossed(S, Pilot, F, *Port, 0, 1, 24)) return Fail(TEXT("wake passed through cover"));
	S.Fields.Reset();
	S.Tick = B.ActionTick + B.Windup;
	Step(S);
	if (S.Tick != F.Start + 90 || S.Fields.Num() != 1 || S.Fields[0].Kind != Starboard->Id)
		return Fail(TEXT("missing second stroke"));
	VigilCombat::KnockDown(S, B, 132);
	if (S.Fields[0].Until != S.Tick + 84) return Fail(TEXT("stagger erased a traveling crest"));
	B.Hp = 0;
	Interrupt(S, B);
	if (S.Fields[0].Until > S.Tick) return Fail(TEXT("crest outlived pilot"));
	B.Hp = B.MaxHp; B.Stagger = 0; S.Fields.Reset();
	Place(Pilot, 0, 1.8f); Place(Wake, 2.6f, .18f); Place(Guard, -2.6f, .18f); Place(Dodge, 3.2f, .18f);
	Start(S, B, *Scull, Pilot);
	if (B.Windup != 63 || B.Active != 30 || S.Warnings.Num() != 2 ||
		FMath::Abs(S.Warnings[0].Yaw + 82.5f * Rad) > .0001f || S.Warnings[1].X != .825f)
		return Fail(TEXT("scull timing or oarlock"));
	S.Tick += B.Windup;
	for (int32 Age = 0; Age < B.Active; ++Age, ++S.Tick)
	{
		Act(S, B, Pilot, *Scull);
		if (Age < 16 && Wake.Hp < Wake.MaxHp) return Fail(TEXT("scull arrived before the blade"));
	}
	if (Pilot.Hp != Pilot.MaxHp || Dodge.Hp != Dodge.MaxHp || Wake.Hp != Wake.MaxHp - 18 ||
		Guard.Hp != Guard.MaxHp - 18) return Fail(TEXT("scull swing missed its mark or entered the bow"));
	Place(Pilot, 0, 1.6f); Place(Wake, 1.65f, 1.6f);
	Start(S, B, *Breaker, Pilot);
	if (B.Windup != 84 || S.Warnings.Num() != 1 || !S.Warnings[0].Red || S.Warnings[0].Width != 3.2f)
		return Fail(TEXT("breaker warning"));
	S.Tick += B.Windup;
	Act(S, B, Pilot, *Breaker);
	S.Tick += 4;
	Pilot.Act(S.Tick, TEXT("guard")); Pilot.Combat.GuardStart = S.Tick;
	Sounder::Wake(S, B);
	if (Pilot.Hp != Pilot.MaxHp - 25 || Wake.Hp != Wake.MaxHp) return Fail(TEXT("red breaker or safe edge"));
	for (const TCHAR* Hero : {TEXT("martim"), TEXT("toxotes"), TEXT("kandelaptes"), TEXT("varangian"),
		TEXT("spatharios"), TEXT("melodos"), TEXT("alchemist")})
		if (!CheckPassage(Hero, 1.5f, 1) || !CheckPassage(Hero, 13.9f, -1))
			return Fail(TEXT("cannot walk through both gates after a 600 ms reaction"));
	return true;
}
