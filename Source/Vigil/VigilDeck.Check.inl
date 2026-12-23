// Existing cards across all three weapon families. Exercise real input,
// contact, status ticks and field placement on both sides of each boundary.
static bool CheckDeck(FString& Error)
{
	const auto Fail=[&Error](const TCHAR* Test)
	{
		Error=FString::Printf(TEXT("Deck failed at %s"),Test);
		return false;
	};
	struct FKitRow { FName Kind, Set; bool Aim; float Distance; };
	const FKitRow Kits[]={
		{TEXT("martim"),NAME_None,false,1.7f}, {TEXT("martim"),TEXT("mattock"),false,1.7f},
		{TEXT("toxotes"),NAME_None,true,5}, {TEXT("toxotes"),TEXT("crossbow"),true,5},
		{TEXT("kandelaptes"),NAME_None,false,5}, {TEXT("kandelaptes"),TEXT("codex"),false,5},
		{TEXT("varangian"),NAME_None,false,1.7f}, {TEXT("spatharios"),NAME_None,false,1.7f},
		{TEXT("melodos"),NAME_None,false,1.7f}, {TEXT("alchemist"),NAME_None,true,5}
	};
	for (const auto& KitRow : Kits)
	{
		for (const int32 Age : {9,10})
		{
			FRange R(KitRow.Kind,8);
			auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
			S.Online=Age==9;
			P.Build.WeaponSet=KitRow.Set;
			P.Boons={TEXT("gold_answer"),TEXT("river_step")};
			P.Fervour=0;
			auto& Other=R.Target(1,7);
			R.Send(Button::Dodge,0,1);
			R.AdvanceTicks(Age);
			Hit(S,B,P,TEXT("undertow_echo"),20,0,UE_PI);
			if (B.Combat.Gilded) return Fail(TEXT("secondary hits cannot trigger Gold Answer"));
			Hit(S,B,P,TEXT("overhead"),20,0,UE_PI);
			Hit(S,Other,P,TEXT("overhead"),20,0,UE_PI);
			const bool Gild=KitRow.Aim && Age==9;
			const bool Bow=KitRow.Kind==TEXT("toxotes") && Age==9;
			if ((B.Combat.Gilded!=0)!=Gild || Other.Combat.Gilded || P.Hp!=P.MaxHp ||
				P.Combat.bNextCrit!=Bow || P.Fervour!=(Bow ? 14.f : 0.f) ||
				R.Count(TEXT("perfectDodge"))!=(Gild ? 1 : 0))
				return Fail(TEXT("first direct dodge contact, timing and bow-only critical"));
			P.Combat.Soaked=S.Tick+60; // Entering water during a roll does not change its length.
			R.AdvanceTicks(29-Age);
			const auto* E=R.Event(TEXT("dodge"),TEXT("river_step"));
			if (!E || E->Power!=.5f || FMath::Abs(P.Z-4.275f)>.002f || (P.Conditions&Condition::Invulnerable))
				return Fail(TEXT("half River Step on dry take-off"));
		}
		{
			FRange R(KitRow.Kind,8);
			auto& P=R.Hero();
			P.Build.WeaponSet=KitRow.Set;
			P.Boons.Add(TEXT("river_step"));
			P.Combat.Soaked=R.S.Tick+2;
			R.Send(Button::Dodge,0,1);
			R.AdvanceTicks(29);
			const auto* E=R.Event(TEXT("dodge"),TEXT("river_step"));
			if (!E || E->Power!=1 || FMath::Abs(P.Z-4.75f)>.002f)
				return Fail(TEXT("full River Step even when the water expires mid-roll"));
		}
		if (!KitRow.Aim)
		{
			FRange R(KitRow.Kind);
			auto& P=R.Hero();
			P.Build.WeaponSet=KitRow.Set;
			P.Boons.Add(TEXT("gold_answer"));
			R.Send(Button::Guard);
			Hit(R.S,R.Foe(),P,TEXT("overhead"),20,0,UE_PI);
			if (!R.Foe().Combat.Gilded) return Fail(TEXT("perfect guard still gilds"));
		}
		for (const bool Full : {false,true}) for (const bool Lit : {false,true})
		{
			FRange R(KitRow.Kind,KitRow.Distance);
			auto& P=R.Hero(); auto& B=R.Foe();
			P.Build.WeaponSet=KitRow.Set;
			if (Lit) P.Boons.Add(TEXT("lit_edge"));
			R.Send(Button::HeavyHold,0,0,B.Id);
			if (Full) R.AdvanceTicks(54);
			R.Send(0,0,0,B.Id);
			const auto Heavy=Weapon(P.Kind,P.Build.WeaponSet).Heavy.Id;
			for (int32 T=0; T<100 && !R.Event(TEXT("hit"),Heavy); ++T) R.AdvanceTicks(1);
			const bool Fire=P.Kind==TEXT("alchemist") || (P.Kind==TEXT("kandelaptes") && (Full || KitRow.Set.IsNone()));
			const int32 Life=Fire || Lit ? R.S.Tick+240+(Fire && Lit ? 120 : 0) : 0;
			if (!R.Event(TEXT("hit"),Heavy)) return Fail(TEXT("heavy must connect before measuring Lit Edge"));
			if (B.Combat.Burning!=Life) return Fail(TEXT("Lit Edge on the actual heavy attack"));
		}
	}
	for (const bool Wet : {true,false})
	{
		FRange R(TEXT("kandelaptes"),5);
		auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		auto& Other=R.AddHero(TEXT("alchemist"),5,0);
		P.Build.WeaponSet=TEXT("codex");
		P.Boons.Add(TEXT("lit_edge"));
		P.Build.Talents={TEXT("kindle_all"),TEXT("slow_burn")};
		Other.Build.Talents.Add(TEXT("smoulder"));
		Apply(S,B,Wet ? TEXT("soaked") : TEXT("burning"),Other.Id);
		R.Send(Button::HeavyHold); R.Send();
		for (int32 T=0; T<90 && !R.Count(TEXT("hit"),TEXT("palimpsest")); ++T) R.AdvanceTicks(1);
		if (!R.Count(TEXT("hit"),TEXT("palimpsest"))) return Fail(TEXT("talented codex contact"));
		if (Wet)
		{
			if (B.Combat.Burning || B.Combat.Soaked || R.Count(TEXT("impact"),TEXT("steam"))!=1)
				return Fail(TEXT("an incendiary heavy cannot burn and steam on the same contact"));
		}
		else
		{
			const int32 Until=S.Tick+312+120;
			if (B.Combat.Burning!=Until || B.Combat.Source!=P.Id) return Fail(TEXT("duration talent and Lit Edge stack once"));
			++S.Tick;
			Apply(S,B,TEXT("burning"),Other.Id);
			if (B.Combat.Burning!=Until || B.Combat.Source!=P.Id) return Fail(TEXT("a shorter flame cannot steal a longer burn"));
		}
	}
	for (const bool Hot : {false,true})
	{
		FRange R;
		auto& S=R.S; auto& A=R.Hero(); auto& B=R.Foe();
		auto& Caster=R.AddHero(TEXT("kandelaptes"),3,0);
		auto& Ally=R.AddHero(TEXT("melodos"),-3,0);
		auto& Down=R.AddHero(TEXT("toxotes"),-6,0);
		auto& Nearby=R.Target(1,B.Z);
		auto& Echo=R.Target(7,7,TEXT("echo"));
		S.State=Hot ? TEXT("burning") : TEXT("gilded");
		S.Online=true;
		A.Boons={TEXT("gold_answer"),TEXT("last_leaf"),TEXT("gilders_hand")};
		Caster.Boons=A.Boons;
		Down.Hp=0; Down.DownUntil=S.Tick+300;
		Shatter(S,B,A);
		if (S.GoldenHourReady || R.Count(TEXT("heal")) || GoldenHour(S,true))
			return Fail(TEXT("no healing clock spent on a full party or a downed fighter"));
		A.Hp=Caster.Hp=Ally.Hp=50;
		Echo.Hp-=20;
		const int32 First=S.Tick;
		const float HealEach=Hot ? 6.f : 8.f;
		FImpact Heavy{TEXT("heavy"),10,0,0};
		Heavy.bWeapon=Heavy.bHeavy=true;
		const auto Strike=[&](FVigilBody& P)
		{
			Apply(S,B,TEXT("gilded"),P.Id);
			Connect(S,P,B,Heavy);
		};
		Strike(A); Strike(Caster);
		if (R.Count(TEXT("heal"))!=3 || A.Hp!=50+HealEach || Ally.Hp!=A.Hp || Caster.Hp!=A.Hp ||
			Down.Hp || Nearby.Hp!=Nearby.MaxHp-120 || S.GoldenHourReady!=First+180 ||
			!GoldenHour(S,true) || GoldenHour(S,true))
			return Fail(TEXT("simultaneous shatters deal separate damage and one party heal per side"));
		ResetWatch(S,A); ResetWatch(S,Caster); ++S.Watch; S.Tick=First+179;
		Strike(Caster);
		if (R.Count(TEXT("heal"))!=3 || GoldenHour(S,true)) return Fail(TEXT("a new Watch cannot reset the party healing clock"));
		++S.Tick; Strike(A);
		if (R.Count(TEXT("heal"))!=6 || Ally.Hp!=50+2*HealEach || !GoldenHour(S,true))
			return Fail(TEXT("both sides become eligible at three seconds"));
		S.Reset(41,TEXT("gilded"),TEXT("dusk"));
		if (S.GoldenHourReady || S.EchoGoldenHourReady) return Fail(TEXT("fresh night clears both side clocks"));
	}
	{
		FRange R(TEXT("alchemist"),4);
		auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		auto& Other=R.AddHero(TEXT("alchemist"),5,0);
		auto& Nearby=R.Target(1,4);
		P.Build.Talents.Add(TEXT("vapour"));
		Other.Build.Talents.Add(TEXT("vapour"));
		for (auto* Target : {&B,&Nearby}) Apply(S,*Target,TEXT("soaked"));
		Apply(S,B,TEXT("burning"),P.Id);
		Apply(S,B,TEXT("burning"),Other.Id);
		++S.Tick;
		Apply(S,B,TEXT("soaked"));
		Apply(S,B,TEXT("burning"),Other.Id);
		Apply(S,Nearby,TEXT("burning"),Other.Id);
		S.Tick+=238;
		Apply(S,B,TEXT("burning"),P.Id);
		if (B.Combat.Burning || !B.Combat.Soaked || R.Count(TEXT("impact"),TEXT("steam"))!=2 ||
			P.Fervour!=4 || Other.Fervour!=4 || B.Stagger!=20) return Fail(TEXT("steam clock belongs to the victim, including stagger and Vapour"));
		++S.Tick;
		Apply(S,B,TEXT("burning"),Other.Id);
		if (R.Count(TEXT("impact"),TEXT("steam"))!=3 || B.Combat.Burning || B.Combat.Soaked || Other.Fervour!=8)
			return Fail(TEXT("steam releases at exactly four seconds"));
		++S.Tick;
		Apply(S,B,TEXT("burning"),P.Id);
		if (!B.Combat.Burning) return Fail(TEXT("dry ignition remains available after steam"));
	}
	for (const bool Reverse : {false,true}) for (const bool Tie : {false,true})
	{
		FRange R(TEXT("kandelaptes"),5);
		auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		auto& Other=R.AddHero(TEXT("kandelaptes"),5,0);
		auto& Edge=R.Target(-1.5f,5);
		P.Build.SkillDamage=1;
		Other.Build.SkillDamage=Tie ? 1.f : 1.5f;
		for (auto* Owner : {Reverse ? &Other : &P,Reverse ? &P : &Other})
			Zone(S,*Owner,TEXT("oil"),Owner==&P ? -.5f : .5f,5,1.25f,300);
		for (auto& Pool : S.Fields) Pool.Lit=S.Tick;
		const int32 First=S.Tick+59;
		S.Tick=First; Fields(S);
		const float Damage=Tie ? 16.f : 24.f;
		const int32 Winner=Tie ? P.Id : Other.Id;
		const auto* E=R.Event(TEXT("tickDamage"));
		if (!E || E->Target!=B.Id || E->By!=Winner || E->Damage!=Damage || Edge.Hp!=Edge.MaxHp-16 ||
			B.Hp!=B.MaxHp-Damage) return Fail(TEXT("simultaneous oil pulses use best damage, stable credit and separate victims"));
		// A later pool, offset by a single tick, cannot give a second pulse.
		auto Late=S.Fields[0]; Late.Id=S.Next++; ++Late.Lit; ++Late.Start; S.Fields.Add(Late);
		++S.Tick; Fields(S);
		if (B.Hp!=B.MaxHp-Damage) return Fail(TEXT("offset oils cannot tick twice inside one second"));
		S.Tick=First+60; Fields(S);
		if (B.Hp!=B.MaxHp-2*Damage || Edge.Hp!=Edge.MaxHp-32)
			return Fail(TEXT("oil eligible again at sixty ticks"));
	}
	return true;
}
