// Host input, aid timing and toggle ownership. No hardware or saved profile.
static bool CheckAccess(FString& Error)
{
	const auto Fail=[&Error](const TCHAR* What)
	{
		Error=FString::Printf(TEXT("Combat access failed at %s"),What);
		return false;
	};
	const auto Use=[](int32 Id){return Button::Interact|(Id<<Button::InteractTargetShift);};
	for (int32 K=0;K<10;++K)
	{
		const FName Heroes[]={TEXT("martim"),TEXT("toxotes"),TEXT("kandelaptes"),TEXT("varangian"),
			TEXT("spatharios"),TEXT("melodos"),TEXT("alchemist")};
		const FName Sets[]={TEXT("mattock"),TEXT("crossbow"),TEXT("codex")};
		FRange R(Heroes[K%7],7);
		auto& P=R.Hero();
		if (K>=7) { P.Build.WeaponSet=Sets[K-7]; InitHero(P); }
		const FName Heavy=Weapon(P.Kind,P.Build.WeaponSet).Heavy.Id;
		R.Send(Button::HeavyHold);
		R.AdvanceTicks(57);
		if (P.Action!=TEXT("charge") || P.Charge!=1) return Fail(TEXT("held charge reaches full strength"));
		R.Send(Button::CancelCharge|Button::Guard|Button::HeavyHold|Button::Light|Button::SkillQ);
		if (P.Action!=TEXT("guard") || P.Charge || P.Combat.Buffered || P.Combat.bHeld || P.Combat.DeferredCost ||
			P.Input.Buttons!=Button::Guard || P.Combat.GuardStart!=R.S.Tick)
			return Fail(TEXT("guard cancels even a conflicting held and buffered attack"));
		R.Send(); R.AdvanceTicks(85);
		if (R.Count(TEXT("swing")) || R.Count(TEXT("loose")) || P.Stamina!=P.MaxStamina)
			return Fail(TEXT("release after cancel is harmless"));
		R.Send(Button::HeavyHold);
		R.Send(Button::CancelCharge|Button::Dodge);
		if (P.Action!=TEXT("dodge") || R.Count(TEXT("dodge"))!=1 || R.Count(TEXT("swing"),Heavy))
			return Fail(TEXT("immediate dodge from charge"));
		R.AdvanceTicks(64);
		R.Send(Button::HeavyHold); R.Send();
		const int32 Committed=P.ActionTick;
		R.Send(Button::CancelCharge);
		if (P.Action!=Heavy || P.ActionTick!=Committed) return Fail(TEXT("committed swing cannot be cancelled"));
	}
	{
		FRange R;
		auto& P=R.Hero();
		R.Send(Button::Light|Button::HeavyHold);
		if (P.Combat.DeferredCost<=0) return Fail(TEXT("tentative mouse light"));
		P.FrozenUntil=R.S.Tick+8;
		R.Send(Button::CancelCharge|Button::Dodge);
		R.Send();
		if (P.Combat.DeferredCost || P.Action!=TEXT("locomotion")) return Fail(TEXT("cancel during hit stop"));
		R.AdvanceTicks(48);
		if (R.Foe().Hp!=R.Foe().MaxHp || R.Count(TEXT("dodge"))!=1 || R.Count(TEXT("hit")))
			return Fail(TEXT("frozen light never lands or spends stamina on release"));
		R.Send(Button::HeavyHold); P.Stamina=0;
		R.Send(Button::CancelCharge|Button::Dodge);
		if (P.Action==TEXT("charge") || P.Charge || R.Count(TEXT("dodge"))!=1)
			return Fail(TEXT("insufficient dodge stamina still cancels"));
	}
	{
		FRange R;
		auto& P=R.Hero();
		R.Send(Button::HeavyHold);
		Hurt(R.S,P,500,&R.Foe());
		Revive(R.S,P); R.AdvanceTicks(1); R.Send(); R.AdvanceTicks(44);
		if (P.Action==TEXT("charge") || R.Count(TEXT("swing")) || R.Count(TEXT("hit")))
			return Fail(TEXT("a rescue cannot rearm the previous held charge"));
	}
	for (int32 Context=0;Context<4;++Context)
	{
		const bool Gentle=Context==1 || Context==2;
		const auto Configure=[Context](FVigilSim& S)
		{
			S.GentleTiming=Context!=0;
			S.Online=Context==3;
			if (Context==2) S.Practice=TEXT("practice_post");
		};
		for (int32 TalentIndex=0;TalentIndex<3;++TalentIndex)
		{
			// Independent reference boundaries at 60 Hz, including 175 ms (10.5).
			static constexpr int32 Windows[2][3]={{8,13,11},{13,19,16}};
			const int32 Window=Windows[Gentle ? 1 : 0][TalentIndex];
			for (int32 Age=Window-1;Age<=Window;++Age)
			{
				FRange R;
				auto& P=R.Hero(); Configure(R.S);
				if (TalentIndex) P.Build.Talents.Add(TalentIndex==1 ? TEXT("clear_eye") : TEXT("quick_parry"));
				R.Send(Button::Guard); R.AdvanceTicks(Age);
				const FName W=Hit(R.S,R.Foe(),P,TEXT("overhead"),14,0,UE_PI);
				if (W!=(Age<Window ? TEXT("perfect") : TEXT("guarded")))
				{
					Error=FString::Printf(TEXT("Guard boundary context=%d talent=%d age=%d expected window=%d actual age=%d scale=%.5f perfect=%d guarded=%d solo=%d gentle=%d"),
						Context,TalentIndex,Age,Window,R.S.Tick-P.Combat.GuardStart,P.Build.PerfectWindow,
						int32(W==TEXT("perfect")),int32(W==TEXT("guarded")),int32(!R.S.Online),int32(R.S.GentleTiming));
					return false;
				}
			}
		}
		for (int32 Age : {9,10,14,15,16,17})
		{
			FRange R(TEXT("toxotes"));
			auto& P=R.Hero(); Configure(R.S);
			R.Send(Button::Dodge); R.AdvanceTicks(Age);
			Hit(R.S,R.Foe(),P,TEXT("overhead"),14,0,UE_PI);
			if ((P.Hp==P.MaxHp)!=(Age<17) || P.Combat.bNextCrit!=(Age<(Gentle ? 15 : 10)))
				return Fail(TEXT("last moment dodge bonus never prolongs invulnerability"));
		}
	}
	for (int32 J=0;J<12;++J)
	{
		FRange R;
		auto& P=R.Hero();
		P.X=Lamps[J].X; P.Z=Lamps[J].Z;
		auto& Ally=R.AddHero(TEXT("melodos"),P.X+.5f,P.Z);
		Hurt(R.S,Ally,500,&R.Foe());
		R.S.Lamps=0;
		R.Send(Use((J+1)%12+1));
		if (R.S.Lamps || Ally.ReviveProgress || P.Input.Buttons) return Fail(TEXT("wrong lamp cannot redirect"));
		R.Send(Use(J+1)); R.AdvanceTicks(3);
		if (R.S.Lamps!=(1<<J) || Ally.ReviveProgress || P.Input.Buttons)
			return Fail(TEXT("only the selected lamp lights"));
	}
	{
		FRange R;
		R.S.Online=true;
		auto& P=R.Hero();
		P.X=Lamps[3].X; P.Z=Lamps[3].Z;
		auto& First=R.AddHero(TEXT("toxotes"),P.X+.5f,P.Z);
		auto& Second=R.AddHero(TEXT("melodos"),P.X-1,P.Z);
		Hurt(R.S,First,500,&R.Foe()); Hurt(R.S,Second,500,&R.Foe());
		R.S.Lamps=0;
		for (int32 Name : {0xfffff,12+P.Id,12+R.Foe().Id})
		{
			R.Send(Use(Name));
			if (P.Input.Buttons || First.ReviveProgress || Second.ReviveProgress || R.S.Lamps)
				return Fail(TEXT("invalid and unrelated interaction targets are discarded"));
		}
		R.Send(Use(12+Second.Id)|Button::Guard);
		if (P.Action!=TEXT("guard") || Second.ReviveProgress || (P.Input.Buttons&Button::Interact))
			return Fail(TEXT("defensive input ends the tagged use"));
		R.Send(Use(12+Second.Id));
		Hurt(R.S,P,500,&R.Foe()); Revive(R.S,P); R.AdvanceTicks(4);
		if (Second.ReviveProgress || (P.Input.Buttons&Button::Interact))
			return Fail(TEXT("falling clears the tagged rescue"));
		R.S.Events.Reset();
		R.Send(Use(12+Second.Id)); R.AdvanceTicks(29);
		if (First.ReviveProgress || Second.ReviveProgress<=0 || R.S.Lamps)
			return Fail(TEXT("only selected rescuer target progresses"));
		Second.X=P.X+2.01f;
		R.AdvanceTicks(1); Second.X=P.X-1; R.AdvanceTicks(3);
		if (P.Input.Buttons || First.ReviveProgress || Second.ReviveProgress || R.S.Lamps)
			return Fail(TEXT("leaving arm's reach clears the use through a later return"));
		R.Send(Use(12+Second.Id)); R.AdvanceTicks(182);
		if (!Second.Live() || First.ReviveProgress || R.Count(TEXT("revived"))!=1 || P.Input.Buttons || R.S.Lamps)
			return Fail(TEXT("completed revive cannot transfer to a nearby ally or lamp"));
		First.DownUntil=R.S.Tick+1;
		R.Send(Use(12+First.Id));
		if (P.Input.Buttons || First.ReviveProgress || R.S.Lamps) return Fail(TEXT("bleedout expires before a new hold"));
	}
	{
		FRange R;
		auto& P=R.Hero();
		P.X=9.62f; P.Z=17.4f;
		auto& Ally=R.AddHero(TEXT("toxotes"),11.58f,17.4f);
		Hurt(R.S,Ally,500,&R.Foe()); R.Send(Use(12+Ally.Id));
		if (P.Input.Buttons || Ally.ReviveProgress) return Fail(TEXT("column blocks a rescue inside two metres"));
	}
	{
		FRange R;
		R.S.Practice=TEXT("practice_post");
		R.S.Bodies.Reserve(128);
		auto& P=R.Hero();
		P.X=Lamps[3].X; P.Z=Lamps[3].Z;
		P.FrozenUntil=R.S.Tick+6;
		R.S.Lamps=0;
		FVigilInput Command;
		Command.Seq=1; Command.Buttons=Use(4);
		R.S.Input(P.Id,Command);
		R.S.Step();
		if (!(P.Input.Buttons&Button::Interact)) return Fail(TEXT("valid toggle held through hit stop"));
		P.X+=2.1f;
		R.S.Step();
		P.X-=2.1f;
		for (int32 J=0;J<6;++J) R.S.Step();
		if (P.Input.Buttons || R.S.Lamps) return Fail(TEXT("host revalidates use before thaw"));
	}
	return true;
}
