// Included from VigilCombat::Detail. The host owns boon clocks and carries
// the original skill's activation tick through a projectile or delayed field.
static FVigilEvent& BoonImpact(FVigilSim& S, const FVigilBody& P, FName Move, FName Element,
	const FVigilBody* Target=nullptr, float Radius=0.f, float Amount=0.f)
{
	const auto& At=Target ? *Target : P;
	auto& E=S.Emit(TEXT("impact"),P.Id,Target ? Target->Id : 0);
	E.Move=Move; E.Element=E.Material=Element;
	E.X=At.X; E.Y=At.Y+At.Height*.6f; E.Z=At.Z; E.Radius=Radius; E.Amount=Amount;
	return E;
}

static bool Spare(const FVigilBody& P)
{
	return P.Kind==TEXT("kandelaptes") && Boon(P,TEXT("spare_oil"));
}

static int32 Recovery(const FVigilBody& P, int32 Slot)
{
	return Vigil::Ticks(float(Kit(P.Kind,P.Build.WeaponSet).Skills[Slot].CooldownMs));
}

static void RestoreOil(FVigilBody& P, int32 Start)
{
	auto& C=P.Combat;
	if (C.OilCharges>=2) return;
	++C.OilCharges;
	C.OilRecharge=C.OilCharges<2 ? Start+Recovery(P,0)-C.QueuedRefund : 0;
	C.BackwashCast[0]=C.QueuedOil;
	C.QueuedOil=C.QueuedRefund=0;
	P.Cooldowns[0]=0;
}

void RefreshOil(FVigilBody& P, int32 Tick)
{
	if (!Spare(P)) return;
	auto& C=P.Combat;
	// Picking up Spare Oil during an old recovery adds a single free
	// reserve, leaving the time owed for the first charge intact.
	if (C.OilCharges==2 && P.Cooldowns[0]>Tick)
	{
		C.OilCharges=1;
		C.OilRecharge=P.Cooldowns[0];
	}
	while (C.OilCharges<2 && C.OilRecharge<=Tick) RestoreOil(P,C.OilRecharge);
	P.Cooldowns[0]=C.OilCharges>0 ? 0 : C.OilRecharge;
}

static void RefundOil(FVigilSim& S, FVigilBody& P)
{
	auto& C=P.Combat;
	if (!Spare(P))
	{
		P.Cooldowns[0]=C.OilReady;
		C.BackwashCast[0]=0;
		return;
	}
	RefreshOil(P,S.Tick);
	// Only the newest reservation is cancelled. An earlier charge may
	// have returned during the windup, in which case both are ready.
	C.QueuedOil=C.QueuedRefund=0;
	if (C.OilCharges<2) ++C.OilCharges;
	if (C.OilCharges==2) C.OilRecharge=C.BackwashCast[0]=0;
	P.Cooldowns[0]=0;
}

void BeginSkill(FVigilSim& S, FVigilBody& P, int32 Index)
{
	auto& C=P.Combat;
	C.SkillStart=S.Tick;
	if (!Index && Spare(P))
	{
		if (C.OilCharges==2)
		{
			C.OilRecharge=S.Tick+Recovery(P,0);
			C.BackwashCast[0]=S.Tick;
		}
		else { C.QueuedOil=S.Tick; C.QueuedRefund=0; }
		--C.OilCharges;
		P.Cooldowns[0]=C.OilCharges ? 0 : C.OilRecharge;
	}
	else
	{
		C.BackwashCast[Index]=S.Tick;
		P.Cooldowns[Index]=S.Tick+Recovery(P,Index);
	}
}

void Backwash(FVigilSim& S, FVigilBody& P, FName Move, int32 Cast)
{
	if (!Cast || !P.Live() || !Boon(P,TEXT("backwash"))) return;
	auto& C=P.Combat;
	const auto& K=Kit(P.Kind,P.Build.WeaponSet);
	for (int32 J=0; J<3; ++J)
	{
		if (K.Skills[J].Id!=Move) continue;
		int32 Returned=0;
		const bool Dual=J==0 && Spare(P);
		if (Dual) RefreshOil(P,S.Tick);
		if (Dual && Cast==C.QueuedOil)
		{
			C.QueuedOil=0;
			Returned=C.QueuedRefund=90;
		}
		else if (Cast==C.BackwashCast[J])
		{
			C.BackwashCast[J]=0;
			int32& Due=Dual ? C.OilRecharge : P.Cooldowns[J];
			Returned=FMath::Clamp(Due-S.Tick,0,90);
			Due-=Returned;
			if (Dual) RefreshOil(P,S.Tick);
		}
		if (Returned>0) BoonImpact(S,P,TEXT("backwash"),TEXT("water"),nullptr,0,Returned*Vigil::Dt);
		return;
	}
}

static void PassingBell(FVigilSim& S, FVigilBody& P)
{
	auto& C=P.Combat;
	if (S.Tick<C.BellReady || !Boon(P,TEXT("passing_bell"))) return;
	C.BellReady=S.Tick+300;
	if (Spare(P))
	{
		RefreshOil(P,S.Tick);
		RestoreOil(P,S.Tick);
	}
	else { P.Cooldowns[0]=S.Tick; C.BackwashCast[0]=0; }
	const float Before=P.Fervour;
	P.Fervour=FMath::Min(P.MaxFervour,Before+15);
	BoonImpact(S,P,TEXT("passing_bell"),TEXT("bronze"),nullptr,0,P.Fervour-Before);
}

void FollowStandards(FVigilSim& S)
{
	for (auto& F:S.Fields)
	{
		if (F.Kind!=TEXT("standard") || F.R!=4 || F.Until<=S.Tick) continue;
		const auto* P=S.Find(F.By);
		if (!P || P->Out || P->RungOut) { F.End=F.Until=S.Tick; continue; }
		// Leave the banner where its carrier fell. A prompt rescue can
		// carry it again, without restarting the original nine seconds.
		if (P->Live()) { F.X=P->X; F.Z=P->Z; }
	}
}

static void FlaskBoons(FVigilSim& S, FVigilBody& P)
{
	if (VigilDeck::Chord(P,TEXT("gold")) && !Boon(P,TEXT("gold_answer")) && !Boon(P,TEXT("gilders_hand")) &&
		!Talent(P,TEXT("gild_burst")) && !Talent(P,TEXT("fourth_bell")))
	{
		// A gold set made solely of support picks still has a way to
		// create exactly one shatter opportunity from a limited flask.
		FVigilBody* Closest=nullptr;
		float Best=Sq(12.f);
		for (auto& B:S.Bodies)
		{
			if (B.IsHero() || !Available(B) || B.Combat.ExecutionOwner || B.Combat.Gilded ||
				(B.Conditions&Condition::Invulnerable) || S.Blocked(P.X,P.Z,B.X,B.Z)) continue;
			const float D=Sq(B.X-P.X)+Sq(B.Z-P.Z);
			if (D<Best || (D==Best && (!Closest || B.Id<Closest->Id))) { Best=D; Closest=&B; }
		}
		if (Closest) Apply(S,*Closest,TEXT("gilded"),P.Id);
	}
	if (!Boon(P,TEXT("hot_wine"))) return;
	BoonImpact(S,P,TEXT("hot_wine"),TEXT("fire"),nullptr,3.5f);
	for (auto& B:S.Bodies)
	{
		if (B.IsHero() || !Available(B) || B.Combat.ExecutionOwner || (B.Conditions&Condition::Invulnerable)) continue;
		if (!VigilEnemies::HitRegion(S,P,B,TEXT("ring"),3.5f,0,0,0)) continue;
		const float Angle=Yaw(P,B);
		FImpact H{TEXT("hot_wine"),25,0,Angle,TEXT("fire")};
		H.bSplash=H.bRanged=true;
		const float Before=B.Hp;
		Connect(S,P,B,H);
		if (!B.Live() || B.Hp>=Before || B.IsBoss() || B.Kind==TEXT("practice_post") ||
			B.Combat.Pinned>S.Tick || VigilEnemies::Locked(B,S.Tick)) continue;
		const float Speed=1.25f*(1-PushDecay)*Vigil::Rate;
		B.Combat.PushX=FMath::Sin(Angle)*Speed;
		B.Combat.PushZ=FMath::Cos(Angle)*Speed;
	}
}

static void OpenEye(FVigilSim& S, FVigilBody& P, FVigilBody& B)
{
	auto& C=B.Combat;
	if (P.Kind!=TEXT("toxotes") || !Boon(P,TEXT("open_eye")) || P.Combat.OpenEyeReady>S.Tick ||
		!Available(B) || C.ExecutionOwner || (B.Conditions&Condition::Invulnerable)) return;
	P.Combat.OpenEyeReady=S.Tick+600;
	if (C.Marked<=S.Tick)
	{
		// The ordinary Mark skill owns its guaranteed critical and Pass On.
		// A dodge never creates either and cannot erase an active full mark.
		C.Marker=0; C.bFirstCrit=false;
	}
	C.Marked=FMath::Max(C.Marked,S.Tick+240);
	B.Conditions|=Condition::Marked;
	BoonImpact(S,P,TEXT("open_eye"),TEXT("glass"),&B);
}

static void PayWounds(FVigilSim& S, FVigilBody& P)
{
	auto& C=P.Combat;
	if (P.Kind!=TEXT("varangian") || C.PaidUntil<=S.Tick || !P.Live()) return;
	float Sum=0;
	for (const auto& W:C.Wounds) if (S.Tick<W.Until) Sum+=.4f*W.Lost;
	C.Wounds.Reset(); C.PaidUntil=0;
	const float Before=P.Hp;
	Heal(S,P,FMath::Min(25.f,Sum));
	if (P.Hp>Before) BoonImpact(S,P,TEXT("paid_back"),TEXT("bronze"),nullptr,0,P.Hp-Before);
}

static bool ThinGlass(const FVigilBody& A, const FVigilBody& B, const FImpact& H, bool Mirror=false)
{
	return (Mirror || H.bWeapon) && !H.bExecute && !H.bSplash && Boon(A,TEXT("thin_glass")) &&
		Sq(B.X-A.X)+Sq(B.Z-A.Z)<=16;
}

static void Respond(FVigilSim& S, FVigilBody& P, float Prior)
{
	const float Current=P.Combat.Spent;
	if (Current<=Prior) return;
	const float Rate=S.State==TEXT("burning") ? .75f : 1.f;
	const float DeltaHeal=FMath::RoundToFloat(Current*Rate)-FMath::RoundToFloat(Prior*Rate);
	for (auto& B:S.Bodies)
		if (B.IsHero() && B.Live() && Dist(P,B)<=8 && !S.Blocked(P.X,P.Z,B.X,B.Z))
			Heal(S,B,DeltaHeal/Rate);
	BoonImpact(S,P,TEXT("call_response"),TEXT("bronze"),nullptr,8,Current);
}
