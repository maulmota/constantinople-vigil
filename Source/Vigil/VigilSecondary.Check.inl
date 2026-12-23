// The burning victim always shows its death burst. A boon that lands the
// killing blow cannot turn that cue into another area-damage event.
static bool CheckSecondary(FString& Error)
{
	const auto Fail=[&Error](const TCHAR* Test)
	{
		Error=FString::Printf(TEXT("Boon damage failed at %s"),Test);
		return false;
	};
	const auto Flame=[](FVigilBody& P)
	{
		P.Boons={TEXT("ember_step"),TEXT("lit_edge"),TEXT("kindling")};
	};
	const auto Ash=[](const FVigilSim& S,int32 Owner)
	{
		int32 Count=0;
		for (const auto& E : S.Events)
			if (E.Type==TEXT("impact") && E.Material==TEXT("ash") && E.By==Owner && E.Radius==2.6f) ++Count;
		return Count;
	};
	{
		// A real first wave supplies six 55-health oarsmen and a 60 XP pool.
		// The third stands in range only of the second man's death burst.
		FVigilSim S;
		S.Reset(117,TEXT("gilded"),TEXT("dusk"));
		FVigilBuild Build; Build.Hero=TEXT("martim"); Build.CritChance=0;
		const int32 Owner=S.AddHero(Build,TEXT("Martim")).Id;
		S.Start();
		for (int32 I=0; I<181 && S.Phase!=TEXT("wave"); ++I) S.Step();
		if (S.Bodies.Num()<4) return Fail(TEXT("seeded first wave"));
		auto& P=*S.Find(Owner); Flame(P);
		auto& A=S.Bodies[1]; auto& B=S.Bodies[2]; auto& C=S.Bodies[3];
		for (int32 I=1; I<=3; ++I)
		{
			auto& Target=S.Bodies[I];
			Target.Act(S.Tick,TEXT("idle"));
			Target.X=Target.PrevX=(I-1)*1.7f; Target.Z=Target.PrevZ=2;
			Apply(S,Target,TEXT("burning"),P.Id);
		}
		A.Hp=17; B.Hp=23; C.Hp=22;
		FImpact Thrust{TEXT("thrust_1"),18,6,0}; Thrust.bWeapon=true;
		Connect(S,P,A,Thrust);
		if (A.Live() || B.Live() || C.Hp!=22 || A.Killer!=P.Kind || B.Killer!=P.Kind ||
			A.DeathTick!=S.Tick || B.DeathTick!=S.Tick || Ash(S,P.Id)!=2)
			return Fail(TEXT("one damaging burst, two death visuals, no third kill"));
		int32 FireKills=0;
		for (const auto& E:S.Events)
			if (E.Type==TEXT("tickDamage") && E.Element==TEXT("fire") && E.By==Owner &&
				E.Target==B.Id && E.Damage==25 && E.Killed) ++FireKills;
		if (FireKills!=1) return Fail(TEXT("single credited explosion kill"));
		S.Step(); S.Step();
		if (!A.Paid || !B.Paid || C.Paid || P.Experience!=20) return Fail(TEXT("two kills paid exactly once"));
	}
	for (const FName Move : {FName(TEXT("starfall")),FName(TEXT("clear_pane")),FName(TEXT("water_echo"))})
	{
		FRange R;
		auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		auto& Nearby=R.Target(2,B.Z); Nearby.Hp=44;
		Flame(P);
		Apply(S,B,TEXT("burning"),P.Id);
		Apply(S,B,TEXT("gilded"),P.Id);
		Apply(S,B,TEXT("rung"),P.Id);
		B.Hp=4;
		FImpact H{Move,Move==TEXT("water_echo") ? 12.f : 5.f,0,0};
		H.bRanged=true;
		Connect(S,P,B,H);
		const auto* E=R.Event(TEXT("hit"),Move);
		if (!E || !E->Killed || E->By!=P.Id || E->Target!=B.Id || B.Killer!=P.Kind || B.Live() ||
			Nearby.Hp!=44 || R.Count(TEXT("shatter")) || Ash(S,P.Id)!=1)
			return Fail(TEXT("Water and Glass kills carry credit, with no follow-up gold or Flame damage"));
	}
	{
		FRange R;
		auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		auto& Near=R.Target(1.8f,B.Z); auto& Far=R.Target(3.6f,B.Z);
		Flame(P); Near.Hp=34; Far.Hp=48;
		Apply(S,Near,TEXT("burning"),P.Id);
		Apply(S,B,TEXT("gilded"),P.Id);
		FImpact Heavy{TEXT("heavy"),36,28,0}; Heavy.bHeavy=Heavy.bWeapon=true;
		Connect(S,P,B,Heavy);
		if (Near.Live() || Near.Killer!=P.Kind || Far.Hp!=48 || Ash(S,P.Id)!=1 || R.Count(TEXT("shatter"))!=1)
			return Fail(TEXT("shatter cannot chain a damaging explosion"));
	}
	{
		FRange R(TEXT("martim"),6);
		auto& S=R.S; auto& P=R.Hero();
		auto& Near=R.Target(1.7f,1); auto& Far=R.Target(3.8f,1);
		Flame(P); P.Boons.Add(TEXT("aftersound"));
		Near.Hp=12; Far.Hp=52;
		Apply(S,Near,TEXT("burning"),P.Id);
		R.Send(Button::HeavyHold); R.AdvanceTicks(54); R.Send(); R.AdvanceTicks(P.Windup);
		if (Near.Live() || Near.Killer!=P.Kind || Far.Hp!=52 || Ash(S,P.Id)!=1)
			return Fail(TEXT("a charged Aftersound hit stops at its own radius"));
	}
	{
		FRange R(TEXT("martim"),.9f);
		auto& S=R.S; auto& P=R.Hero(); auto& B=R.Foe();
		auto& Far=R.Target(1.9f,.9f);
		Flame(P); B.Hp=7; Far.Hp=48;
		Apply(S,B,TEXT("burning"),P.Id);
		R.Send(Button::Dodge,0,1); R.AdvanceTicks(1);
		if (B.Live() || B.Killer!=P.Kind || Far.Hp!=48 || Ash(S,P.Id)!=1)
			return Fail(TEXT("Ember Step applies only its own ground damage"));
	}
	return true;
}
