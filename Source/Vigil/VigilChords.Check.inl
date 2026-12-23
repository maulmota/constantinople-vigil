// Gameplay fixtures run through the same contact, shot and field handlers as
// a night. A range keeps targets still so frame and distance bounds are exact.
static bool CheckChords(FString& Error)
{
	const auto Fail=[&Error](const TCHAR* What, const TCHAR* Kit=TEXT("all"))
	{
		Error=FString::Printf(TEXT("Water / Glass (%s): %s"),Kit,What);
		return false;
	};
	const auto Water=[](FVigilBody& P)
	{
		P.Boons.Add(TEXT("undertow")); P.Boons.Add(TEXT("river_step")); P.Boons.Add(TEXT("cool_blood"));
	};
	const auto Glass=[](FVigilBody& P)
	{
		P.Boons.Add(TEXT("cut_glass")); P.Boons.Add(TEXT("starfall")); P.Boons.Add(TEXT("clear_pane"));
	};
	for (const TCHAR* Kind : {TEXT("martim"),TEXT("toxotes"),TEXT("kandelaptes"),TEXT("varangian"),
		TEXT("spatharios"),TEXT("melodos"),TEXT("alchemist")})
	{
		const auto& Third=Weapon(Kind).Light[2];
		FRange R(Kind,Third.Projectile.IsNone() ? 1.35f : 4.f);
		auto& P=R.Hero(); auto& B=R.Foe();
		Water(P);
		for (int32 Beat=1; Beat<=2; ++Beat)
		{
			R.Send(Button::Light,0,0,B.Id);
			for (int32 I=0; I<70 && P.Action!=TEXT("locomotion"); ++I) R.AdvanceTicks(1);
			if (P.Combo!=Beat || R.Count(TEXT("impact"),TEXT("undertow")) ||
				!R.Count(TEXT("hit"),Weapon(Kind).Light[Beat-1].Id))
				return Fail(TEXT("ordinary light chain before Undertow"),Kind);
		}
		Glass(P);
		P.Build.CritChance=1;
		R.Send(Button::Light,0,0,B.Id);
		for (int32 I=0; I<60 && R.S.Fields.IsEmpty(); ++I) R.AdvanceTicks(1);
		if (!R.Count(TEXT("hit"),Third.Id) || R.Count(TEXT("impact"),TEXT("undertow"))!=1 ||
			R.S.Fields.Num()!=1 || R.Count(TEXT("loose"),TEXT("starfall"))!=2)
			return Fail(TEXT("third light, one Undertow and one two-shard volley"),Kind);
		const auto F=R.S.Fields[0];
		if (F.Kind!=TEXT("water_echo") || F.By!=P.Id || F.Combat.bHostile || F.Start!=R.S.Tick ||
			F.Until!=F.Start+30 || F.R!=2.2f) return Fail(TEXT("reflection windup"),Kind);
		R.AdvanceTicks(29);
		if (R.Count(TEXT("impact"),TEXT("water_echo")) || R.Count(TEXT("hit"),TEXT("water_echo")))
			return Fail(TEXT("early reflection"),Kind);
		R.AdvanceTicks(1);
		const auto* H=R.Event(TEXT("hit"),TEXT("water_echo"));
		if (!H || H->By!=P.Id || H->Target!=B.Id || H->Tick!=F.Until || H->Crit || H->Damage!=12 ||
			R.Count(TEXT("impact"),TEXT("water_echo"))!=1 || !R.S.Fields.IsEmpty())
			return Fail(TEXT("one delayed uncritical hit at tick thirty"),Kind);
		R.AdvanceTicks(30);
		if (!R.S.Shots.IsEmpty() || R.Count(TEXT("impact"),TEXT("undertow"))!=1 ||
			R.Count(TEXT("loose"),TEXT("starfall"))!=2 || R.Count(TEXT("land"),TEXT("starfall"))!=2)
			return Fail(TEXT("fan and splash never multiply the volley"),Kind);

		for (const int32 Age : {9,10})
		{
			FRange D(Kind,7); auto& A=D.Hero();
			D.S.Online=Age==9;
			Water(A); Glass(A);
			A.Combat.Soaked=D.S.Tick+2;
			D.Send(Button::Dodge,0,1);
			D.AdvanceTicks(Age);
			for (int32 I=0; I<2; ++I) Hit(D.S,D.Foe(),A,TEXT("strike"),20,0,UE_PI);
			if (D.Count(TEXT("loose"),TEXT("clear_pane"))!=(Age==9 ? 3 : 0) || A.Hp!=A.MaxHp)
				return Fail(TEXT("last safe dodge edge and first late tick"),Kind);
			D.AdvanceTicks(29-Age);
			if (D.Count(TEXT("dodge"),TEXT("river_step"))!=1 || FMath::Abs(A.Z-4.75f)>.002f ||
				(A.Conditions&Condition::Invulnerable)) return Fail(TEXT("wet roll distance and immunity"),Kind);
		}
	}
	FImpact Light{TEXT("thrust_1"),10,0,0};
	Light.bWeapon=true;
	FImpact Third=Light;
	Third.Move=TEXT("sweep_3"); Third.bFinisher=true; Third.Travel=1;
	{
		FRange R(TEXT("martim"),3);
		auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		P.Boons.Add(TEXT("undertow")); P.Boons.Add(TEXT("cool_blood")); P.Stamina=10;
		Connect(S,P,B,Third);
		if (B.Combat.Soaked!=S.Tick+360 || B.Combat.PushZ>=0 || FMath::Abs(B.Combat.PushX)>.001f ||
			!S.Fields.IsEmpty() || P.Stamina!=10) return Fail(TEXT("partial set pulls towards owner and wets a dry foe"));
		Connect(S,P,B,Light); Connect(S,P,B,Light);
		S.Tick+=119; Connect(S,P,B,Light);
		if (P.Stamina!=18 || R.Count(TEXT("impact"),TEXT("cool_blood"))!=1) return Fail(TEXT("one refund per two seconds"));
		++S.Tick; P.Stamina=P.MaxStamina-2; Connect(S,P,B,Light);
		if (P.Stamina!=P.MaxStamina || R.Count(TEXT("impact"),TEXT("cool_blood"))!=2)
			return Fail(TEXT("refund respects cap at tick 120"));
		S.Tick+=120; Connect(S,P,B,Light);
		if (R.Count(TEXT("impact"),TEXT("cool_blood"))!=2) return Fail(TEXT("no false refund at full stamina"));
		float Amount=0;
		for (const auto& E : S.Events) if (E.Move==TEXT("cool_blood")) Amount+=E.Amount;
		if (Amount!=10) return Fail(TEXT("cue reports actual stamina received"));
	}
	{
		FRange R;
		auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		P.Boons.Add(TEXT("cut_glass")); P.Build.CritChance=.06f;
		int32 InBand=0;
		for (int32 Seed=1; Seed<160; ++Seed)
		{
			S.Rng.Initialize(Seed); const float Roll=S.Random(); S.Rng.Initialize(Seed);
			Connect(S,P,B,Light);
			if (S.Events.Last().Crit!=(Roll<.14f)) return Fail(TEXT("Cut Glass adds eight percentage points"));
			if (Roll>=.06f && Roll<.14f)
			{
				++InBand; S.Rng.Initialize(Seed);
				Hit(S,P,B,TEXT("peal"),1,0,0);
				if (S.Events.Last().Crit) return Fail(TEXT("Cut Glass stays on weapons only"));
			}
		}
		if (!InBand) return Fail(TEXT("critical interval sampled"));
	}
	{
		FRange R(TEXT("martim"),3);
		auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		S.Online=true;
		auto& Ally=R.AddHero(TEXT("melodos"),1,1);
		Glass(P); Glass(Ally);
		auto& Wounded=R.Target(4,0); Wounded.Hp=1000;
		auto& Hidden=R.Target(-4,0); Hidden.Hp=1;
		auto& Far=R.Target(0,11); Far.Hp=1;
		Zone(S,P,TEXT("column"),-2,0,.5f,120);
		Wounded.Combat.bFirstCrit=true; Wounded.Combat.Marked=S.Tick+60;
		P.Build.CritChance=1; P.Boons.Add(TEXT("lit_edge")); P.Boons.Add(TEXT("gilders_hand"));
		R.Send(Button::Guard);
		Hit(S,B,P,TEXT("slash"),21,0,UE_PI);
		Hit(S,B,P,TEXT("slash"),21,0,UE_PI);
		if (S.Shots.Num()!=3 || P.Combat.PaneReady!=S.Tick+120) return Fail(TEXT("one volley per perfect guard"));
		for (const auto& M : S.Shots)
			if (M.By!=P.Id || M.Combat.Target!=Wounded.Id || M.Combat.Seek<=0 || M.Combat.bWeapon)
				return Fail(TEXT("seek lowest visible health fraction within ten metres"));
		const float Charge=P.Fervour;
		R.AdvanceTicks(42);
		if (R.Count(TEXT("hit"),TEXT("clear_pane"))!=3 || !Wounded.Combat.bFirstCrit || P.Fervour!=Charge ||
			!S.Shots.IsEmpty() || Ally.Hp!=Ally.MaxHp || Hidden.Hp!=1 || Far.Hp!=1)
			return Fail(TEXT("guard shards do not spend marks, charge or hit friends"));
		for (const auto& E : S.Events)
			if (E.Move==TEXT("clear_pane") && E.Type==TEXT("hit") && (E.Crit || E.Target!=Wounded.Id))
				return Fail(TEXT("guard shards cannot crit or ignore target"));
		Ally.Build.CritChance=1;
		Connect(S,P,B,Light); Connect(S,P,B,Light); Connect(S,Ally,B,Light);
		if (R.Count(TEXT("loose"),TEXT("starfall"))!=4) return Fail(TEXT("independent party cooldowns"));
		S.Tick+=59; Connect(S,P,B,Light);
		if (R.Count(TEXT("loose"),TEXT("starfall"))!=4) return Fail(TEXT("no early Starfall"));
		++S.Tick; Connect(S,P,B,Light);
		if (R.Count(TEXT("loose"),TEXT("starfall"))!=6) return Fail(TEXT("Starfall available at one second"));
	}
	{
		FRange R(TEXT("martim"),2);
		auto& S=R.S; auto& P=R.Hero();
		S.Online=true; Water(P);
		auto& Friend=R.AddHero(TEXT("alchemist"),1,2);
		R.AddHero(TEXT("toxotes"),-1,2); R.AddHero(TEXT("melodos"),1,1);
		auto& Hidden=R.Target(0,3);
		Zone(S,P,TEXT("column"),0,2.5f,.25f,120);
		for (int32 I=0; I<16; ++I) R.Target(I%2 ? 1.35f : -1.35f,1.6f+.05f*I);
		Connect(S,P,R.Foe(),Third);
		const auto F=S.Fields.Last();
		R.Foe().Z=R.Foe().PrevZ=9; R.Foe().Combat.PushZ=0;
		S.Tick=F.Until; Fields(S); Fields(S);
		if (R.Count(TEXT("hit"),TEXT("water_echo"))!=4 || R.Count(TEXT("impact"),TEXT("water_echo"))!=1 ||
			Friend.Hp!=Friend.MaxHp || Hidden.Hp!=Hidden.MaxHp || R.Foe().Hp!=R.Foe().MaxHp-10)
			return Fail(TEXT("fixed centre, cover, friendly fire and four-target cap in a 22-body crowd"));
	}
	{
		FRange R;
		auto& S=R.S; auto& P=R.Hero();
		Water(P); Glass(P);
		auto& Boss=R.Target(0,4,TEXT("chain_warden"));
		Connect(S,P,Boss,Third);
		if (!Boss.Combat.Soaked || Boss.Combat.PushZ!=0 || Boss.Combat.PushX!=0)
			return Fail(TEXT("boss receives status without displacement"));
		P.Combat.CoolBloodReady=P.Combat.PaneReady=P.Combat.StarfallReady=S.Tick+100;
		P.Combat.bRiverStep=true;
		ResetWatch(S,P);
		if (P.Combat.CoolBloodReady || P.Combat.PaneReady || P.Combat.StarfallReady || P.Combat.bRiverStep)
			return Fail(TEXT("no stale cooldowns or roll state on a new Watch"));
	}
	return true;
}
