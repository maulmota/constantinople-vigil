// Real inputs and fixed-step collisions for the three optional sets. No gear
// dependency here. The same commands run before and after a profile roundtrip.
static bool CheckArmaments(FString& Error)
{
	const auto Fail=[&Error](const TCHAR* What)
	{
		Error=FString::Printf(TEXT("Armaments failed at %s"),What);
		return false;
	};
	struct FKitCase
	{
		const TCHAR *Hero,*Set,*Base,*Close,*Heavy,*First,*Projectile;
		int32 LightW[3],LightDuration[3],ChargeDuration,CloseW,CloseDuration,FirstW,FirstDuration;
	};
	const FKitCase Cases[] = {
		{TEXT("martim"),TEXT("mattock"),TEXT("thrust_1"),TEXT("mattock_check"),TEXT("mattock_heavy"),
			TEXT("shoulder_break"),TEXT(""),{18,17,22},{45,44,56},68,12,35,12,48},
		{TEXT("toxotes"),TEXT("crossbow"),TEXT("shot_1"),TEXT("stock_strike"),TEXT("quarrel"),
			TEXT("pinning_roll"),TEXT("bolt"),{12,11,15},{48,46,53},69,10,34,27,63},
		{TEXT("kandelaptes"),TEXT("codex"),TEXT("ember_1"),TEXT("folio_check"),TEXT("palimpsest"),
			TEXT("illuminate"),TEXT("glass_script"),{13,12,18},{32,31,41},61,13,36,14,38}
	};
	for (const auto& Case : Cases)
	{
		const auto& K=Kit(Case.Hero,Case.Set);
		const auto& Original=Kit(Case.Hero);
		const auto& W=Weapon(Case.Hero,Case.Set);
		if (&Original!=&Kit(Case.Hero,TEXT("unknown")) || Weapon(Case.Hero).Light[0].Id!=Case.Base ||
			&Weapon(Case.Hero)!=&Weapon(Case.Hero,TEXT("unknown")) || K.Health!=Original.Health ||
			K.Stamina!=Original.Stamina || K.RunSpeed!=Original.RunSpeed || K.WalkSpeed!=Original.WalkSpeed ||
			K.Skills[0].Id!=Case.First || K.Skills[0].Cost!=25 || K.Skills[1].Id!=Original.Skills[1].Id ||
			K.Skills[2].Id!=Original.Skills[2].Id || W.Heavy.Id!=Case.Heavy ||
			W.Heavy.Windup+W.Heavy.Active+W.Heavy.Recovery!=Case.ChargeDuration)
			return Fail(TEXT("kit fallback, base stats or inherited skills"));
		const bool Melee=W.Light[0].Projectile.IsNone();
		FRange R(Case.Hero,Melee ? 1.8f : 4.f);
		auto& P=R.Hero();
		P.Build.WeaponSet=Case.Set;
		for (int32 J=0; J<3; ++J)
		{
			const auto& M=W.Light[J];
			R.Send(Button::Light,0,0,R.Foe().Id);
			const int32 Started=R.S.Tick;
			if (P.Action!=M.Id || P.Windup!=Case.LightW[J] || P.Duration()!=Case.LightDuration[J])
				return Fail(TEXT("light clip timing"));
			R.AdvanceTicks(P.Windup-1);
			if (R.Count(TEXT("swing"),M.Id) || R.Count(TEXT("hit"),M.Id)) return Fail(TEXT("early weapon contact"));
			R.AdvanceTicks(1);
			if (R.Count(TEXT("swing"),M.Id)!=1) return Fail(TEXT("weapon release marker"));
			const auto* Launch=R.Event(TEXT("loose"),M.Id);
			if (!Melee && (!Launch || Launch->Kind!=Case.Projectile || Launch->Projectile<=0 ||
				Launch->Tick!=Started+M.Windup || FMath::Abs(Launch->Y-(W.bAim ? 1.37f : 1.30f))>.015f ||
				FMath::Abs((Launch->X-P.X)*Launch->Dz-(Launch->Z-P.Z)*Launch->Dx-MuzzleSide(M.Projectile))>.001f ||
				FMath::Abs((Launch->X-P.X)*Launch->Dx+(Launch->Z-P.Z)*Launch->Dz-(W.bAim ? .90f : .62f))>.015f))
				return Fail(TEXT("rail or fingertip release"));
			R.AdvanceTicks(P.Active+P.Recovery);
			if (R.Count(TEXT("hit"),M.Id)!=1) return Fail(TEXT("light should hit a central target exactly once"));
			if (W.bAim)
			{
				const auto* Stop=R.Event(TEXT("land"),M.Id);
				if (!Stop || Stop->Kind!=Case.Projectile || R.Count(TEXT("impact"),TEXT("windlass"))!=J+1)
					return Fail(TEXT("bolt landing or reload cue"));
				for (const auto& E : R.S.Events)
					if (E.Move==TEXT("windlass") && E.Tick>Started && E.Tick!=Started+M.Windup+M.Active+M.Recovery/2)
						return Fail(TEXT("windlass latch timing"));
			}
		}
		if (!Melee && !W.bAim && !R.Foe().Combat.Burning) return Fail(TEXT("third glyph ignites"));
		if (!Melee)
		{
			FRange Rail(Case.Hero,8);
			auto& AimBody=Rail.Hero();
			AimBody.Build.WeaponSet=Case.Set;
			AimBody.Yaw=1.13f; AimBody.X=2.1f; AimBody.Z=-1.2f;
			const float U=FMath::Sin(AimBody.Yaw), V=FMath::Cos(AimBody.Yaw);
			EmitShot(Rail.S,AimBody,W.Light[0],AimBody.Yaw,0,AimBody.X,AimBody.Z);
			for (int32 J=0; J<2; ++J)
			{
				if (Rail.S.Shots.Num()!=1) return Fail(TEXT("unobstructed release disappeared"));
				const auto& Shot=Rail.S.Shots[0];
				const float X=Shot.X-AimBody.X, Z=Shot.Z-AimBody.Z;
				if (FMath::Abs(X*V-Z*U-MuzzleSide(Shot.Kind))>.001f ||
					FMath::Abs(X*U+Z*V-Shot.Combat.Travel)>.001f)
					return Fail(TEXT("shot must preserve the socket's lateral offset through the first step"));
				Shots(Rail.S);
			}
		}
		FRange Close(Case.Hero,1);
		Close.Hero().Build.WeaponSet=Case.Set;
		if (W.bAim) Close.Hero().Build.Talents.Add(TEXT("caltrops"));
		Close.Send(Button::Guard|Button::Light);
		if (Close.Hero().Action!=Case.Close || Close.Hero().Windup!=Case.CloseW ||
			Close.Hero().Duration()!=Case.CloseDuration) return Fail(TEXT("close defence timing"));
		Close.AdvanceTicks(Case.CloseW+W.Close.Active);
		if (Close.Count(TEXT("hit"),Case.Close)!=1 || Close.Count(TEXT("loose")) ||
			(W.bAim && (Close.S.Fields.IsEmpty() || Close.S.Fields[0].Kind!=TEXT("caltrops"))))
			return Fail(TEXT("held defence close contact"));
		FRange Finish(Case.Hero,1.6f);
		Finish.Hero().Build.WeaponSet=Case.Set;
		KnockDown(Finish.S,Finish.Foe());
		if (!CanExecute(Finish.S,Finish.Hero(),Finish.Foe())) return Fail(TEXT("alternate execution prediction"));
		Finish.Send(Button::Light|Button::HeavyHold); Finish.AdvanceTicks(54);
		Finish.Send(); Finish.AdvanceTicks(14);
		if (Finish.Count(TEXT("hit"),TEXT("execute"))!=1 || Finish.Count(TEXT("loose")) ||
			Finish.Count(TEXT("impact"),TEXT("mattock_heavy"))) return Fail(TEXT("execution replaces released weapon"));
		FRange Q(Case.Hero,6);
		Q.Hero().Build.WeaponSet=Case.Set;
		Q.Hero().Fervour=25;
		Q.Send(Button::SkillQ);
		if (Q.Hero().Action!=Case.First || Q.Hero().Windup!=Case.FirstW || Q.Hero().Duration()!=Case.FirstDuration ||
			Q.Hero().Fervour || Q.Hero().Cooldowns[0]!=Q.S.Tick+Vigil::Ticks(float(K.Skills[0].CooldownMs)))
			return Fail(TEXT("first skill timing and cost"));
		for (int32 I=1; I<=2; ++I)
		{
			FRange Other(Case.Hero,3);
			auto& Ally=Other.Hero(); Ally.Build.WeaponSet=Case.Set; Ally.Fervour=100;
			Other.Send(I==1 ? Button::SkillE : Button::SkillR,0,0,Other.Foe().Id);
			if (Other.Count(TEXT("skill"),Original.Skills[I].Id)!=1 || Ally.Action!=Original.Skills[I].Id ||
				Ally.Fervour!=100-Original.Skills[I].Cost) return Fail(TEXT("shared second and ultimate skill"));
		}
		FRange Walk(Case.Hero,9);
		auto& Host=Walk.Hero(); Host.Build.WeaponSet=Case.Set;
		Pin(Walk.S,Host,36);
		FVigilBody Guest=Host;
		for (int32 J=1; J<=72; ++J)
		{
			FVigilInput I; I.Mz=1; I.Aim=.35f; I.Seq=J;
			I.Buttons=J<53 ? Button::Guard : Button::Sprint;
			Input(Walk.S,Host,I); Walk.AdvanceTicks(1); PredictMove(Walk.S,Guest,I);
			if (Host.X!=Guest.X || Host.Z!=Guest.Z || Host.Stamina!=Guest.Stamina || Host.Yaw!=Guest.Yaw ||
				(J<36 ? Host.Z!=0 : Host.Z<=0)) return Fail(TEXT("guest pin expiry and set movement"));
		}
		Pin(Walk.S,Host,36); Walk.Send(Button::Dodge,0,-1);
		if (Host.Action!=TEXT("dodge") || Host.Combat.Pinned || (Host.Conditions&VigilCondition::Pinned))
			return Fail(TEXT("a dodge must break the hostile pin"));
		FRange Chord(Case.Hero,Melee ? 1.8f : 4.f);
		auto& Owner=Chord.Hero();
		Owner.Build.WeaponSet=Case.Set;
		Owner.Boons={TEXT("undertow"),TEXT("river_step"),TEXT("cool_blood")};
		Owner.Combo=2; Owner.Combat.Chain=Chord.S.Tick+90;
		Chord.Send(Button::Light);
		Chord.AdvanceTicks(72);
		if (Chord.Count(TEXT("impact"),TEXT("undertow"))!=1 || Chord.Count(TEXT("impact"),TEXT("water_echo"))!=1)
			return Fail(TEXT("alternate finisher must replay exactly once"));
	}
	if (&Weapon(TEXT("martim"),TEXT("crossbow"))!=&Weapon(TEXT("martim")) ||
		&Kit(TEXT("kandelaptes"),TEXT("mattock"))!=&Kit(TEXT("kandelaptes"))) return Fail(TEXT("set and class mismatch"));
	{
		FRange R;
		auto& P=R.Hero(); P.Build.WeaponSet=TEXT("mattock");
		P.Build.Talents.Add(TEXT("long_furrow"));
		auto& Side=R.Target(1.9f,2.4f);
		auto& Far=R.Target(-3.8f,2.4f);
		R.Send(Button::HeavyHold); R.AdvanceTicks(54); R.Send();
		if (P.Action!=TEXT("mattock_heavy") || P.Windup!=7 || P.Charge!=1) return Fail(TEXT("charged hammer"));
		R.AdvanceTicks(14);
		const auto* Impact=R.Event(TEXT("impact"),TEXT("mattock_heavy"));
		if (!Impact || R.Count(TEXT("impact"),TEXT("mattock_heavy"))!=1 || FMath::Abs(Impact->Radius-2.8f)>.001f ||
			Impact->Amount!=22 || Impact->Material!=TEXT("marble") ||
			R.Count(TEXT("hit"),TEXT("mattock_heavy"))!=1 || Side.Hp!=Side.MaxHp || Side.Stagger!=22 || Far.Stagger ||
			R.Count(TEXT("loose"),TEXT("light_furrow"))!=1) return Fail(TEXT("one floor crack with clean collateral stagger"));
	}
	{
		FRange R(TEXT("martim"),2.35f);
		R.Hero().Build.WeaponSet=TEXT("mattock");
		Zone(R.S,R.Hero(),TEXT("column"),0,1.3f,.48f,200);
		R.Send(Button::HeavyHold); R.Send(); R.AdvanceTicks(38);
		const auto* Impact=R.Event(TEXT("impact"),TEXT("mattock_heavy"));
		if (!Impact || Impact->Z>=1 || R.Foe().Stagger || R.Foe().Hp!=R.Foe().MaxHp)
			return Fail(TEXT("pillar must intercept the pick and its ground fracture"));
	}
	for (const TCHAR* Kind : {TEXT("drowned_oarsman"),TEXT("bronze_sentinel"),TEXT("chain_warden")})
	{
		FRange R(TEXT("martim"),2.6f);
		auto& P=R.Hero(); auto& B=R.Foe();
		P.Build.WeaponSet=TEXT("mattock"); P.Fervour=25;
		B.Kind=Kind;
		R.Send(Button::SkillQ);
		float Peak=0;
		for (int32 I=0; I<60; ++I) { R.AdvanceTicks(1); Peak=FMath::Max(Peak,B.Y); }
		const bool Lift=B.Kind==TEXT("drowned_oarsman");
		if (R.Count(TEXT("hit"),TEXT("shoulder_break"))!=1 || B.Y || B.Combat.LaunchUntil ||
			(Lift ? Peak<.64f || Peak>.66f || B.Z<5.4f || P.Z<3.49f : Peak>0 || P.Z>=2.6f))
			return Fail(TEXT("shoulder lift, landing and heavy stop"));
	}
	{
		FRange R;
		R.Hero().Build.WeaponSet=TEXT("mattock");
		R.Send(Button::Guard);
		if (Hit(R.S,R.Foe(),R.Hero(),TEXT("overhead"),20,0,UE_PI)!=TEXT("perfect") || R.Foe().Stagger!=45)
			return Fail(TEXT("haft parry stagger"));
	}
	{
		FRange R(TEXT("toxotes"),4);
		auto& P=R.Hero(); auto& B=R.Foe();
		P.Build.WeaponSet=TEXT("crossbow"); P.Build.Talents.Add(TEXT("light_roll")); P.Fervour=15;
		R.Send(Button::SkillQ,0,-1,B.Id);
		const int32 CastTick=R.S.Tick;
		R.AdvanceTicks(17);
		if (P.Fervour || P.Conditions&VigilCondition::Invulnerable || R.Count(TEXT("loose")))
			return Fail(TEXT("roll grace and reduced cost"));
		R.AdvanceTicks(10);
		if (FMath::Abs(P.Z+4)>.005f || R.Count(TEXT("loose"),TEXT("pinning_roll"))!=1)
			return Fail(TEXT("roll ends exactly at release"));
		R.AdvanceTicks(20);
		const auto* H=R.Event(TEXT("hit"),TEXT("pinning_roll"));
		if (!H || B.Combat.Pinned!=H->Tick+105 || !(B.Conditions&VigilCondition::Pinned) ||
			R.Count(TEXT("impact"),TEXT("windlass"))!=1 || R.S.Tick!=CastTick+47) return Fail(TEXT("pin duration and reload"));
		R.AdvanceTicks(B.Combat.Pinned-R.S.Tick);
		if (B.Conditions&VigilCondition::Pinned) return Fail(TEXT("pin expiry"));
	}
	for (bool Restock : {false,true})
	{
		FRange R(TEXT("toxotes"),6);
		auto& P=R.Hero(); P.Build.WeaponSet=TEXT("crossbow");
		P.Combat.bInstant=Restock;
		R.Send(Button::Light);
		const int32 Catch=P.Windup+P.Active+P.Recovery/2;
		R.AdvanceTicks(Catch-2);
		R.Send(Button::Dodge);
		if (P.Action!=TEXT("bolt_1") || R.Count(TEXT("impact"),TEXT("windlass")))
			return Fail(TEXT("dodge accepted before the latch"));
		R.Send();
		if (P.Action!=TEXT("dodge") || R.Count(TEXT("impact"),TEXT("windlass"))!=1)
			return Fail(TEXT("dodge on latch, including Restock"));
	}
	for (bool Roll : {false,true})
	{
		FRange R(TEXT("toxotes"),6);
		auto& P=R.Hero(); P.Build.WeaponSet=TEXT("crossbow");
		R.S.Online=true; P.Fervour=25;
		R.Send(Roll ? Button::SkillQ : Button::Light);
		R.AdvanceTicks(Roll ? 20 : 31);
		Freeze(R.S,P,TEXT("light"));
		if (P.FrozenUntil<=R.S.Tick) return Fail(TEXT("online hit stop"));
		R.AdvanceTicks(43);
		if (R.Count(TEXT("impact"),TEXT("windlass"))!=1 || FMath::Abs(P.Z+(Roll ? 4.f : 0.f))>.01f)
			return Fail(TEXT("resuming hit stop cannot replay the latch or an extra roll step"));
	}
	{
		FRange R(TEXT("toxotes"),6);
		auto& P=R.Hero(); P.Build.WeaponSet=TEXT("crossbow"); P.Shield=50;
		R.Send(Button::Light); R.AdvanceTicks(22);
		Hit(R.S,R.Foe(),P,TEXT("overhead"),8,0,UE_PI); R.AdvanceTicks(36);
		if (R.Count(TEXT("impact"),TEXT("windlass")) || R.Count(TEXT("loose"),TEXT("bolt_1"))!=1)
			return Fail(TEXT("an interrupted reload cannot click after the action has ended"));
	}
	for (bool Blocked : {false,true})
	{
		FRange R(TEXT("toxotes"),Blocked ? 2.f : .81f);
		R.Hero().Build.WeaponSet=TEXT("crossbow");
		if (Blocked) Zone(R.S,R.Hero(),TEXT("column"),0,.85f,.2f,120);
		R.Send(Button::Light); R.AdvanceTicks(14);
		const auto* Release=R.Event(TEXT("loose"),TEXT("bolt_1"));
		if (!Release || Release->Z>.54f || R.Count(TEXT("hit"),TEXT("bolt_1"))!=(Blocked ? 0 : 1))
			return Fail(TEXT("bolt must not spawn through a nearby target or column"));
	}
	for (bool Bolt : {false,true})
	{
		FRange R(Bolt ? TEXT("toxotes") : TEXT("kandelaptes"),4);
		auto& P=R.Hero();
		P.Build.WeaponSet=Bolt ? TEXT("crossbow") : TEXT("codex");
		P.Build.Talents.Add(Bolt ? TEXT("wire") : TEXT("glassfall"));
		R.Target(0,6); R.Target(0,8); R.Target(0,10);
		R.Send(Button::Light|Button::HeavyHold); R.AdvanceTicks(54); R.Send();
		const FName Move=Bolt ? TEXT("quarrel") : TEXT("palimpsest");
		if (P.Action!=Move || P.Charge!=1 || P.Windup!=7) return Fail(TEXT("ranged charged release"));
		R.AdvanceTicks(34);
		if (R.Count(TEXT("hit"),Move)!=3 || R.Count(TEXT("land"),Move)!=1 ||
			(Bolt ? R.S.Fields.Num()!=2 : R.Count(TEXT("loose"),TEXT("glass_shard"))!=5 || !R.Foe().Combat.Burning))
			return Fail(TEXT("charged pierce budget, wire and glassfall"));
	}
	{
		FRange R(TEXT("kandelaptes"),5);
		auto& P=R.Hero();
		P.Build.WeaponSet=TEXT("codex");
		P.Build.Talents.Add(TEXT("spread")); P.Fervour=25;
		auto& Inside=R.Target(1.8f,5);
		auto& Outside=R.Target(3.5f,5);
		auto& Beyond=R.Target(5.5f,5);
		R.Send(Button::SkillQ,0,0,R.Foe().Id);
		const int32 CastTick=R.S.Tick;
		R.AdvanceTicks(14);
		if (R.S.Fields.Num()!=1 || R.S.Fields[0].Kind!=TEXT("illuminate") || R.S.Fields[0].Start!=CastTick+14 ||
			R.S.Fields[0].Until!=CastTick+44 || R.S.Fields[0].R!=2.4f || R.S.Fields[0].Z!=5 ||
			R.S.Fields[0].Combat.bHostile) return Fail(TEXT("page placement"));
		R.AdvanceTicks(29);
		if (R.Foe().Hp!=R.Foe().MaxHp || R.Count(TEXT("impact"),TEXT("illuminate"))) return Fail(TEXT("early page ignition"));
		R.AdvanceTicks(1);
		if (R.Count(TEXT("impact"),TEXT("illuminate"))!=1 || R.Count(TEXT("hit"),TEXT("illuminate"))!=2 ||
			!R.Foe().Combat.Burning || !Inside.Combat.Burning || !Outside.Combat.Burning || Outside.Hp!=Outside.MaxHp ||
			Beyond.Combat.Burning || !R.S.Fields.IsEmpty()) return Fail(TEXT("page ignition and one Spread jump"));
	}
	{
		FRange R(TEXT("kandelaptes"),4);
		auto& P=R.Hero();
		P.Build.WeaponSet=TEXT("codex"); P.Fervour=25;
		R.Send(Button::SkillQ);
		R.AdvanceTicks(13);
		Hit(R.S,R.Foe(),P,TEXT("overhead"),9,0,UE_PI);
		R.AdvanceTicks(40);
		if (P.Fervour!=25 || P.Cooldowns[0] || R.Count(TEXT("swing"),TEXT("illuminate")) || !R.S.Fields.IsEmpty())
			return Fail(TEXT("interrupted page refund"));
	}
	{
		FRange R(TEXT("kandelaptes"),7);
		auto& P=R.Hero();
		P.Build.WeaponSet=TEXT("codex"); P.Fervour=25;
		Zone(R.S,P,TEXT("column"),0,4,.6f,180);
		R.Send(Button::SkillQ,0,0,R.Foe().Id);
		R.AdvanceTicks(45);
		const auto* Page=R.Event(TEXT("impact"),TEXT("illuminate"));
		if (!Page || Page->Z>3.4f || R.Count(TEXT("hit"),TEXT("illuminate")))
			return Fail(TEXT("blind page behind a column"));
	}
	{
		FRange R(TEXT("kandelaptes"),7);
		auto& P=R.Hero();
		P.Build.WeaponSet=TEXT("codex");
		P.Build.Talents.Add(TEXT("kindle_all"));
		Zone(R.S,P,TEXT("oil"),0,3,.75f,300);
		R.Send(Button::Light);
		R.AdvanceTicks(31);
		if (R.Count(TEXT("ignite"))!=1 || !R.Foe().Combat.Burning) return Fail(TEXT("incendiary script passes through oil"));
	}
	{
		FRange R(TEXT("kandelaptes"),4);
		auto& P=R.Hero(); P.Build.WeaponSet=TEXT("codex");
		R.Send(Button::Guard);
		if (Hit(R.S,R.Foe(),P,TEXT("overhead"),10,0,UE_PI)!=TEXT("perfect") ||
			R.Count(TEXT("loose"),TEXT("glass_shard"))!=5 || P.Hp!=P.MaxHp) return Fail(TEXT("codex ward and shard return"));
	}
	return true;
}
