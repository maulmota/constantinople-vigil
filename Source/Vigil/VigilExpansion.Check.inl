// Commands and field lifetimes for the five common cards and seven hero
// signatures. The same input path runs in offline and authoritative games.
static bool CheckExpansion(FString& Error)
{
	const auto Fail=[&Error](const TCHAR* Test)
	{
		Error=FString::Printf(TEXT("Boon expansion failed at %s"),Test);
		return false;
	};
	FImpact Light{TEXT("thrust_1"),20,0,0}; Light.bWeapon=true;
	FImpact Heavy{TEXT("heavy"),20,0,0}; Heavy.bWeapon=Heavy.bHeavy=true;
	{
		FRange R; auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		auto& Ally=R.AddHero(TEXT("melodos"),1,0);
		auto& Boss=R.Target(0,-2,TEXT("chain_warden"));
		auto& Root=R.Target(-2,0);
		auto& Far=R.Target(5,0);
		auto& Blocked=R.Target(2.8f,0);
		Zone(S,P,TEXT("column"),1.9f,0,.39f,150);
		P.Hp=70;
		P.Boons={TEXT("hot_wine"),TEXT("assay"),TEXT("carry_standard"),TEXT("last_leaf")};
		P.Build.SkillDamage=2;
		Root.Combat.Pinned=S.Tick+200;
		R.Send(Button::Flask); R.AdvanceTicks(65);
		if (B.Hp!=B.MaxHp || P.Hp!=70 || R.Count(TEXT("impact"),TEXT("hot_wine"))) return Fail(TEXT("Hot Wine waits for the completed drink"));
		R.Send(Button::Dodge,0,-1);
		const auto* E=R.Event(TEXT("impact"),TEXT("hot_wine"));
		if (!E || E->Radius!=3.5f || E->By!=P.Id || E->Y<=0 || P.Hp!=133 || B.Hp!=B.MaxHp-25 || B.Combat.PushZ<=0 ||
			P.Action!=TEXT("dodge") || Boss.Hp>=Boss.MaxHp || Boss.Combat.PushZ || Root.Combat.PushX || Root.Hp!=Root.MaxHp-25 ||
			Ally.Hp!=Ally.MaxHp || Far.Hp!=Far.MaxHp || Blocked.Hp!=Blocked.MaxHp)
			return Fail(TEXT("Hot Wine range, allegiance, cover, roots and queued dodge"));
		if (!B.Combat.Gilded || Boss.Combat.Gilded || Root.Combat.Gilded)
			return Fail(TEXT("a support-only Gold chord gilds one nearby foe"));
	}
	{
		FRange R; auto& P=R.Hero(); P.Hp=70;
		P.Boons.Add(TEXT("hot_wine"));
		R.Send(Button::Flask); R.AdvanceTicks(64);
		Hit(R.S,R.Foe(),P,TEXT("strike"),12,0,UE_PI);
		R.AdvanceTicks(10);
		if (R.Count(TEXT("impact"),TEXT("hot_wine")) || P.Hp!=58 || R.Foe().Hp!=R.Foe().MaxHp)
			return Fail(TEXT("interrupted drinks do not heal or burst"));
	}
	{
		FRange R; auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		auto& Other=R.AddHero(TEXT("varangian"),4,0);
		Other.Boons=P.Boons={TEXT("assay")};
		auto Strike=[&](FVigilBody& Hero){ Apply(S,B,TEXT("gilded"),Hero.Id); Connect(S,Hero,B,Heavy); };
		Strike(P); Strike(Other); S.Tick+=299; Strike(Other);
		if (R.Count(TEXT("impact"),TEXT("assay"))!=1 || B.Hp!=B.MaxHp-80)
			return Fail(TEXT("Assay is shared per target and does not replace main hits"));
		++S.Tick; B.Hp=35; Strike(Other);
		if (R.Count(TEXT("impact"),TEXT("assay"))!=2 || B.Live() || B.Killer!=Other.Kind || R.Count(TEXT("death"))!=1)
			return Fail(TEXT("Assay can finish its own target after five seconds"));
	}
	{
		FRange R; auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		P.Boons.Add(TEXT("passing_bell")); P.Cooldowns[0]=S.Tick+600;
		P.Build.FervourGain=1.5f;
		KnockDown(S,B); R.Send(Button::HeavyHold); R.Send();
		for (int32 I=0; I<50 && !R.Event(TEXT("hit"),TEXT("execute")); ++I) R.AdvanceTicks(1);
		const auto* E=R.Event(TEXT("impact"),TEXT("passing_bell"));
		if (!E || E->Amount!=15 || P.Cooldowns[0]>S.Tick || P.Combat.BellReady!=S.Tick+300)
			return Fail(TEXT("Passing Bell restores Q and a flat fifteen on the execution contact"));
		FImpact Execute=Heavy; Execute.Move=TEXT("execute"); Execute.bExecute=true;
		P.Cooldowns[0]=S.Tick+450; S.Tick+=299; Connect(S,P,B,Execute);
		++S.Tick; Execute.Hits=1; Connect(S,P,B,Execute);
		if (P.Cooldowns[0]<=S.Tick || R.Count(TEXT("impact"),TEXT("passing_bell"))!=1)
			return Fail(TEXT("Passing Bell cannot trigger early or from Clean Blow's extra contact"));
		Execute.Hits=0; Connect(S,P,B,Execute);
		if (P.Cooldowns[0]>S.Tick || R.Count(TEXT("impact"),TEXT("passing_bell"))!=2)
			return Fail(TEXT("Passing Bell reopens on its three hundredth tick"));
	}
	{
		FRange R(TEXT("martim"),4); auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		P.Boons={TEXT("thin_glass"),TEXT("kindling")};
		Apply(S,B,TEXT("burning"),P.Id);
		FImpact Direct=Light; Direct.Damage=100;
		Connect(S,P,B,Direct);
		if (!S.Events.Last().On || S.Events.Last().Damage!=140) return Fail(TEXT("Thin Glass additive with Kindling at four metres"));
		B.Z=4.01f; Connect(S,P,B,Direct);
		if (S.Events.Last().On || S.Events.Last().Damage!=125) return Fail(TEXT("Thin Glass outside four metres"));
		B.Z=3; Direct.bSplash=true; Connect(S,P,B,Direct);
		if (S.Events.Last().On || S.Events.Last().Damage!=125) return Fail(TEXT("Thin Glass excludes splash"));
		Hit(S,B,P,TEXT("strike"),20,0,UE_PI);
		Hurt(S,P,20,nullptr,TEXT("fire"));
		if (P.Hp!=P.MaxHp-42) return Fail(TEXT("Thin Glass changes hostile strikes and keeps environmental damage fixed"));
	}
	struct FWeaponCase { FName Kind, Set; float Distance; };
	const FWeaponCase Weapons[]={
		{TEXT("martim"),NAME_None,2}, {TEXT("martim"),TEXT("mattock"),2},
		{TEXT("toxotes"),NAME_None,5}, {TEXT("toxotes"),TEXT("crossbow"),5},
		{TEXT("kandelaptes"),NAME_None,5}, {TEXT("kandelaptes"),TEXT("codex"),5},
		{TEXT("varangian"),NAME_None,2}, {TEXT("spatharios"),NAME_None,2},
		{TEXT("melodos"),NAME_None,5}, {TEXT("alchemist"),NAME_None,5}
	};
	for (const auto& W:Weapons) for (const bool Wet : {false,true})
	{
		FRange R(W.Kind,W.Distance); auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		P.Build.WeaponSet=W.Set; P.Fervour=100; P.Boons.Add(TEXT("backwash"));
		if (Wet) Apply(S,B,TEXT("soaked"));
		R.Send(Button::SkillQ,0,0,B.Id);
		const int32 Due=S.Tick+Recovery(P,0);
		R.AdvanceTicks(15);
		if (P.Kind==TEXT("kandelaptes") && W.Set.IsNone()) FireAt(S,B.X,B.Z,1);
		R.AdvanceTicks(90);
		if (!R.Count(TEXT("hit"),Kit(P.Kind,W.Set).Skills[0].Id))
			return Fail(TEXT("ten opening skills all hit in the test lane"));
		if (P.Cooldowns[0]!=Due-(Wet ? 90 : 0) || R.Count(TEXT("impact"),TEXT("backwash"))!=(Wet ? 1 : 0))
			return Fail(TEXT("Backwash reads wet state before damage, once per cast in every kit"));
	}
	{
		FRange R(TEXT("toxotes"),5); auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		P.Fervour=100; P.Boons.Add(TEXT("backwash"));
		R.Send(Button::SkillR,0,0,B.Id); const int32 Due=P.Cooldowns[2];
		R.AdvanceTicks(45); Apply(S,B,TEXT("soaked")); R.AdvanceTicks(180);
		const auto* E=R.Event(TEXT("impact"),TEXT("backwash"));
		if (!E || FMath::Abs(E->Amount-1.5f)>.001f || P.Cooldowns[2]!=Due-90 ||
			R.Count(TEXT("impact"),TEXT("backwash"))!=1 || R.Count(TEXT("hit"),TEXT("rain"))<3)
			return Fail(TEXT("later rain pulses share one delayed refund"));
	}
	for (const bool Carry : {false,true}) for (const bool Alternative : {false,true})
	{
		FRange R; auto& S=R.S; auto& P=R.Hero();
		auto& Ally=R.AddHero(TEXT("melodos"),7,0);
		if (Carry) P.Boons.Add(TEXT("carry_standard"));
		if (Alternative) P.Build.WeaponSet=TEXT("mattock");
		P.Fervour=100; R.Send(Button::SkillE);
		if (S.Fields.Num()!=1 || S.Fields[0].R!=(Carry ? 4.f : 5.f) || S.Fields[0].Until!=S.Tick+540)
			return Fail(TEXT("standard radius and original duration on both weapons"));
		P.X=6; R.AdvanceTicks(1);
		if (S.Fields[0].X!=(Carry ? 6.f : 0.f) || bool(Ally.Conditions&Condition::Standard)!=Carry)
			return Fail(TEXT("the standard and its protection move together"));
		R.AdvanceTicks(539);
		if (!S.Fields.IsEmpty() || (Ally.Conditions&Condition::Standard)) return Fail(TEXT("carried standard expires on time"));
	}
	for (const bool Bow : {false,true})
	{
		FRange R(TEXT("toxotes"),5); auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		if (!Bow) P.Build.WeaponSet=TEXT("crossbow");
		P.Boons.Add(TEXT("open_eye")); P.Build.Talents.Add(TEXT("pass_on"));
		R.Send(Button::Dodge,0,-1); R.AdvanceTicks(9);
		Hit(S,B,P,TEXT("strike"),20,0,UE_PI);
		const int32 Marked=S.Tick;
		if (B.Combat.Marked!=Marked+240 || B.Combat.bFirstCrit || B.Combat.Marker || !P.Combat.bNextCrit ||
			!(B.Conditions&Condition::Marked) || P.Combat.OpenEyeReady!=Marked+600)
			return Fail(TEXT("Open Eye marks without an additional guaranteed critical"));
		R.AdvanceTicks(22); R.Send(Button::Light,0,0,B.Id); R.AdvanceTicks(50);
		const auto* H=R.Event(TEXT("hit"));
		if (!H || !H->Crit || P.Combat.bNextCrit || B.Combat.bFirstCrit) return Fail(TEXT("the bow passive still supplies the first critical"));
		R.Send(Button::Light,0,0,B.Id); R.AdvanceTicks(50);
		int32 Strikes=0, Criticals=0;
		for (const auto& E:S.Events) if (E.Type==TEXT("hit")) { ++Strikes; Criticals+=E.Crit; }
		if (Strikes!=2 || Criticals!=1) return Fail(TEXT("a second shot gets no free critical"));
		R.AdvanceTicks(Marked+240-S.Tick);
		if (B.Conditions&Condition::Marked) return Fail(TEXT("four-second dodge mark"));
		R.AdvanceTicks(Marked+598-S.Tick); R.Send(Button::Dodge,0,1);
		Hit(S,B,P,TEXT("strike"),20,0,UE_PI);
		if (B.Combat.Marked || R.Count(TEXT("impact"),TEXT("open_eye"))!=1) return Fail(TEXT("Open Eye cooldown is ten seconds"));
		++S.Tick; B.Combat.Marked=S.Tick+400; B.Combat.Marker=P.Id; B.Combat.bFirstCrit=true;
		OpenEye(S,P,B);
		if (B.Combat.Marked!=S.Tick+400 || !B.Combat.bFirstCrit || B.Combat.Marker!=P.Id ||
			R.Count(TEXT("impact"),TEXT("open_eye"))!=2) return Fail(TEXT("Open Eye preserves a real Mark and its first critical"));
	}
	for (const bool Codex : {false,true})
	{
		FRange R(TEXT("kandelaptes"),5); auto& S=R.S; auto& P=R.Hero(); auto& C=P.Combat; auto& B=R.Foe();
		if (Codex) P.Build.WeaponSet=TEXT("codex");
		P.Boons={TEXT("backwash"),TEXT("spare_oil")}; P.Fervour=100;
		Apply(S,B,TEXT("soaked")); R.Send(Button::SkillQ,0,0,B.Id);
		const int32 Start=S.Tick;
		if (P.Fervour!=75 || C.OilCharges!=1 || C.OilRecharge!=Start+360 || P.Cooldowns[0]>S.Tick)
			return Fail(TEXT("Spare Oil spends a full-price first charge"));
		R.AdvanceTicks(46);
		if (!Codex) FireAt(S,B.X,B.Z,.4f);
		if (C.OilRecharge!=Start+270 || R.Count(TEXT("impact"),TEXT("backwash"))!=1)
			return Fail(TEXT("the first paid cast gets its own credit"));
		Apply(S,B,TEXT("soaked")); R.Send(Button::SkillQ,0,0,B.Id);
		if (C.OilCharges || P.Fervour!=50 || P.Cooldowns[0]!=Start+270)
			return Fail(TEXT("Spare Oil spends both charges before locking"));
		R.AdvanceTicks(48);
		if (R.Count(TEXT("impact"),TEXT("backwash"))!=2 || C.QueuedRefund!=90 || C.OilRecharge!=Start+270)
			return Fail(TEXT("the second delayed Backwash belongs to the queued charge"));
		if (Cast(S,P,0) || P.Fervour!=50) return Fail(TEXT("no third charge while the first two refill"));
		ResetWatch(S,P); R.AdvanceTicks(Start+269-S.Tick);
		if (C.OilCharges || !C.OilRecharge) return Fail(TEXT("a Watch change does not skip a recharge"));
		R.AdvanceTicks(1);
		if (C.OilCharges!=1 || P.Cooldowns[0]>S.Tick || C.OilRecharge!=Start+540)
			return Fail(TEXT("the queued discount starts on the next serial recharge"));
		R.AdvanceTicks(270);
		if (C.OilCharges!=2 || C.OilRecharge || C.QueuedRefund) return Fail(TEXT("two paid casts refill sequentially"));
	}
	for (const bool Cooling : {false,true})
	{
		FRange R(TEXT("kandelaptes"),5);
		auto& S=R.S; auto& P=R.Hero();
		P.Build.WeaponSet=TEXT("codex");
		S.Phase=TEXT("boon"); P.Offers.Add(TEXT("spare_oil"));
		P.Cooldowns[0]=Cooling ? S.Tick+137 : 0;
		if (!S.Choose(P.Id,TEXT("boon"),TEXT("spare_oil")) || P.Combat.OilCharges!=(Cooling ? 1 : 2) ||
			P.Cooldowns[0]>S.Tick || P.Combat.OilRecharge!=(Cooling ? S.Tick+137 : 0))
			return Fail(TEXT("the Spare Oil pick is coherent before the first post-draft snapshot"));
	}
	for (const int32 Previous : {0,2,60})
	{
		FRange R(TEXT("kandelaptes"),5); auto& S=R.S; auto& P=R.Hero(); auto& C=P.Combat;
		P.Build.WeaponSet=TEXT("codex");
		P.Boons.Add(TEXT("spare_oil")); P.Fervour=100;
		const int32 Due=S.Tick+Previous;
		if (Previous) P.Cooldowns[0]=Due;
		R.Send(Button::SkillQ); R.AdvanceTicks(3);
		Hit(S,R.Foe(),P,TEXT("strike"),12,0,UE_PI);
		if (P.Fervour!=100 || C.OilCharges!=(Previous==60 ? 1 : 2) || C.OilRecharge!=(Previous==60 ? Due : 0) ||
			P.Cooldowns[0]>S.Tick || !S.Fields.IsEmpty()) return Fail(TEXT("interruption refunds only the new reservation and preserves prior progress"));
	}
	{
		FRange R(TEXT("kandelaptes"),5); auto& S=R.S; auto& P=R.Hero(); auto& C=P.Combat;
		P.Boons={TEXT("spare_oil"),TEXT("passing_bell"),TEXT("backwash")}; P.Fervour=100;
		R.Send(Button::SkillQ); const int32 First=S.Tick;
		R.AdvanceTicks(30); R.Send(Button::SkillQ); const int32 Second=S.Tick;
		R.AdvanceTicks(30);
		PassingBell(S,P);
		if (C.OilCharges!=1 || C.OilRecharge!=S.Tick+360 || C.BackwashCast[0]!=Second)
			return Fail(TEXT("Passing Bell grants one charge and starts the second recovery"));
		Backwash(S,P,TEXT("spill_oil"),First);
		if (C.OilRecharge!=S.Tick+360) return Fail(TEXT("an expired old pool cannot refund another cast"));
		Backwash(S,P,TEXT("spill_oil"),Second);
		if (C.OilRecharge!=S.Tick+270) return Fail(TEXT("the correct pool can still refund"));
	}
	{
		FRange R(TEXT("varangian"),2); auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		P.Boons.Add(TEXT("paid_back")); P.Build.Talents.Add(TEXT("vengeance"));
		Swing(S,P,Weapon(P.Kind).Heavy);
		P.Shield=30; Hit(S,B,P,TEXT("strike"),40,0,UE_PI);
		if (P.Combat.PaidUntil || P.Hp!=P.MaxHp) return Fail(TEXT("trading into a shield stores no phantom health"));
		P.Shield=0; Hit(S,B,P,TEXT("strike"),40,0,UE_PI);
		++S.Tick; Hit(S,B,P,TEXT("strike"),40,0,UE_PI);
		if (P.Hp!=P.MaxHp-52 || P.Combat.PaidUntil!=S.Tick+180) return Fail(TEXT("two actual trade wounds"));
		S.Tick+=179; Connect(S,P,B,Light); Connect(S,P,B,Light);
		const auto* E=R.Event(TEXT("impact"),TEXT("paid_back"));
		if (!E || E->Amount!=10 || P.Hp!=P.MaxHp-42 || P.Combat.PaidUntil || R.Count(TEXT("impact"),TEXT("paid_back"))!=1)
			return Fail(TEXT("only the unexpired wound pays, even alongside Vengeance"));
		Swing(S,P,Weapon(P.Kind).Heavy);
		Hit(S,B,P,TEXT("strike"),110,0,UE_PI);
		S.State=TEXT("burning"); const float HurtHp=P.Hp;
		Connect(S,P,B,Light);
		if (P.Hp!=HurtHp+19) return Fail(TEXT("Paid Back caps at 25 before the arena healing modifier"));
	}
	{
		FRange R(TEXT("spatharios"),1.5f); auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		P.Boons.Add(TEXT("borrowed_blow"));
		R.Send(Button::Guard); Hit(S,B,P,TEXT("strike"),40,0,UE_PI);
		if (P.Combat.BorrowedUntil!=S.Tick+180 || P.Combat.BorrowedDamage!=30)
			return Fail(TEXT("Borrowed Blow records the parried strike once, capped at thirty"));
		R.AdvanceTicks(10); R.Send(Button::Light); R.AdvanceTicks(18);
		const auto* H=R.Event(TEXT("hit"),TEXT("sabre_1"));
		const auto* E=R.Event(TEXT("impact"),TEXT("borrowed_blow"));
		if (!H || !H->Crit || H->Damage!=51 || !E || E->Amount!=30 || P.Combat.BorrowedUntil)
			return Fail(TEXT("flat borrowed damage follows the critical multiplier"));
	}
	for (const int32 Count : {1,2,5}) for (const bool Hot : {true,false})
	{
		FRange R(TEXT("melodos"),5); auto& S=R.S; auto& P=R.Hero(); P.Fervour=100; P.Hp=50;
		P.Boons.Add(TEXT("call_response"));
		if (Hot) S.State=TEXT("burning");
		auto& Close=R.AddHero(TEXT("martim"),-7,0); Close.Hp=50;
		auto& Far=R.AddHero(TEXT("martim"),9,0); Far.Hp=50;
		for (int32 I=1; I<Count; ++I) R.Target(I%2 ? -1.2f : 1.2f,4+I*.4f);
		R.Send(Button::SkillQ); R.AdvanceTicks(30);
		const float Base=3.f*FMath::Min(4,Count);
		const float Received=FMath::RoundToFloat(Base*(Hot ? .75f : 1.f));
		if (P.Hp!=50+Received || Close.Hp!=P.Hp || Far.Hp!=50 || R.Count(TEXT("hit"),TEXT("peal"))!=Count ||
			R.Count(TEXT("impact"),TEXT("call_response"))!=1) return Fail(TEXT("Peal counts distinct rung foes up to four, including the caster"));
	}
	{
		FRange R(TEXT("alchemist"),2.85f); auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		P.Build.Talents={TEXT("double_nozzle"),TEXT("quick_pump")};
		P.Boons.Add(TEXT("two_tanks")); P.Fervour=100;
		R.Send(Button::Dodge,0,-1); R.AdvanceTicks(31);
		Zone(S,P,TEXT("oil"),0,-1.1f,.65f,600);
		R.Send(Button::Light,0,0,B.Id); R.AdvanceTicks(40);
		const auto* First=R.Event(TEXT("loose"),TEXT("jet_1"));
		const auto* Landed=R.Event(TEXT("land"),TEXT("jet_1"));
		if (!P.Combat.bBrine || !B.Combat.Soaked || B.Combat.Burning || !First || !Landed ||
			First->Kind!=TEXT("brine_jet") || First->Element!=TEXT("water") || First->Power!=1 ||
			Landed->Kind!=First->Kind || Landed->Element!=First->Element || R.Count(TEXT("loose"),TEXT("jet_1"))!=3 ||
			S.Fields[0].Lit || R.Count(TEXT("impact"),TEXT("two_tanks"))!=1)
			return Fail(TEXT("pressurised brine fan stays wet in flight and cannot ignite oil"));
		R.Send(Button::SkillQ); R.AdvanceTicks(45);
		if (!P.Combat.bBrine || !R.Count(TEXT("hit"),TEXT("brine"))) return Fail(TEXT("Brine Q keeps the selected tank"));
		ResetWatch(S,P);
		if (!P.Combat.bBrine) return Fail(TEXT("the chosen tank survives the Watch"));
		R.Send(Button::Dodge,0,1); R.AdvanceTicks(31);
		R.Send(Button::Light,0,0,B.Id); R.AdvanceTicks(40);
		if (P.Combat.bBrine || R.Count(TEXT("impact"),TEXT("two_tanks"))!=2 ||
			R.Count(TEXT("impact"),TEXT("steam"))!=1 || B.Combat.Burning)
			return Fail(TEXT("the next deliberate dodge returns to fire and one steam burst"));
	}
	{
		FRange R(TEXT("alchemist"),4); auto& S=R.S; auto& P=R.Hero();
		P.Boons.Add(TEXT("two_tanks")); P.Stamina=0;
		R.Send(Button::Dodge,0,1);
		if (P.Combat.bBrine || R.Count(TEXT("impact"),TEXT("two_tanks"))) return Fail(TEXT("rejected dodge cannot switch tanks"));
		P.Combat.bBrine=true;
		EmitShot(S,P,Weapon(P.Kind).Light[2],0,R.Foe().Id,0,0);
		P.Combat.bBrine=false;
		R.AdvanceTicks(9);
		if (!R.Foe().Combat.Soaked || R.Foe().Combat.Burning) return Fail(TEXT("a launched jet keeps the fluid it started with"));
	}
	{
		FRange R(TEXT("toxotes"),4); auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		P.Boons={TEXT("cut_glass"),TEXT("thin_glass"),TEXT("open_eye")};
		P.Build.CritChance=1;
		Connect(S,P,B,Light); Connect(S,P,B,Light);
		if (R.Count(TEXT("loose"),TEXT("starfall"))!=1 || S.Shots.Num()!=1 || S.Shots[0].Combat.Target!=B.Id)
			return Fail(TEXT("the Glass chord supplies one guided shard when neither shard generator is owned"));
		P.Boons={TEXT("river_step"),TEXT("cool_blood"),TEXT("backwash")};
		FImpact Third=Light; Third.bFinisher=true; Third.Move=TEXT("sweep_3");
		Connect(S,P,B,Third);
		if (B.Combat.Soaked || R.Count(TEXT("impact"),TEXT("undertow")) ||
			S.Fields.Num()!=1 || S.Fields[0].Kind!=TEXT("water_echo")) return Fail(TEXT("the Water chord does not require or grant Undertow"));
	}
	{
		FRange R(TEXT("melodos"),4); auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		auto& Neighbor=R.Target(2,4);
		P.Boons={TEXT("passing_bell"),TEXT("call_response"),TEXT("toll")};
		B.MaxStagger=30; Poise(S,B,32,P.Id);
		if (!Neighbor.Combat.Rung) return Fail(TEXT("three new-or-old Bronze picks ring adjacent enemies"));
		P.Boons={TEXT("hot_wine"),TEXT("spare_oil"),TEXT("lit_edge")};
		Apply(S,B,TEXT("burning"),P.Id); B.Hp=1;
		Connect(S,P,B,Light);
		if (Neighbor.Hp!=Neighbor.MaxHp-25) return Fail(TEXT("the Flame chord can omit Kindling and Ember Step"));
	}
	{
		FRange R(TEXT("kandelaptes"),2);
		auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		auto& Ally=R.AddHero(TEXT("martim"),1,0);
		P.Boons.Add(TEXT("backwash")); P.Build.Talents.Add(TEXT("twin_leaf")); P.Fervour=100;
		R.Send(Button::SkillE); const int32 Due=P.Cooldowns[1];
		Apply(S,B,TEXT("soaked"));
		EndLeaf(S,P,true); EndLeaf(S,Ally,true);
		if (P.Cooldowns[1]!=Due-90 || R.Count(TEXT("impact"),TEXT("backwash"))!=1)
			return Fail(TEXT("one cooldown return for both halves of Twin Leaf"));
	}
	return true;
}
