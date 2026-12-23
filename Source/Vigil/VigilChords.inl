// Included in VigilCombat::Detail, where both melee and projectile contacts
// converge. Timers belong to the attacker or defender, never the whole party.
static bool Secondary(FName Move)
{
	return Move==TEXT("water_echo") || Move==TEXT("undertow_echo") ||
		Move==TEXT("starfall") || Move==TEXT("clear_pane") || Move==TEXT("aftersound") || Move==TEXT("hot_wine");
}

static bool Shardseek(const FVigilBody& P)
{
	return VigilDeck::Chord(P,TEXT("glass"));
}

static const FVigilBody* GlassTarget(const FVigilSim& S, const FVigilBody& P, float X, float Z,
	bool Seek, int32 Exclude=0)
{
	const FVigilBody* Best=nullptr;
	float BestHealth=MAX_flt, BestRange=MAX_flt;
	for (const auto& B : S.Bodies)
	{
		if (B.Id==Exclude || B.IsHero()==P.IsHero() || !Available(B) || B.Combat.ExecutionOwner ||
			(B.Conditions&Condition::Invulnerable)) continue;
		const float Range=Sq(B.X-X)+Sq(B.Z-Z);
		if (Range>100 || S.Blocked(X,Z,B.X,B.Z)) continue;
		const float Health=Seek ? B.Hp/FMath::Max(1.f,B.MaxHp) : 0;
		if (Health>BestHealth || (Health==BestHealth && Range>=BestRange)) continue;
		Best=&B; BestHealth=Health; BestRange=Range;
	}
	return Best;
}

static void GlassVolley(FVigilSim& S, FVigilBody& P, FVigilBody& Other, bool Parry)
{
	const FName Move=Parry ? TEXT("clear_pane") : TEXT("starfall");
	int32& Ready=Parry ? P.Combat.PaneReady : P.Combat.StarfallReady;
	if (S.Tick<Ready || !P.Live()) return;
	const bool Single=!Parry && !Boon(P,TEXT("starfall")) && !Boon(P,TEXT("clear_pane")) && Shardseek(P);
	if (!Single && !Boon(P,Move)) return;
	Ready=S.Tick+(Parry ? 120 : 60);
	const bool Seek=Shardseek(P);
	const int32 Count=Parry ? 3 : Single ? 1 : 2;
	float X=Parry ? P.X : Other.X, Z=Parry ? P.Z : Other.Z;
	const auto* B=GlassTarget(S,P,X,Z,Seek,Parry || Seek ? 0 : Other.Id);
	if (!Parry && (!B || B->Id==Other.Id) && Other.Live())
	{
		// A lone foe still has a counterplay window. Start on the near
		// side of the impact, clear of its body, and fly back into it.
		const float D=Dist(P,Other);
		const float Offset=FMath::Min(D,Other.Radius+1.6f)/FMath::Max(.001f,D);
		const float AX=X+(P.X-X)*Offset, AZ=Z+(P.Z-Z)*Offset;
		if (!S.Blocked(X,Z,AX,AZ)) { X=AX; Z=AZ; B=&Other; }
	}
	const FMove M=FMove(Move,1,1,1,0,0,P.IsHero() ? 5.f : 3.f,0)
		.Launch(TEXT("glass_shard"),18,.13f,10).Home(Seek && B ? 270.f : 0.f).Magic(TEXT("glass"));
	const float Angle=B ? FMath::Atan2(B->X-X,B->Z-Z) : Parry ? Yaw(P,Other) : Yaw(P,Other)+UE_PI;
	for (int32 I=0; I<Count; ++I)
	{
		const float Fan=Seek ? 14.f : 5.f;
		EmitShot(S,P,M,Angle+(I-(Count-1)*.5f)*Fan*Rad,Seek && B ? B->Id : 0,X,Z,false);
		auto& C=S.Shots.Last().Combat;
		C.bCrit=false;
		// Shards meant for a neighbour must escape the original body.
		if (!Parry && B && B->Id!=Other.Id) C.Struck.Add(Other.Id);
	}
}

static void CoolBlood(FVigilSim& S, FVigilBody& A)
{
	if (S.Tick<A.Combat.CoolBloodReady || A.Stamina>=A.MaxStamina || !Boon(A,TEXT("cool_blood"))) return;
	const float Grant=FMath::Min(8.f,A.MaxStamina-A.Stamina);
	A.Stamina+=Grant; A.Combat.CoolBloodReady=S.Tick+120;
	auto& E=S.Emit(TEXT("impact"),A.Id,A.Id);
	E.Move=TEXT("cool_blood"); E.Amount=Grant; E.Element=E.Material=TEXT("water");
	E.X=A.X; E.Z=A.Z; E.Radius=A.Radius;
}

static void Undertow(FVigilSim& S, FVigilBody& A, FVigilBody& B)
{
	const bool bPull=Boon(A,TEXT("undertow"));
	if (bPull && B.Live())
	{
		Apply(S,B,TEXT("soaked"),A.Id);
		if (!B.IsBoss() && !VigilEnemies::Locked(B,S.Tick))
		{
			const float D=Dist(A,B);
			const float Distance=FMath::Clamp(D-A.Radius-B.Radius,0.f,1.2f);
			const float Pull=Distance*(1-PushDecay)*Vigil::Rate/FMath::Max(.001f,D);
			B.Combat.PushX=(A.X-B.X)*Pull; B.Combat.PushZ=(A.Z-B.Z)*Pull;
		}
	}
	const bool Regional=B.Kind==TEXT("quadriga") && B.Enemy.ImpactRegion>=0;
	const float X=Regional ? B.Enemy.ImpactX : B.X, Z=Regional ? B.Enemy.ImpactZ : B.Z;
	if (bPull)
	{
		auto& E=S.Emit(TEXT("impact"),A.Id,B.Id);
		E.Move=TEXT("undertow"); E.Element=E.Material=TEXT("water");
		E.X=X; E.Z=Z; E.Radius=B.Radius;
	}
	if (VigilDeck::Chord(A,TEXT("water")))
		Zone(S,A,TEXT("water_echo"),X,Z,2.2f,30);
}

void WaterEcho(FVigilSim& S, const FVigilField& F)
{
	auto* A=S.Find(F.By);
	if (!A || !A->IsHero() || !A->Live()) return;
	auto& E=S.Emit(TEXT("impact"),F.By);
	E.Id=F.Id; E.X=F.X; E.Z=F.Z; E.Radius=F.R;
	E.Move=TEXT("water_echo"); E.Element=E.Material=TEXT("water");
	TArray<int32,TInlineAllocator<24>> Targets;
	for (int32 I=0; I<S.Bodies.Num(); ++I)
	{
		const auto& B=S.Bodies[I];
		if (B.IsHero() || !Available(B) || B.Combat.ExecutionOwner || (B.Conditions&Condition::Invulnerable)) continue;
		if (B.Kind==TEXT("quadriga") ||
			(Sq(B.X-F.X)+Sq(B.Z-F.Z)<=Sq(F.R+B.Radius) && !S.Blocked(F.X,F.Z,B.X,B.Z))) Targets.Add(I);
	}
	Targets.Sort([&S,&F](int32 I,int32 J) {
		const auto& B=S.Bodies[I]; const auto& C=S.Bodies[J];
		const float D1=Sq(B.X-F.X)+Sq(B.Z-F.Z), D2=Sq(C.X-F.X)+Sq(C.Z-F.Z);
		return D1==D2 ? B.Id<C.Id : D1<D2;
	});
	int32 Count=0;
	for (int32 I : Targets)
	{
		auto& B=S.Bodies[I];
		if (B.Kind==TEXT("quadriga"))
		{
			FVigilBody Center;
			Center.X=Center.PrevX=F.X; Center.Z=Center.PrevZ=F.Z;
			if (!VigilEnemies::HitRegion(S,Center,B,TEXT("ring"),F.R,0,0,0)) continue;
		}
		FImpact H{TEXT("water_echo"),12,6,FMath::Atan2(B.X-F.X,B.Z-F.Z),TEXT("water")};
		H.bRanged=true; H.bSplash=true; H.Height=.4f;
		if (!Connect(S,*A,B,H).IsNone() && ++Count>=4) break;
	}
}
