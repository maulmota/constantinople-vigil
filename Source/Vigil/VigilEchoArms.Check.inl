// Mirror through the actual Watch XII spawn path, including a second
// Martim with his original spear. Weapon choice must stay per fighter.
static bool CheckEchoLoadouts()
{
	FVigilSim S;
	S.Reset(281, TEXT("gilded"), TEXT("dusk"));
	const FName Heroes[] = {TEXT("martim"), TEXT("toxotes"), TEXT("kandelaptes"), TEXT("martim")};
	const FName Arms[] = {TEXT("mattock"), TEXT("crossbow"), TEXT("codex"), NAME_None};
	const FName Openers[] = {TEXT("mattock_1"), TEXT("bolt_1"), TEXT("glyph_1"), TEXT("thrust_1")};
	for (int32 I = 0; I < 4; ++I)
	{
		FVigilBuild Build;
		Build.Hero = Heroes[I]; Build.WeaponSet = Arms[I]; Build.Gear = I + 12; Build.Tier = I + 1;
		S.AddHero(Build, TEXT("Bearer"));
	}
	S.Start(12, true);
	for (int32 T = 0; T < 180; ++T) S.Step();
	if (S.Bodies.Num() != 8) return false;
	int32 Seen = 0;
	for (const FVigilBody& B : S.Bodies)
	{
		if (B.Kind != TEXT("echo")) continue;
		for (int32 I = 0; I < 4; ++I)
		{
			const FVigilBody& P = S.Bodies[I];
			if (B.Enemy.Owner != P.Id) continue;
			if (B.EchoOf != Heroes[I] || B.Build.WeaponSet != Arms[I] || B.Gear != P.Gear || B.Tier != P.Tier ||
				Moves(B).IsEmpty() || Moves(B)[0].Id != Openers[I] || !Moves(B).Last().bRed) return false;
			Seen |= 1 << I;
		}
	}
	const auto Invalid = VigilMonsters::Reflection(TEXT("martim"), TEXT("codex"));
	return Seen == 15 && !Invalid.IsEmpty() && Invalid[0].Id == TEXT("thrust_1");
}

static bool CheckEchoArms(FString& Error)
{
	const auto Fail = [&Error](const TCHAR* Why){ Error = FString(TEXT("Echo arms: ")) + Why; return false; };
	if (!CheckEchoLoadouts()) return Fail(TEXT("wrong owner, grade or weapon at Watch XII"));
	FVigilSim S;
	S.Reset(418, TEXT("gilded"), TEXT("dusk"));
	S.Tick = 180; S.Phase = TEXT("wave"); S.Waves = S.Wave = 2; S.Boss = true;
	FVigilBody& P = S.AddHero(FVigilBuild(), TEXT("Witness"));
	FVigilBody& B = S.Spawn(TEXT("echo"), 0, 0);
	const auto Prepare = [&](FName Hero, FName Arms, float Range)
	{
		Interrupt(S, B);
		S.Events.Reset(); S.Shots.Reset(); S.Fields.Reset(); S.Warnings.Reset();
		P.Combat = {}; P.Conditions = 0; P.Hp = P.MaxHp; P.FrozenUntil = 0;
		P.X = P.PrevX = 0; P.Z = P.PrevZ = Range; P.Yaw = UE_PI; P.Act(S.Tick, TEXT("locomotion"));
		B.Enemy = {}; B.Combat = {}; B.Conditions = 0; B.Hp = B.MaxHp; B.Boons.Reset();
		B.Phase = 1; B.Vx = B.Vz = 0; B.FrozenUntil = 0;
		for (int32& Clock : B.Cooldowns) Clock = 0;
		B.X = B.PrevX = B.Z = B.PrevZ = B.Yaw = 0;
		B.EchoOf = B.Build.Hero = Hero; B.Build.WeaponSet = Arms; B.Enemy.Owner = P.Id;
		B.Act(S.Tick, TEXT("locomotion"));
	};
	Prepare(TEXT("martim"), TEXT("mattock"), 1.80f);
	const FMove* Cut = ById(B, TEXT("mattock_1"));
	const FMove* Back = ById(B, TEXT("mattock_2"));
	const FMove* Charge = ById(B, TEXT("shoulder_break"));
	if (!Cut || !Back || !Charge || Cut->Next != Back->Id || Cut->Travel != 1 || Back->Travel != -1 ||
		!EchoWeapon(Cut->Id) || EchoWeapon(Charge->Id) || ById(B, TEXT("shield_rush")))
		return Fail(TEXT("mattock chain or weapon beat"));
	Start(S, B, *Cut, P);
	if (S.Warnings.Num() != 1 || S.Warnings[0].Angle != 126 || FMath::Abs(S.Warnings[0].Radius - 2.15f) > .001f)
		return Fail(TEXT("mattock stride or warning"));
	for (int32 T = 0; T < B.Windup + B.Active - 1; ++T) { ++S.Tick; Act(S, B, P, *Cut); }
	if (FMath::Abs(B.Z - .4f) > .001f || P.Hp != P.MaxHp - 16) return Fail(TEXT("mattock contact"));
	Prepare(TEXT("martim"), TEXT("mattock"), 4.f);
	Start(S, B, *Charge, P);
	if (S.Warnings.Num() != 1 || S.Warnings[0].Length != 4.25f || S.Warnings[0].Width != 1.45f ||
		B.Windup != 57 || B.Active != 16 || B.Cooldowns[0] != S.Tick + 300) return Fail(TEXT("shoulder drive geometry or cooldown"));
	S.Tick += B.Windup;
	for (int32 Age = 0; Age < B.Active; ++Age, ++S.Tick) Act(S, B, P, *Charge);
	if (P.Hp != P.MaxHp - 21 || P.Action != TEXT("hit_heavy") || P.Combat.LaunchUntil || P.Y != 0 || B.Z > 3.501f)
		return Fail(TEXT("shoulder launched a fighter or missed"));
	// At the edge of a harvest, neither the mattock nor the shoulder
	// reaches. Closing the distance breaks the old repeated-ring loop.
	Prepare(TEXT("martim"), TEXT("mattock"), 4.75f);
	const FMove* Harvest = ById(B, TEXT("harvest"));
	if (!Harvest) return Fail(TEXT("missing harvest"));
	B.Enemy.Pattern = Moves(B).Num();
	Start(S, B, *Harvest, P);
	if (B.Cooldowns[2] != S.Tick + 600) return Fail(TEXT("harvest cooldown"));
	S.Tick += B.Duration(); Step(S);
	if (B.Action != TEXT("locomotion") || B.Z <= 0) return Fail(TEXT("mattock repeated an out-of-reach attack"));
	// Pursue each archer or reader into a clinch. In particular, they
	// should use the stock or book instead of firing through the player.
	const FName Heroes[] = {TEXT("martim"), TEXT("toxotes"), TEXT("kandelaptes")};
	const FName Arms[] = {TEXT("mattock"), TEXT("crossbow"), TEXT("codex")};
	const FName Checks[] = {TEXT("mattock_check"), TEXT("stock_strike"), TEXT("folio_check")};
	const float Arcs[] = {95.f, 115.f, 142.f};
	for (int32 I = 0; I < 3; ++I)
	{
		Prepare(Heroes[I], Arms[I], 1.1f);
		B.Enemy.Pattern = I == 0 ? 2 : 1;
		Step(S);
		if (B.Action != Checks[I] || S.Warnings.Num() != 1 || S.Warnings[0].Angle != Arcs[I] || S.Warnings[0].Red)
			return Fail(TEXT("end of the haft, stock or book did not warn at close range"));
		const FMove* Bash = ById(B, Checks[I]);
		if (!Bash || !EchoWeapon(Bash->Id)) return Fail(TEXT("missing close attack"));
		for (int32 T = 0; T < B.Windup + B.Active - 1; ++T) { ++S.Tick; Act(S, B, P, *Bash); }
		if (!S.Shots.IsEmpty() || P.Hp != P.MaxHp - Bash->Damage || P.Combat.PushZ <= 0 || P.Combat.LaunchUntil)
			return Fail(TEXT("close attack missed, fired or launched a player"));
	}
	for (const FName Move : {FName(TEXT("bolt_1")), FName(TEXT("pinning_roll")), FName(TEXT("glyph_1"))})
	{
		const bool bRoll = Move == TEXT("pinning_roll"), bScript = Move == TEXT("glyph_1");
		const float Offset = bScript ? -.085f : -.083f;
		Prepare(bScript ? TEXT("kandelaptes") : TEXT("toxotes"), bScript ? TEXT("codex") : TEXT("crossbow"), 10);
		const auto* Shot = ById(B, Move);
		if (!Shot || EchoWeapon(Move) == bRoll) return Fail(TEXT("missing missile or miscounted finisher"));
		B.Enemy.EchoBeat = 2; B.Boons.Add(TEXT("undertow"));
		Start(S, B, *Shot, P);
		for (int32 T = 0; T < B.Windup; ++T)
		{
			if (T) { ++S.Tick; VigilCombat::Status(S, B); Act(S, B, P, *Shot); }
			if (!S.Shots.IsEmpty() || S.Warnings.Num() != 1 ||
				FMath::Abs(S.Warnings[0].X - Offset) > .001f ||
				FMath::Abs(S.Warnings[0].Z + S.Warnings[0].Length - (bRoll ? 23.f : 19.f)) > .001f)
				return Fail(TEXT("bolt or glyph fired early or shifted the announced endpoint"));
			if (bRoll && ((B.Conditions & VigilCondition::Invulnerable) != 0) != (T < 17))
				return Fail(TEXT("rolling invulnerability duration"));
		}
		++S.Tick; Act(S, B, P, *Shot);
		if (S.Shots.Num() != 1 || FMath::Abs(B.Z - (bRoll ? 4.f : 0.f)) > .001f)
			return Fail(TEXT("roll displacement or missile count"));
		const auto& Projectile = S.Shots[0];
		if (Projectile.Friendly || Projectile.Kind != (bScript ? TEXT("glass_script") : TEXT("bolt")) ||
			Projectile.Combat.Move != Move || Projectile.Combat.bFinisher == bRoll ||
			Projectile.Combat.Speed != (bScript ? 18.f : 27.f) || Projectile.Combat.Seek != 0 ||
			FMath::Abs(Projectile.X - S.Warnings[0].X) > .001f ||
			FMath::Abs(Projectile.Z - B.Z - (bScript ? .62f : .9f)) > .001f ||
			FMath::Abs(Projectile.Y - (bScript ? 1.30f : 1.37f)) > .001f ||
			FMath::Abs(Projectile.Combat.Radius * 2 - S.Warnings[0].Width) > .001f)
			return Fail(TEXT("missile owner, size, muzzle, speed or release beat"));
		const int32 Reload = S.Tick + B.Active + B.Recovery / 2;
		int32 Cues = 0;
		while (S.Tick <= Reload + 1)
		{
			VigilCombat::Shots(S);
			++S.Tick; Act(S, B, P, *Shot);
		}
		for (const auto& E : S.Events)
			if (E.Type == TEXT("impact") && E.By == B.Id && E.Move == TEXT("windlass"))
			{
				if (E.Tick != Reload) return Fail(TEXT("early or late windlass"));
				++Cues;
			}
		if (Cues != (bScript ? 0 : 1) || (bRoll && P.Combat.Pinned <= S.Tick))
			return Fail(TEXT("reload cue count or hostile pin"));
		Prepare(bScript ? TEXT("kandelaptes") : TEXT("toxotes"), bScript ? TEXT("codex") : TEXT("crossbow"), 6);
		P.X = P.PrevX = 8.f;
		B.Yaw = FMath::Atan2(P.X, P.Z);
		Start(S, B, *Shot, P);
		for (int32 T = 0; T < B.Windup; ++T)
		{
			if (T) { ++S.Tick; Act(S, B, P, *Shot); }
			if (S.Warnings.Num() != 1 || FMath::Abs(S.Warnings[0].X - B.X - .6f * Offset) > .001f ||
				FMath::Abs(S.Warnings[0].Z - B.Z + .8f * Offset) > .001f) return Fail(TEXT("oblique shot warning left its rail"));
		}
		++S.Tick; Act(S, B, P, *Shot);
		if (S.Shots.Num() != 1 || FMath::Abs(.6f * (S.Shots[0].X - S.Warnings[0].X) -
			.8f * (S.Shots[0].Z - S.Warnings[0].Z)) > .001f) return Fail(TEXT("oblique shot left its warning"));
	}
	Prepare(TEXT("kandelaptes"), TEXT("codex"), 5);
	const auto* Page = ById(B, TEXT("illuminate"));
	if (!Page || EchoWeapon(Page->Id)) return Fail(TEXT("page treated as a weapon"));
	Start(S, B, *Page, P);
	Interrupt(S, B);
	if (!S.Fields.IsEmpty() || !S.Warnings.IsEmpty()) return Fail(TEXT("interrupted preparation left a page"));
	Start(S, B, *Page, P);
	if (S.Warnings.Num() != 1 || !S.Warnings[0].Red || S.Warnings[0].Lands != S.Tick + 96 ||
		S.Warnings[0].Radius != 2.4f || S.Warnings[0].Z != 5) return Fail(TEXT("page deadline or location"));
	P.X = 4;
	S.Tick += B.Windup - 1; Act(S, B, P, *Page);
	++S.Tick; Act(S, B, P, *Page);
	if (S.Fields.Num() != 1 || !S.Fields[0].Combat.bHostile || S.Fields[0].X != 0 || S.Fields[0].Z != 5 ||
		S.Fields[0].Until != S.Tick + 30 || S.Warnings[0].Lands != S.Fields[0].Until)
		return Fail(TEXT("page chased its target or changed its deadline"));
	B.Hp = .49f * B.MaxHp;
	PhaseChange(S, B, P);
	if (B.Phase != 2 || !S.Events.FindByPredicate([](const FVigilEvent& E){ return E.Type == TEXT("impact") && E.Move == TEXT("echo"); }) ||
		S.Events.FindByPredicate([](const FVigilEvent& E){ return E.Type == TEXT("impact") && E.Move == TEXT("illuminate"); }))
		return Fail(TEXT("phase change signalled an early ignition"));
	Interrupt(S, B);
	if (S.Warnings.Num() != 1) return Fail(TEXT("inscribed page lost its warning"));
	P.X = 0;
	S.Tick += 29; VigilCombat::Fields(S);
	if (P.Hp != P.MaxHp) return Fail(TEXT("early page"));
	++S.Tick; VigilCombat::Fields(S);
	if (P.Hp != P.MaxHp - 16 || !P.Combat.Burning || !S.Warnings.IsEmpty() ||
		!S.Events.FindByPredicate([](const FVigilEvent& E){ return E.Type == TEXT("impact") && E.Move == TEXT("illuminate")
			&& E.Element == TEXT("fire") && E.Material == TEXT("glass") && E.Radius == 2.4f; }))
		return Fail(TEXT("hostile page did not ignite on the advertised tick"));
	// A second caster plants on the shot axis. A roll must shorten
	// at the first body while the two warnings retain their owners.
	Prepare(TEXT("toxotes"), TEXT("crossbow"), 10);
	FVigilBody& Caster = S.Spawn(TEXT("echo"), 0, 2.2f);
	Caster.EchoOf = Caster.Build.Hero = TEXT("kandelaptes"); Caster.Build.WeaponSet = TEXT("codex"); Caster.Yaw = 0;
	const FMove* Glyph = ById(Caster, TEXT("glyph_1"));
	const FMove* Roll = ById(B, TEXT("pinning_roll"));
	if (!Glyph || !Roll) return Fail(TEXT("missing crossing attack"));
	Start(S, Caster, *Glyph, P);
	Start(S, B, *Roll, P);
	const float Stop = 2.2f - B.Radius - Caster.Radius - .02f;
	for (int32 T = 0; T < B.Windup; ++T)
	{
		if (T) { ++S.Tick; Act(S, B, P, *Roll); }
		Separate(S);
		const auto* W = S.Warnings.FindByPredicate([&B](const FVigilWarning& A){ return A.By == B.Id; });
		if (!W || FMath::Abs(W->Z - B.Z) > .001f || FMath::Abs(W->Z + W->Length - (Stop + 19.f)) > .001f ||
			FMath::Abs(Caster.Z - 2.2f) > .001f) return Fail(TEXT("roll displaced a casting ally or its warning"));
	}
	if (FMath::Abs(B.Z - Stop) > .001f) return Fail(TEXT("roll crossed another reflection"));
	Prepare(TEXT("kandelaptes"), TEXT("codex"), 8);
	Caster.X = 0; Caster.Z = .15f;
	Start(S, B, *Glyph, P);
	Start(S, Caster, *Glyph, P);
	Separate(S);
	if (Distance(B, Caster) < B.Radius + Caster.Radius || S.Warnings.Num() != 2)
		return Fail(TEXT("casting bodies did not separate"));
	for (const FVigilWarning& W : S.Warnings)
	{
		const auto* Reader = S.Find(W.By);
		if (!Reader || FMath::Abs(W.X - Reader->X + .085f) > .001f || FMath::Abs(W.Z - Reader->Z) > .001f)
			return Fail(TEXT("separation moved a caster off its firing line"));
	}
	return true;
}
