// Included only by the combat reference in a development build. All expected
// values come from a recording of the original rules, never from this player.
namespace VigilCombat::Detail
{
using FEdgeReport=void (*)(const FString&, int32, const TCHAR*, const FString&, const FString&);

static bool EdgeContact(FVigilSim& S, FVigilBody& P, FVigilBody& B, FName Move, float Angle)
{
	if (Move==TEXT("-")) return true;
	if (Move==TEXT("overhead") || Move==TEXT("double"))
	{
		Hit(S,B,P,TEXT("overhead"),14,0,Angle);
		if (Move==TEXT("double")) Hit(S,B,P,TEXT("overhead"),14,0,Angle);
	}
	else if (Move==TEXT("chain_1")) Hit(S,B,P,Move,20,0,Angle);
	else if (Move==TEXT("stomp")) Hit(S,B,P,Move,24,0,Angle,true);
	else if (Move==TEXT("arrow")) Hit(S,B,P,Move,13,0,Angle,false,true,0,0,1.15f,TEXT("fire"));
	else if (Move==TEXT("soaked") || Move==TEXT("burning") || Move==TEXT("bleeding")) VigilCombat::Apply(S,P,Move,B.Id);
	else if (Move==TEXT("gilded") || Move==TEXT("rung")) VigilCombat::Apply(S,B,Move,P.Id);
	else if (Move==TEXT("wet_enemy")) VigilCombat::Apply(S,B,TEXT("soaked"),P.Id);
	else if (Move==TEXT("fire_enemy")) VigilCombat::Apply(S,B,TEXT("burning"),P.Id);
	else if (Move==TEXT("steam_enemy")) { VigilCombat::Apply(S,B,TEXT("soaked"),P.Id); VigilCombat::Apply(S,B,TEXT("burning"),P.Id); }
	else if (Move==TEXT("soak_fire")) { VigilCombat::Apply(S,P,TEXT("soaked"),B.Id); VigilCombat::Apply(S,P,TEXT("burning"),B.Id); }
	else if (Move==TEXT("stagger")) KnockDown(S,B);
	else return false;
	return true;
}

static bool CheckReferenceEdges(const FString& Path,FString& Result,FEdgeReport Report=nullptr,int32 ExpectedCases=538)
{
	static const TCHAR* const Names[]={
		TEXT("actionTick"),TEXT("windup"),TEXT("active"),TEXT("recovery"),TEXT("x"),TEXT("z"),
		TEXT("vx"),TEXT("vz"),TEXT("yaw"),TEXT("stamina"),TEXT("charge"),TEXT("fervour"),
		TEXT("shield"),TEXT("flasks"),TEXT("combo"),TEXT("hp"),TEXT("shots"),TEXT("targetHP"),
		TEXT("hits"),TEXT("zones"),TEXT("conditions"),TEXT("targetConditions"),TEXT("stagger"),TEXT("guarding"),
		TEXT("freeze"),TEXT("otherFreeze"),TEXT("grace"),TEXT("qReady"),TEXT("eReady"),TEXT("rReady"),
		TEXT("lamps"),TEXT("targetX"),TEXT("targetZ"),TEXT("reserved"),TEXT("executions"),TEXT("auxHP"),
		TEXT("auxConditions"),TEXT("allyHP"),TEXT("revive"),TEXT("revived"),TEXT("swing"),TEXT("loose"),
		TEXT("land"),TEXT("damage"),TEXT("critical"),TEXT("breaks"),TEXT("perfectDodges"),TEXT("projectileX"),
		TEXT("projectileY"),TEXT("projectileZ"),TEXT("projectileVx"),TEXT("projectileVy"),TEXT("projectileVz"),TEXT("power"),
		TEXT("regenAt"),TEXT("targetActive"),TEXT("targetRecovery"),TEXT("targetWindup"),TEXT("targetTick"),TEXT("reviveGrace"),
		TEXT("deferred"),TEXT("hitX"),TEXT("hitZ"),TEXT("flood"),TEXT("fieldX"),TEXT("fieldZ")
	};
	TArray<FString> Lines,V;
	if (!FFileHelper::LoadFileToStringArray(Lines,*Path) || Lines.IsEmpty() ||
		Lines[0].ParseIntoArray(V,TEXT("\t"),false)!=2 || V[0]!=TEXT("v1") || FCString::Atoi(*V[1])!=ExpectedCases)
	{
		Result=FString::Printf(TEXT("Missing or invalid %s. Run Tools/Combat/Reference.mts."),*Path);
		return false;
	}
	const int32 Cases=FCString::Atoi(*V[1]);
	const auto Int=[&V](int32 K){return FCString::Atoi(*V[K]);};
	const auto Num=[&V](int32 K){return FCString::Atof(*V[K]);};
	int32 Current=1, Differences=0, Frames=0;
	FString First;
	const auto Invalid=[&](){
		Result=FString::Printf(TEXT("Invalid combat edge reference near line %d"),Current);
		return false;
	};
	for (int32 Index=0; Index<Cases; ++Index)
	{
		if (!Lines.IsValidIndex(Current) || Lines[Current++].ParseIntoArray(V,TEXT("\t"),false)!=25) return Invalid();
		const FString Mode=V[0]+TEXT("/")+V[1];
		const int32 Count=Int(2);
		if (Count<=0 || Count>Lines.Num()-Current) return Invalid();
		FVigilSim S;
		S.Rng.Initialize(7); S.Phase=TEXT("wave"); S.Difficulty=TEXT("dusk");
		S.State=FName(*V[3]); S.Lamps=Int(19); S.Freeze=Num(23);
		S.Wave=S.Waves=1;
		S.Bodies.Reserve(128);
		FVigilBuild Build;
		Build.Hero=FName(*V[0]); Build.CritChance=0;
		auto& P=S.AddHero(Build,V[0]);
		P.PrevX=P.X=Num(4); P.PrevZ=P.Z=Num(5); P.Yaw=Num(6); P.Hp=Num(7);
		P.Stamina=Num(8); P.Fervour=Num(9); P.Combat.Regen=Int(10);
		P.Combo=Int(20); P.Combat.Chain=Int(21);
		const int32 Stationary=Int(24);
		if (Stationary<0 || Stationary>5) return Invalid();
		const auto Target=[&S,Stationary](float X,float Z)->FVigilBody&{
			auto& T=S.Spawn(Stationary ? TEXT("bronze_sentinel") : TEXT("drowned_oarsman"),X,Z);
			T.MaxHp=T.Hp=T.MaxStagger=1000;
			T.Act(0,TEXT("idle"),100000);
			return T;
		};
		auto& B=Target(Num(11),Num(12));
		auto* Aux=Int(13) ? &Target(Num(14),Num(15)) : nullptr;
		FVigilBody* Companion=nullptr;
		if (Int(16))
		{
			Build.Hero=TEXT("martim");
			Companion=&S.AddHero(Build,TEXT("helper"));
			Companion->PrevX=Companion->X=Num(17); Companion->PrevZ=Companion->Z=Num(18);
			Companion->Hp=0; Companion->DownUntil=1800; Companion->Act(0,TEXT("down"));
			// The range does not enter the host party setup. Mirror a
			// co-op down rather than triggering the solo automatic revival.
			Companion->SecondWind=false;
		}
		if (Int(22)) KnockDown(S,B);
		if (Stationary)
		{
			const auto& W=Weapon(P.Kind);
			const auto& Move=Stationary<=3 ? W.Light[Stationary-1] : Stationary==4 ? W.Heavy : W.Close;
			P.Act(1-Move.Windup,Move.Id,Move.Windup,Move.Active,Move.Recovery);
		}
		int32 Hits=0;
		for (int32 I=1; I<=Count; ++I)
		{
			if (Lines[Current++].ParseIntoArray(V,TEXT("\t"),false)!=12+int32(UE_ARRAY_COUNT(Names)) || Int(0)!=I) return Invalid();
			if (!B.Combat.ExecutionOwner && B.Action!=TEXT("staggered") && B.Action!=TEXT("executed"))
				B.Act(S.Tick,TEXT("idle"),100000);
			if (Aux) Aux->Act(S.Tick,TEXT("idle"),100000);
			FVigilInput In;
			In.Seq=I; In.Buttons=Int(1); In.Mx=Num(2); In.Mz=Num(3); In.Aim=Num(4);
			In.LockId=Int(5)==1 ? B.Id : Int(5)==2 && Aux ? Aux->Id : 0;
			S.Events.Reset();
			if (In.Buttons>=0) S.Input(P.Id,In);
			S.Step();
			if (S.Tick!=I || !EdgeContact(S,P,B,FName(*V[6]),Num(7))) return Invalid();
			++Frames;
			int32 Swings=0,Releases=0,Lands=0,Revives=0,Criticals=0,Breaks=0,Dodges=0;
			float Damage=0;
			const FVigilEvent* Blow=nullptr;
			for (const auto& E:S.Events)
			{
				if (E.Type==TEXT("hit"))
				{
					if (!Blow) Blow=&E;
					++Hits; Damage+=E.Damage; Criticals+=int32(E.Crit);
				}
				else if (E.Type==TEXT("revived")) ++Revives;
				else if (E.Type==TEXT("swing")) ++Swings;
				else if (E.Type==TEXT("loose")) ++Releases;
				else if (E.Type==TEXT("land")) ++Lands;
				else if (E.Type==TEXT("guardBreak")) ++Breaks;
				else if (E.Type==TEXT("perfectDodge")) ++Dodges;
			}
			const auto* Shot=S.Shots.IsEmpty() ? nullptr : &S.Shots[0];
			const auto* Placed=S.Fields.FindByPredicate([](const FVigilField& Field){
				return Field.Kind==TEXT("rain") || Field.Kind==TEXT("oil") || Field.Kind==TEXT("dome");
			});
			const auto Difference=[&](const TCHAR* What, const FString& Expected, const FString& Actual){
				if (Report) Report(Mode,I,What,Expected,Actual);
				if (!Differences++) First=FString::Printf(TEXT("%s tick %d %s %s expected %s"),*Mode,I,What,*Actual,*Expected);
			};
			auto Label=[&](int32 Column, const TCHAR* What, FName Actual){
				if (Actual!=FName(*V[Column])) Difference(What,V[Column],Actual.ToString());
			};
			Label(8,TEXT("action"),P.Action);
			Label(9,TEXT("targetAction"),B.Action);
			Label(10,TEXT("hitWeight"),Blow ? Blow->Weight : FName(TEXT("-")));
			Label(11,TEXT("projectile"),Shot ? Shot->Kind : FName(TEXT("-")));
			const auto& C=P.Combat;
			const float Data[]={
				float(P.ActionTick),float(P.Windup),float(P.Active),float(P.Recovery),P.X,P.Z,P.Vx,P.Vz,P.Yaw,
				P.Stamina,P.Charge,P.Fervour,P.Shield,float(P.Flasks),float(P.Combo),P.Hp,float(S.Shots.Num()),
				B.Hp,float(Hits),float(S.Fields.Num()),float(P.Conditions),float(B.Conditions),B.Stagger,
				float(Guarding(P)),float(P.FrozenUntil),float(B.FrozenUntil),float(C.Grace),
				float(P.Cooldowns[0]),float(P.Cooldowns[1]),float(P.Cooldowns[2]),float(S.Lamps),B.X,B.Z,
				float(B.Combat.ExecutionOwner!=0),float(C.Executions),Aux ? Aux->Hp : 0.f,float(Aux ? Aux->Conditions : 0),
				Companion ? Companion->Hp : 0.f,Companion ? Companion->ReviveProgress : 0.f,float(Revives),float(Swings),float(Releases),
				float(Lands),Damage,float(Criticals),float(Breaks),float(Dodges),
				Shot ? Shot->X : 0.f,Shot ? Shot->Y : 0.f,Shot ? Shot->Z : 0.f,
				Shot ? Shot->Vx : 0.f,Shot ? Shot->Vy : 0.f,Shot ? Shot->Vz : 0.f,Shot ? Shot->Power : 0.f,
				float(C.Regen),float(B.Active),float(B.Recovery),float(B.Windup),float(B.ActionTick),
				float(Companion ? Companion->Combat.Grace : 0),float(C.bHeld && C.DeferredCost>0),
				Blow ? Blow->X : 0.f,Blow ? Blow->Z : 0.f,S.Flood,
				Placed ? Placed->X : 0.f,Placed ? Placed->Z : 0.f
			};
			static_assert(UE_ARRAY_COUNT(Names)==UE_ARRAY_COUNT(Data));
			for (int32 K=0; K<int32(UE_ARRAY_COUNT(Data)); ++K)
			{
				const float Expected=Num(K+12);
				const float D=K==8 ? Delta(Data[K]-Expected) : Data[K]-Expected;
				if (FMath::IsFinite(D) && FMath::Abs(D)<.001f) continue;
				Difference(Names[K],V[K+12],FString::Printf(TEXT("%.8g"),Data[K]));
			}
		}
	}
	if (Current!=Lines.Num()) return Invalid();
	Result=FString::Printf(TEXT("Three.js edges, %d cases, %d frames, %d differences in %d fields %s"),
		Cases,Frames,Differences,Frames*(4+int32(UE_ARRAY_COUNT(Names))),*First);
	return Differences==0;
}
} // namespace VigilCombat::Detail
