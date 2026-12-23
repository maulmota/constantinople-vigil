// A locked lamp and a nearby downed player are independent objectives.
// No AI step is needed to exercise the authoritative interaction gates.
static bool CheckKeeperAccess(FString& Error)
{
	const auto Fail=[&Error](const TCHAR* What)
	{
		Error=FString::Printf(TEXT("Keeper access failed at %s"),What);
		return false;
	};
	const auto Use=[](int32 Id){return Button::Interact|(Id<<Button::InteractTargetShift);};
	for (int32 J=0;J<12;++J)
	{
		FRange R;
		auto& S=R.S;
		auto& P=R.Hero(); auto& Boss=R.Foe();
		S.Boss=true; S.Online=(J&1)!=0;
		S.Lamps=0;
		const int32 K=(J+7)%12;
		const int32 Third=(J+2)%12;
		Boss.Kind=TEXT("keeper");
		Boss.Variant=(J+1)|((K+1)<<4)|(3<<8);
		P.X=Lamps[J].X; P.Z=Lamps[J].Z; P.Hp=1;
		R.Send(Button::Interact);
		if (S.Lamps || P.Hp!=1) return Fail(TEXT("ordinary hold cannot steal the first name"));
		R.Send(Use(J+1));
		if (S.Lamps || P.Input.Buttons) return Fail(TEXT("a forbidden toggle is discarded"));
		P.X=Lamps[K].X; P.Z=Lamps[K].Z;
		R.Send(Button::Interact); R.Send(Use(K+1));
		if (S.Lamps || P.Input.Buttons) return Fail(TEXT("both lamps obey their independent locks"));
		P.X=Lamps[Third].X; P.Z=Lamps[Third].Z;
		R.Send(Use(Third+1));
		if (S.Lamps!=(1<<Third)) return Fail(TEXT("unrelated lamps remain usable"));
		Boss.Variant&=~(1<<8);
		P.X=Lamps[J].X; P.Z=Lamps[J].Z;
		R.Send(Button::Interact);
		if (S.Lamps!=((1<<Third)|(1<<J))) return Fail(TEXT("returning one name frees only its own socket"));
		P.X=Lamps[K].X; P.Z=Lamps[K].Z;
		R.Send(Button::Interact);
		if (S.Lamps&(1<<K)) return Fail(TEXT("second name still outstanding"));
		Boss.Hp=0;
		R.Send(Use(K+1));
		if (!(S.Lamps&(1<<K))) return Fail(TEXT("dead keeper cannot leave an orphaned lock"));
	}
	for (bool Tagged : {false,true})
	{
		FRange R;
		auto& P=R.Hero(); auto& Boss=R.Foe();
		R.S.Boss=R.S.Online=true;
		Boss.Kind=TEXT("keeper"); Boss.Variant=7|(1<<8);
		P.X=Lamps[6].X; P.Z=Lamps[6].Z; P.Hp=1;
		auto& Ally=R.AddHero(TEXT("toxotes"),P.X,P.Z+.75f);
		Hurt(R.S,Ally,500,&Boss);
		R.S.Lamps&=~(1<<6);
		R.Send(Tagged ? Use(Ally.Id+12) : Button::Interact);
		R.AdvanceTicks(179);
		if (!Ally.Live() || P.Hp!=1 || R.Count(TEXT("revived"))!=1 || (R.S.Lamps&(1<<6)))
			return Fail(TEXT("the last rescuer may help on a locked socket"));
	}
	{
		FRange R;
		auto& P=R.Hero(); auto& Boss=R.Foe();
		R.S.Boss=true;
		Boss.Kind=TEXT("keeper"); Boss.Variant=4;
		P.X=Lamps[3].X; P.Z=Lamps[3].Z;
		R.S.Lamps=0;
		P.FrozenUntil=R.S.Tick+6;
		FVigilInput Intent;
		Intent.Seq=57; Intent.Buttons=Use(4);
		R.S.Input(P.Id,Intent);
		R.AdvanceTicks(1);
		Boss.Variant|=1<<8;
		R.AdvanceTicks(1);
		Boss.Variant&=~(1<<8);
		for (int32 J=0;J<10;++J)
		{
			R.S.Input(P.Id,Intent);
			R.AdvanceTicks(1);
		}
		if (P.Input.Buttons || R.S.Lamps) return Fail(TEXT("a new lock cancels a frozen toggle before thaw"));
		R.Send(Use(4));
		if (R.S.Lamps!=8) return Fail(TEXT("new press works after release"));
		const FVigilInput Hold{156,0,0,0,Button::Interact,0};
		R.S.Lamps=0; Boss.Variant|=1<<8;
		R.S.Input(P.Id,Hold); R.AdvanceTicks(1);
		Boss.Variant&=~(1<<8);
		R.S.Input(P.Id,Hold); R.AdvanceTicks(1);
		if (R.S.Lamps!=8) return Fail(TEXT("ordinary untagged hold stays active"));
	}
	return true;
}
