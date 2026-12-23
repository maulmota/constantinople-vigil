// The controls below exercise actual simulation order, including the final
// separation pass, in addition to the geometry shared with the renderer.
static bool CheckHourNoon(int32 Case, FString& Error)
{
	const auto Fail = [&Error](const TCHAR* Why){ Error = FString(TEXT("Noon: ")) + Why; return false; };
	FVigilSim S;
	S.Reset(716, TEXT("gilded"), TEXT("dusk"));
	S.Hour = true;
	S.AddHero(FVigilBuild(), TEXT("First"));
	S.AddHero(FVigilBuild(), TEXT("Second"));
	S.Start(9, true);
	for (int32 T = 0; T < 180; ++T) S.Step();
	if (S.Bodies.Num() != 3 || S.Bodies[2].Kind != TEXT("horologist")) return Fail(TEXT("wrong Watch IX replacement"));
	FVigilBody& A = S.Bodies[0];
	FVigilBody& P = S.Bodies[1];
	FVigilBody& B = S.Bodies[2];
	B.X = B.PrevX = B.Yaw = 0; B.Z = B.PrevZ = -3;
	A.X = A.PrevX = -.9f; P.X = P.PrevX = .8f;
	A.Z = A.PrevZ = P.Z = P.PrevZ = 3;
	if (!Hour::Begin(S, B, A, TEXT("hour_noon")) || S.Warnings.Num() != 2)
		return Fail(TEXT("two clear fighters need two invitations"));
	for (const auto& W : S.Warnings)
		if (!W.Red || W.Shape != TEXT("ring") || W.Radius != 2.65f || W.Lands != S.Tick + 168 ||
			W.AimLockTick != S.Tick + 48) return Fail(TEXT("wrong dial clock or footprint"));
	// Put the first fighter in shade at the exact centre of a second lit
	// dial. The second fighter, two metres farther over, is exposed.
	S.Warnings[0].Yaw = .5f * UE_PI;
	S.Warnings[1].Yaw = -.5f * UE_PI;
	A.X = A.PrevX = .8f; P.X = P.PrevX = 2.8f;
	int32 Ticks = 0, Jams = 0, Flashes = 0;
	const int32 BeginTick = S.Tick;
	for (int32 Age = 1; Age <= 168; ++Age)
	{
		S.Events.Reset();
		FVigilInput Input;
		Input.Seq = S.Tick + 1;
		Input.Aim = .02f * Age;
		if (Case == 0 && Age >= 120) Input.Buttons = VigilButton::Guard;
		if (Case == 0 && Age >= 138) Input.Mz = .03571429f;
		if (Case == 1 && Age == 151) Input.Mx = 1.f;
		if (Case == 2 && Age == 151) A.Combat.PushZ = .2f;
		if (Case == 3 && Age == 151) VigilCombat::KnockDown(S, B, 100);
		if (Case == 4 && Age == 80) { P.Hp = 0; P.Out = true; }
		S.Input(A.Id, Input);
		S.Step();
		if (S.Tick != BeginTick + Age) return Fail(TEXT("simulation clock stalled"));
		if (Age < 48 && B.Variant) return Fail(TEXT("latched while moving the dial"));
		if (Age == 77 && VigilHour::Progress(B.Variant, 0) != 15) return Fail(TEXT("thirty-tick latch"));
		if (Age == 151 && Case >= 1 && Case <= 3 && VigilHour::Progress(B.Variant, 0))
			return Fail(TEXT("movement, shove or interruption retained the latch"));
		if (Age < 168 && (Case != 3 || Age < 151) && S.Warnings.Num() != 2)
			return Fail(TEXT("a dial moved or vanished during the count"));
		for (const auto& E : S.Events)
		{
			if (E.By != B.Id) continue;
			if (E.Type == TEXT("hourBroken"))
			{
				if (E.Target != A.Id || Age != 168 || E.Move != TEXT("hour_noon") || FMath::Abs(E.Y - 1.42f) > .001f)
					return Fail(TEXT("wrong witness or escaping tooth"));
				++Jams;
			}
			if (E.Move != TEXT("hour_noon") || E.Type != TEXT("impact")) continue;
			if (E.Material == TEXT("glass")) { ++Flashes; continue; }
			if (Age != 48 + 40 * Ticks || E.Amount != 3 - Ticks) return Fail(TEXT("wrong countdown cue"));
			++Ticks;
		}
	}
	const bool bJam = Case == 0 || Case == 4;
	const bool bHit = Case == 1 || Case == 2;
	if (Ticks != 3 || Jams != int32(bJam) || Flashes != int32(bHit) || B.Variant || !S.Warnings.IsEmpty())
		return Fail(TEXT("extra click, flash, jam or warning"));
	if (A.Hp != A.MaxHp || (P.Live() && P.Hp != P.MaxHp - (bHit ? 26.f : 0.f)))
		return Fail(TEXT("shade did not override a lit overlap or protect the party"));
	if (bJam && (B.Action != TEXT("staggered") || B.Duration() != 180))
		return Fail(TEXT("earned stagger duration"));
	return true;
}

static bool CheckHour(FString& Error)
{
	const auto Fail = [&Error](const TCHAR* Why){ Error = FString(TEXT("Hour: ")) + Why; return false; };
	for (int32 Case = 0; Case <= 4; ++Case) if (!CheckHourNoon(Case, Error)) return false;
	if (!VigilHour::Shadow(0, 1.7f, 0) || !VigilHour::Lit(0, 0, 0) || VigilHour::Lit(0, 3, 0) ||
		VigilHour::Stars(48) != 3 || VigilHour::Stars(88) != 2 || VigilHour::Stars(128) != 1 ||
		VigilHour::Stars(168) || VigilHour::Progress(0xF780, 3) != 15) return Fail(TEXT("dial shape or countdown"));
	for (int32 Phase = 1; Phase <= 2; ++Phase)
	{
		const float Lead = VigilHour::Bearing(1.f, Phase, 0) - 1.f;
		if (FMath::Abs(Lead - (Phase == 1 ? -1 : 1) * VigilHour::Tooth) > .0001f ||
			VigilHour::Bearing(1.f, Phase, 48) != 1.f) return Fail(TEXT("wrong direction of rotation"));
	}
	FVigilSim S;
	S.Reset(411, TEXT("gilded"), TEXT("dusk")); S.Hour = true;
	S.AddHero(FVigilBuild(), TEXT("Observer"));
	S.Start(9, true);
	for (int32 Tick = 0; Tick < 180; ++Tick) S.Step();
	if (S.Bodies.Num() != 2) return Fail(TEXT("missing keeper"));
	auto& P = S.Bodies[0];
	auto& B = S.Bodies[1];
	B.X = B.Z = B.Yaw = B.PrevX = B.PrevZ = 0;
	P.X = P.PrevX = 0; P.Z = P.PrevZ = 2.45f;
	B.Hp = B.MaxHp * .49f; B.Act(S.Tick, TEXT("locomotion"));
	S.Step();
	if (B.Action != TEXT("hour_eclipse") || B.Duration() != 120 || B.Phase != 2) return Fail(TEXT("eclipse phase"));
	const int32 Eclipse = B.ActionTick;
	int32 Eclipses = 0;
	for (int32 Tick = 1; Tick < 120; ++Tick)
	{
		S.Events.Reset(); S.Step();
		for (const auto& E : S.Events)
		{
			if (E.By != B.Id || E.Move != TEXT("hour_eclipse")) continue;
			if (E.Type != TEXT("impact") || E.Tick != Eclipse + 60) return Fail(TEXT("false eclipse attack"));
			++Eclipses;
		}
	}
	if (P.Hp != P.MaxHp || Eclipses != 1 || !S.Warnings.IsEmpty()) return Fail(TEXT("eclipse did damage"));
	B.Yaw = 0;
	if (!Hour::Begin(S, B, P, TEXT("hour_sweep")) || B.Windup != 72 || B.Active != 28 || B.Recovery != 6)
		return Fail(TEXT("missing paired sweep"));
	const int32 StartTick = S.Tick;
	int32 Contacts = 0, Stops = 0;
	for (int32 Age = 1; Age <= 193; ++Age)
	{
		S.Events.Reset(); S.Step();
		if (Age == 106 && (B.Action != TEXT("hour_return") || B.ActionTick != StartTick + Age ||
			B.Windup != 60 || B.Active != 28 || B.Recovery != 90)) return Fail(TEXT("missing second windup"));
		for (const auto& E : S.Events)
		{
			if (E.By != B.Id) continue;
			if (E.Type == TEXT("hit") && E.Target == P.Id) ++Contacts;
			if (E.Type == TEXT("impact") && Hour::Sweep(E.Move))
			{
				const float Angle = (Stops == 0 ? 78.f : -78.f) * Rad;
				if (Age != (Stops == 0 ? 99 : 193) || FMath::Abs(E.X - 3.5f * FMath::Sin(Angle)) > .001f ||
					FMath::Abs(E.Z - 3.5f * FMath::Cos(Angle)) > .001f || E.Y != 1.04f)
					return Fail(TEXT("stop sound detached from point"));
				++Stops;
			}
		}
	}
	if (Contacts != 2 || Stops != 2 || P.Hp != P.MaxHp - 40) return Fail(TEXT("blade skipped or repeated a fighter"));
	B.X = 0; B.Z = 20;
	if (Hour::Room(S, B, 0, false) || Hour::Room(S, B, 0, true) || !Hour::Room(S, B, UE_PI, false))
		return Fail(TEXT("gnomon ignored wall clearance"));
	return true;
}
