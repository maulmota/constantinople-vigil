// Focused, deterministic combat fixtures invoked by -VigilTests. Exercise the
// native rules and obstacle solver without a camera, a renderer or an AI bot.
#if defined(WITH_ENGINE) && WITH_ENGINE && !UE_BUILD_SHIPPING
#include "VigilCombat.Reference.inl"
#endif
namespace VigilCombat
{
namespace Detail
{
struct FRange
{
	FVigilSim S;
	explicit FRange(FName Hero=TEXT("martim"), float Distance=1.7f)
	{
		S.Tick=100;
		S.Rng.Initialize(41);
		S.Freeze=0;
		S.Phase=TEXT("wave");
		S.Difficulty=TEXT("dusk");
		S.Bodies.Reserve(32);
		AddHero(Hero,0,0);
		Target(0,Distance);
	}
	FVigilBody& AddHero(FName Kind,float X,float Z)
	{
		auto& B=S.Bodies.AddDefaulted_GetRef();
		B.Id=S.Next++; B.Kind=B.Build.Hero=Kind; B.Build.CritChance=0;
		InitHero(B);
		B.PrevX=B.X=X; B.PrevZ=B.Z=Z; B.Yaw=B.Input.Aim=0;
		return B;
	}
	FVigilBody& Target(float X,float Z,FName Kind=TEXT("drowned_oarsman"))
	{
		auto& B=S.Bodies.AddDefaulted_GetRef();
		B.Id=S.Next++; B.Kind=Kind;
		VigilEnemies::Init(B);
		B.PrevX=B.X=X; B.PrevZ=B.Z=Z; B.Yaw=UE_PI;
		B.Hp=B.MaxHp=B.MaxStagger=5000;
		B.Action=TEXT("idle");
		return B;
	}
	FVigilBody& Hero() { return S.Bodies[0]; }
	FVigilBody& Foe() { return S.Bodies[1]; }
	void AdvanceTicks(int32 Count)
	{
		for (int32 J=0; J<Count; ++J)
		{
			++S.Tick;
			for (auto& B : S.Bodies) { B.PrevX=B.X; B.PrevZ=B.Z; }
			Fields(S);
			for (auto& B : S.Bodies) Status(S,B);
			for (auto& P : S.Bodies) if (P.IsHero()) Player(S,P);
			for (auto& P : S.Bodies) if (P.IsHero()) Attack(S,P);
			Shots(S);
			for (auto& B : S.Bodies) { B.Vx=(B.X-B.PrevX)*60; B.Vz=(B.Z-B.PrevZ)*60; }
		}
	}
	void Send(int32 Buttons=0, float MX=0, float MZ=0, int32 Lock=0)
	{
		FVigilInput I;
		I.Seq=S.Tick+1; I.Mx=MX; I.Mz=MZ; I.Aim=0; I.Buttons=Buttons; I.LockId=Lock;
		Input(S,Hero(),I);
		AdvanceTicks(1);
	}
	int32 Count(FName Type,FName Move=NAME_None) const
	{
		int32 N=0;
		for (const auto& E : S.Events) if (E.Type==Type && (Move.IsNone() || E.Move==Move)) ++N;
		return N;
	}
	const FVigilEvent* Event(FName Type,FName Move=NAME_None) const
	{
		return S.Events.FindByPredicate([=](const FVigilEvent& E){return E.Type==Type && (Move.IsNone() || E.Move==Move);});
	}
};
#include "VigilSight.Check.inl"
#include "VigilChords.Check.inl"
#include "VigilArmaments.Check.inl"
#include "VigilSpear.Check.inl"
#include "VigilDeck.Check.inl"
#include "VigilSecondary.Check.inl"
#include "VigilExpansion.Check.inl"
#include "VigilAccess.Check.inl"
#include "VigilKeeperAccess.Check.inl"
} // namespace Detail

bool Check(FString& Error)
{
	Error.Reset();
	if (!Detail::CheckSight(Error)) return false;
	if (!Detail::CheckChords(Error)) return false;
	if (!Detail::CheckArmaments(Error)) return false;
	if (!Detail::CheckSpear(Error)) return false;
	if (!Detail::CheckDeck(Error)) return false;
	if (!Detail::CheckSecondary(Error)) return false;
	if (!Detail::CheckExpansion(Error)) return false;
	if (!Detail::CheckAccess(Error)) return false;
	if (!Detail::CheckKeeperAccess(Error)) return false;
	const auto Fail=[&Error](const TCHAR* What)
	{
		Error=FString::Printf(TEXT("Combat failed at %s"),What);
		return false;
	};
	for (const TCHAR* Kind : {TEXT("chain_warden"),TEXT("porphyry_empress"),TEXT("bellfounder"),TEXT("practice_post")})
	{
		FRange R;
		auto& P=R.Hero(); auto& B=R.Foe();
		B.Kind=Kind;
		if (CanExecute(R.S,P,B)) return Fail(TEXT("no execution until stagger"));
		KnockDown(R.S,B);
		if (!CanExecute(R.S,P,B)) return Fail(TEXT("staggered boss or practice target"));
		P.Yaw=UE_PI;
		if (CanExecute(R.S,P,B)) return Fail(TEXT("execution facing"));
		P.Yaw=0; P.Stamina=23;
		if (CanExecute(R.S,P,B)) return Fail(TEXT("execution stamina"));
		P.Stamina=100; P.Act(R.S.Tick,TEXT("dodge"),30);
		if (CanExecute(R.S,P,B)) return Fail(TEXT("execution action lock"));
		P.Act(R.S.Tick,TEXT("guard"));
		Zone(R.S,P,TEXT("column"),0,.85f,.18f,120);
		if (CanExecute(R.S,P,B)) return Fail(TEXT("execution through cover"));
		R.S.Fields.Reset();
		R.Send(Button::HeavyHold); R.AdvanceTicks(30);
		B.ActionTick=R.S.Tick-B.Duration()+8;
		if (CanExecute(R.S,P,B)) return Fail(TEXT("stagger recovers before execution"));
		++B.ActionTick;
		if (!CanExecute(R.S,P,B)) return Fail(TEXT("last viable held release"));
		R.Send(); R.AdvanceTicks(7);
		if (P.Action!=TEXT("execute") || CanExecute(R.S,P,B)) return Fail(TEXT("execution prompt after reservation"));
	}
	{
		FRange R(TEXT("toxotes"),3);
		auto& P=R.Hero(); auto& B=R.Foe();
		KnockDown(R.S,B);
		if (!CanExecute(R.S,P,B)) return Fail(TEXT("ranged execution at limit"));
		B.Z=3.01f;
		if (CanExecute(R.S,P,B)) return Fail(TEXT("ranged execution beyond limit"));
	}
	{
		FRange R(TEXT("martim"),4);
		auto& P=R.Hero(); auto& B=R.Foe();
		B.Kind=TEXT("quadriga"); B.Enemy.PendingRegion=-1;
		KnockDown(R.S,B);
		if (!CanExecute(R.S,P,B) || B.Enemy.PendingRegion!=-1 || P.Z!=0)
			return Fail(TEXT("Quadriga head preview must not reserve a region or move the hero"));
	}
	for (bool Bell : {false,true}) for (bool Extended : {false,true})
	{
		FRange R(Bell ? TEXT("melodos") : TEXT("alchemist"),8);
		const FName Move=Bell ? TEXT("peal") : TEXT("brine");
		R.Hero().Fervour=100;
		if (Extended) R.Hero().Build.Talents.Add(Bell ? TEXT("ring_outward") : TEXT("deep_well"));
		R.Send(Button::SkillQ); R.AdvanceTicks(36);
		const auto* E=R.Event(TEXT("swing"),Move);
		if (!E || E->Radius!=(Extended ? 9.f : 7.f) || (R.Count(TEXT("hit"),Move)>0)!=Extended)
			return Fail(TEXT("Peal and Brine broadcast their effective cone reach"));
	}
	for (const TCHAR* Kind : {TEXT("martim"),TEXT("toxotes"),TEXT("kandelaptes"),TEXT("varangian"),
		TEXT("spatharios"),TEXT("melodos"),TEXT("alchemist")})
	{
		FRange R(Kind,9);
		auto& P=R.Hero();
		P.Stamina=1.15f; P.Combat.Haste=R.S.Tick+38; P.Combat.Soaked=R.S.Tick+16;
		Zone(R.S,P,TEXT("column"),0,1.4f,.62f,48);
		Zone(R.S,P,TEXT("standard"),0,0,4,67);
		FVigilBody Guest=P;
		for (int32 J=0; J<144; ++J)
		{
			if (J==78) Zone(R.S,P,TEXT("tide"),0,P.Z,1.5f,12);
			P.Combat.AuraSlow=Guest.Combat.AuraSlow=J>=46 && J<59 ? .28f : 0.f;
			FVigilInput I;
			I.Seq=J+1;
			I.Buttons=J<20 || J>=92 ? Button::Sprint : J<56 ? Button::Guard : 0;
			I.LockId=J>=56 && J<102 ? R.Foe().Id : 0;
			I.Aim=J<44 ? 0.f : .72f;
			I.Mx=J<20 || J>=124 ? 0.f : J<40 ? 1.f : J<80 ? -.65f : .6f;
			I.Mz=J<40 ? 1.f : J<94 ? -.8f : J<124 ? .8f : 0.f;
			Input(R.S,P,I);
			R.AdvanceTicks(1);
			PredictMove(R.S,Guest,I);
			if (P.X!=Guest.X || P.Z!=Guest.Z || P.Vx!=Guest.Vx || P.Vz!=Guest.Vz ||
				P.Yaw!=Guest.Yaw || P.Stamina!=Guest.Stamina || P.Action!=Guest.Action)
				return Fail(TEXT("guest locomotion diverged from the authoritative movement step"));
		}
	}
	{
		FRange R;
		auto P=R.Hero();
		P.Conditions=Condition::Soaked;
		P.Combat.Buffered=Button::Dodge;
		FVigilInput I; I.Mz=1; I.Buttons=Button::Presses|Button::HeavyHold|Button::Interact;
		PredictMove(R.S,P,I);
		if (P.Action!=TEXT("locomotion") || !P.Combat.Soaked || P.Z<=0 || P.Z>=.01f ||
			R.Hero().Z!=0 || !R.S.Events.IsEmpty()) return Fail(TEXT("prediction only moves a scratch fighter"));
		const float Z=P.Z;
		P.Act(R.S.Tick,TEXT("execute"),10);
		PredictMove(R.S,P,I);
		if (P.Z!=Z || P.Action!=TEXT("execute")) return Fail(TEXT("prediction must not override an authoritative action"));
	}
	{
		FRange R;
		auto& P=R.Hero();
		const auto& B=R.Foe();
		R.Send(Button::Light|Button::HeavyHold);
		if (P.Windup!=11 || P.Active!=5 || P.Recovery!=16 || P.Stamina!=110) return Fail(TEXT("spear timing or deferred stamina"));
		R.Send(); R.AdvanceTicks(9);
		if (B.Hp!=B.MaxHp) return Fail(TEXT("early spear contact"));
		R.AdvanceTicks(1);
		if (B.Hp!=B.MaxHp-18 || P.Stamina!=99 || P.Fervour!=5) return Fail(TEXT("spear contact at wind-up"));
		R.AdvanceTicks(15);
		R.Send(Button::Light); R.AdvanceTicks(5);
		if (P.Action!=TEXT("thrust_2") || P.Combo!=2 || R.Count(TEXT("hit"))!=1) return Fail(TEXT("buffered thrust and single-hit guard"));
		R.AdvanceTicks(28);
		R.Send(Button::Light); R.AdvanceTicks(23);
		if (R.Count(TEXT("hit"),TEXT("sweep_3"))!=1) return Fail(TEXT("swept combo finisher"));
	}
	{
		FRange R;
		auto& P=R.Hero();
		R.Send(Button::Light|Button::HeavyHold); R.AdvanceTicks(54);
		if (P.Action!=TEXT("charge") || P.Charge!=1 || P.Stamina!=110 || R.Count(TEXT("hit"))) return Fail(TEXT("holding a mouse attack into full charge"));
		R.Send();
		if (P.Action!=TEXT("heavy") || P.Stamina!=78 || P.Windup!=7) return Fail(TEXT("charged release and price"));
		R.AdvanceTicks(7);
		if (R.Foe().Hp!=4941 || R.Foe().Stagger!=42 || P.Fervour!=10) return Fail(TEXT("full heavy power and stagger"));
	}
	{
		FRange R;
		auto& P=R.Hero(); auto& B=R.Foe();
		auto& Ally=R.AddHero(TEXT("martim"),3,2);
		R.S.Freeze=1;
		R.Send(Button::Light); R.AdvanceTicks(11);
		if (P.FrozenUntil!=R.S.Tick+3 || B.FrozenUntil!=P.FrozenUntil || Ally.FrozenUntil) return Fail(TEXT("local hit freeze"));
		R.AdvanceTicks(9);
		if (R.Count(TEXT("hit"))!=1) return Fail(TEXT("frozen contact repeated"));
	}
	{
		FRange R;
		auto& P=R.Hero(); auto& B=R.Foe();
		R.Send(Button::Guard);
		if (Hit(R.S,B,P,TEXT("overhead"),14,0,UE_PI)!=TEXT("perfect") || P.Fervour!=14 || P.Hp!=140 || B.Stagger!=35)
			return Fail(TEXT("perfect guard"));
		R.AdvanceTicks(12);
		if (Hit(R.S,B,P,TEXT("overhead"),14,0,UE_PI)!=TEXT("guarded") || P.Hp!=137) return Fail(TEXT("ordinary guard"));
		R.AdvanceTicks(10);
		P.Stamina=1;
		Hit(R.S,B,P,TEXT("overhead"),14,0,UE_PI);
		if (P.Action!=TEXT("guard_break") || P.Windup!=54 || P.Hp!=123 || P.Stamina!=0) return Fail(TEXT("guard break"));
	}
	{
		FRange R;
		auto& B=R.Foe(); auto& P=R.Hero();
		R.Send(Button::Guard|Button::Light); R.AdvanceTicks(11);
		if (P.Action!=TEXT("guard_thrust") || P.Combo || P.Stamina!=94 || B.Hp!=4986 || !Guarding(P))
			return Fail(TEXT("guard thrust"));
		if (Hit(R.S,B,P,TEXT("overhead"),14,0,0)==TEXT("guarded") || P.Hp!=126) return Fail(TEXT("rear guard bypass"));
	}
	{
		FRange R;
		auto& P=R.Hero(); auto& B=R.Foe();
		P.Boons.Add(TEXT("ember_step"));
		R.Send(Button::Dodge,1);
		R.AdvanceTicks(16);
		if (!Hit(R.S,B,P,TEXT("overhead"),14,0,0).IsNone()) return Fail(TEXT("dodge protection"));
		R.AdvanceTicks(13);
		if (FMath::Abs(P.X-3.8f)>.001f || P.Stamina!=88 || R.S.Fields.Num()!=3 ||
			(P.Conditions&Condition::Invulnerable)) return Fail(TEXT("dodge distance, cost and trail"));
	}
	{
		FRange R;
		auto& P=R.Hero(); auto& B=R.Foe();
		auto& Near=R.Target(1.2f,1);
		P.Hp=60;
		P.Build.Talents={TEXT("clean_blow"),TEXT("restore")};
		KnockDown(R.S,B);
		KnockDown(R.S,Near);
		R.Send(Button::HeavyHold); R.Send(); R.AdvanceTicks(P.Windup);
		if (P.Action!=TEXT("execute") || !(P.Conditions&Condition::Invulnerable) || B.Combat.ExecutionOwner!=P.Id)
			return Fail(TEXT("execution reservation"));
		R.AdvanceTicks(7);
		if (R.Count(TEXT("hit"),TEXT("execute"))!=2 || B.Stagger || Near.Stagger || P.Hp!=96 || P.Stamina!=110)
			return Fail(TEXT("one clean blow double execution and refund"));
	}
	for (int32 Case=0;Case<5;++Case)
	{
		FRange R;
		auto& P=R.Hero(); auto& B=R.Foe();
		if (Case==0 || Case==1) B.Kind=TEXT("chain_warden");
		if (Case==1) B.Hp=1;
		if (Case==2) { B.Kind=TEXT("porphyry_empress"); B.Variant=1; }
		if (Case==3) B.Kind=TEXT("practice_post");
		KnockDown(R.S,B);
		R.Send(Button::HeavyHold); R.Send(); R.AdvanceTicks(P.Windup);
		const int32 Ready=P.ActionTick+P.Duration();
		if (B.Combat.ExecutionOwner!=P.Id || B.Duration()!=8 || B.Action!=TEXT("executed"))
			return Fail(TEXT("execution starts with the same eight-tick reservation"));
		R.AdvanceTicks(7);
		const int32 Hold=Case==0 ? 54 : Case==1 ? 72 : 20;
		if (B.Combat.ExecutionOwner || B.Action!=TEXT("executed") || B.ActionTick!=R.S.Tick ||
			B.Duration()!=Hold || P.ActionTick+P.Duration()!=Ready || R.Count(TEXT("hit"),TEXT("execute"))!=1)
			return Fail(TEXT("longer recoil belongs only to a surviving boss"));
		R.AdvanceTicks(Ready-R.S.Tick-1);
		R.Send(Button::Guard);
		if (P.Action!=TEXT("guard") || (P.Conditions&Condition::Invulnerable) ||
			(Case==0 && R.S.Tick>=B.ActionTick+B.Duration()))
			return Fail(TEXT("guard returns on the original tick, even during boss recoil"));
	}
	{
		FRange R;
		auto& B=R.Foe(); auto& P=R.Hero();
		P.Build.Talents={TEXT("bleed"),TEXT("wide")};
		P.Boons={TEXT("gold_answer"),TEXT("last_leaf"),TEXT("gilders_hand")};
		P.Hp=40;
		auto& Next=R.Target(1,1);
		Apply(R.S,B,TEXT("gilded"),P.Id);
		Apply(R.S,B,TEXT("rung"),P.Id);
		Hit(R.S,P,B,TEXT("test"),10,10,0);
		if (FMath::Abs(B.Stagger-13.5f)>.001f || Next.Hp!=4960 || P.Hp!=48 || B.Combat.Gilded)
			return Fail(TEXT("rung, shatter, party heal"));
		Apply(R.S,B,TEXT("soaked")); Apply(R.S,B,TEXT("burning"),P.Id);
		if (B.Combat.Soaked || B.Combat.Burning || R.Count(TEXT("impact"),TEXT("steam"))!=1)
			return Fail(TEXT("steam reaction"));
	}
	{
		FRange R(TEXT("toxotes"),8);
		auto& P=R.Hero(); auto& B=R.Foe();
		R.Send(Button::Dodge,0,-1);
		Hit(R.S,B,P,TEXT("overhead"),14,0,UE_PI);
		Hit(R.S,B,P,TEXT("overhead"),14,0,UE_PI);
		if (P.Fervour!=14 || R.Count(TEXT("perfectDodge"))!=1) return Fail(TEXT("one perfect dodge per roll"));
		R.AdvanceTicks(30); R.Send(Button::Light); R.AdvanceTicks(37);
		const auto* Event=R.Event(TEXT("hit"),TEXT("shot_1"));
		if (!Event || !Event->Crit || P.Combat.bNextCrit) return Fail(TEXT("perfect dodge critical consumed on release"));
	}
	{
		FRange R(TEXT("toxotes"),4);
		auto& P=R.Hero(); auto& B=R.Foe();
		P.Fervour=100;
		P.Build.Talents={TEXT("long_mark"),TEXT("heartwood"),TEXT("wire")};
		auto& Second=R.Target(0,6);
		R.Target(0,8);
		auto& Fourth=R.Target(0,10);
		R.Send(Button::SkillE);
		if (B.Combat.Marked-R.S.Tick!=720 || !B.Combat.bFirstCrit) return Fail(TEXT("extended mark"));
		R.AdvanceTicks(26);
		R.Send(Button::HeavyHold); R.AdvanceTicks(54); R.Send(); R.AdvanceTicks(20);
		if (R.Count(TEXT("hit"),TEXT("loose"))!=4 || !R.S.Shots.IsEmpty() || Fourth.Hp!=Fourth.MaxHp ||
			!Second.Combat.Pinned || R.S.Fields.Num()!=2 || B.Combat.bFirstCrit) return Fail(TEXT("Heartwood, piercing and glass wires"));
	}
	{
		FRange R(TEXT("toxotes"),8);
		auto& P=R.Hero(); P.Fervour=100;
		P.Build.Talents.Add(TEXT("light_roll"));
		R.Send(Button::SkillQ,1);
		R.AdvanceTicks(P.Windup-1);
		if (FMath::Abs(P.X-5.f)>.001f || !R.S.Shots.IsEmpty() || P.Fervour!=85) return Fail(TEXT("Roll Shot motion"));
		R.AdvanceTicks(1);
		if (R.S.Shots.Num()!=3 || R.S.Shots[0].Vx==R.S.Shots[1].Vx) return Fail(TEXT("Roll Shot release"));
	}
	{
		FRange R(TEXT("toxotes"),8);
		auto& P=R.Hero(); P.Fervour=100;
		R.Send(Button::SkillR); R.AdvanceTicks(223);
		if (R.Count(TEXT("hit"),TEXT("rain"))!=10 || !R.S.Fields.IsEmpty()) return Fail(TEXT("ten volleys of Rain"));
	}
	{
		FRange R(TEXT("kandelaptes"),8);
		auto& P=R.Hero(); auto& B=R.Foe(); P.Fervour=60;
		R.Send(Button::SkillQ); R.AdvanceTicks(9);
		Hit(R.S,B,P,TEXT("overhead"),14,0,UE_PI);
		if (P.Fervour!=60 || P.Cooldowns[0]!=0 || !R.S.Fields.IsEmpty()) return Fail(TEXT("interrupted oil refund"));
		R.AdvanceTicks(12);
		R.Send(Button::SkillQ);
		B.Z=14;
		R.AdvanceTicks(10);
		if (R.S.Fields.Num()!=1 || FMath::Abs(R.S.Fields[0].Z-8.f)>.01f) return Fail(TEXT("oil preserves original aim"));
		FireAt(R.S,0,8,1); FireAt(R.S,0,8,1);
		if (R.Count(TEXT("ignite"))!=1 || P.Fervour!=35) return Fail(TEXT("single ignition"));
	}
	{
		FRange R(TEXT("kandelaptes"),8);
		auto& P=R.Hero(); auto& B=R.Foe();
		R.Send(Button::Guard);
		Hit(R.S,B,P,TEXT("arrow"),13,0,UE_PI,false,true);
		if (R.S.Shots.Num()!=5 || R.S.Shots[0].Combat.Target!=B.Id) return Fail(TEXT("five seeking ward shards"));
		R.AdvanceTicks(60);
		if (R.Count(TEXT("land"))!=5) return Fail(TEXT("ward shard flight"));
	}
	{
		FRange R(TEXT("kandelaptes"),7);
		auto& P=R.Hero(); auto& B=R.Foe();
		P.Fervour=100; P.Build.Talents.Add(TEXT("kaleidoscope"));
		R.Send(Button::SkillR); R.AdvanceTicks(37);
		EnemyShot(R.S,B,P.Id); R.AdvanceTicks(15);
		const auto* Stop=R.Event(TEXT("land"));
		if (!Stop || Stop->Material!=TEXT("glass") || FMath::Abs(Stop->Z-5.f)>.01f) return Fail(TEXT("dome blocks arrows"));
		if (Hurt(R.S,P,50,&B)!=20) return Fail(TEXT("dome damage reduction"));
		R.AdvanceTicks(195);
		if (P.Fervour!=26 || P.Hp<=90 || B.Hp!=4890 || R.Count(TEXT("shatter"))!=1) return Fail(TEXT("dome heal, shatter and refund"));
	}
	{
		FRange R(TEXT("kandelaptes"),3);
		auto& P=R.Hero(); P.Fervour=100;
		auto& Ally=R.AddHero(TEXT("martim"),0,1.6f);
		P.Build.Talents={TEXT("second_skin"),TEXT("thick_leaf"),TEXT("warm_leaf"),TEXT("twin_leaf"),TEXT("gild_burst")};
		R.Send(Button::SkillE);
		if (P.Shield!=59 || Ally.Shield!=59) return Fail(TEXT("twin gold leaf"));
		Hurt(R.S,Ally,500,&R.Foe());
		if (Ally.Hp!=1 || Ally.Shield>0 || !R.Foe().Combat.Gilded) return Fail(TEXT("Second Skin saves once and gilds"));
		R.AdvanceTicks(26);
		P.Cooldowns[1]=0;
		R.Send(Button::SkillE);
		Hurt(R.S,Ally,500,&R.Foe());
		if (!Ally.DownUntil) return Fail(TEXT("Second Skin once per Watch"));
	}
	{
		FRange R(TEXT("martim"),6);
		auto& P=R.Hero(); auto& B=R.Foe();
		B.Yaw=UE_PI;
		EnemyShot(R.S,B,P.Id);
		R.AdvanceTicks(12);
		R.Send(Button::Guard); R.AdvanceTicks(30);
		if (P.Hp!=P.MaxHp || B.Hp>=B.MaxHp || R.Count(TEXT("land"))!=1 || R.Count(TEXT("hit"))!=2)
			return Fail(TEXT("perfect guard returns a cinder arrow to its sender"));
	}
	{
		FRange R(TEXT("martim"),1.8f);
		auto& P=R.Hero(); auto& B=R.Foe();
		auto& Friend=R.AddHero(TEXT("martim"),0,-1.5f);
		P.Build.Talents.Add(TEXT("shelter"));
		R.Send(Button::Guard);
		Hit(R.S,B,Friend,TEXT("overhead"),20,0,UE_PI);
		if (Friend.Hp!=136 || P.Hp!=140) return Fail(TEXT("shield shelter protects only the ally behind it"));
		if (!Hit(R.S,P,Friend,TEXT("heavy"),30,30,0).IsNone()) return Fail(TEXT("friendly fire"));
	}
	{
		FRange R(TEXT("toxotes"),8);
		auto& P=R.Hero(); P.X=P.PrevX=10; P.Z=P.PrevZ=2.2f;
		P.Input.Aim=UE_PI*.5f; P.Charge=1;
		EmitShot(R.S,P,Weapon(P.Kind).Heavy,P.Input.Aim,0,P.X,P.Z);
		R.AdvanceTicks(6);
		const auto* E=R.Event(TEXT("land"));
		if (!E || E->Material!=TEXT("marble") || E->X<13.65f || E->X>13.85f) return Fail(TEXT("fast arrow collides with column"));
	}
	{
		FRange R(TEXT("toxotes"),7);
		auto& P=R.Hero(); auto& B=R.Foe();
		P.Build.Talents={TEXT("restock"),TEXT("parthian"),TEXT("burst_step")};
		B.Hp=18;
		R.Send(Button::Dodge,0,-1); R.AdvanceTicks(30);
		R.Send(Button::Light,0,-1,B.Id);
		if (P.Windup || P.Combat.bInstant || R.S.Shots.Num()!=1) return Fail(TEXT("Restock is a single instant release"));
		R.AdvanceTicks(35);
		if (B.Live() || P.Combat.Haste<=R.S.Tick) return Fail(TEXT("retreat arrow and Burst Step on kill"));
	}
	{
		FRange R(TEXT("kandelaptes"),15);
		auto& P=R.Hero();
		P.Build.Talents={TEXT("glassfall"),TEXT("slow_burn")};
		auto& Other=R.Target(2.3f,15);
		R.Send(Button::HeavyHold); R.Send();
		R.AdvanceTicks(P.Windup);
		if (R.S.Shots.Num()!=1 || R.S.Shots[0].Vy<=0) return Fail(TEXT("Great Fire follows a rising arc"));
		R.AdvanceTicks(64);
		if (!(Other.Conditions&Condition::Burning) || R.Count(TEXT("loose"),TEXT("glass_shard"))!=5 ||
			Other.Combat.Burning-R.S.Tick<=240) return Fail(TEXT("Great Fire splash, Split and Slow Burn"));
	}
	{
		FRange R(TEXT("kandelaptes"),3);
		auto& P=R.Hero(); auto& B=R.Foe();
		P.Build.Talents={TEXT("spread"),TEXT("kindle_all"),TEXT("scorch")};
		Zone(R.S,P,TEXT("oil"),0,3,3,600);
		Zone(R.S,P,TEXT("oil"),7,3,3,600);
		R.Send(Button::Light); R.AdvanceTicks(30);
		if (R.Count(TEXT("ignite"))!=2 || !B.Combat.Burning || Hurt(R.S,B,100,&P)!=112)
			return Fail(TEXT("oil chain reaction and Scorch"));
	}
	{
		FRange R(TEXT("varangian"),2);
		auto& P=R.Hero(); auto& B=R.Foe();
		P.Build.Talents={TEXT("iron_grip"),TEXT("trade_fury"),TEXT("vengeance")};
		R.Send(Button::HeavyHold); R.Send();
		Hit(R.S,B,P,TEXT("overhead"),20,0,UE_PI);
		if (P.Action!=TEXT("axe_heavy") || P.Hp!=152 || P.Fervour!=14 || P.Stamina!=95)
			return Fail(TEXT("Ragna trades a blow without losing her downswing"));
		R.AdvanceTicks(47);
		const auto* E=R.Event(TEXT("hit"),TEXT("axe_heavy"));
		if (!E || E->Damage!=62) return Fail(TEXT("Vengeance empowers the next cut"));
	}
	{
		FRange R(TEXT("varangian"),3);
		auto& P=R.Hero();
		P.Build.Talents={TEXT("long_oath"),TEXT("hold_fast")};
		P.Fervour=100;
		R.Send(Button::SkillE); R.AdvanceTicks(19);
		if (P.Combat.OathUntil-R.S.Tick!=480 || Hurt(R.S,P,40,&R.Foe())!=26) return Fail(TEXT("Iron Oath damage reduction"));
		Hurt(R.S,P,500,&R.Foe());
		if (P.Hp!=1 || P.Combat.OathUntil || P.Combat.SavedWatch!=R.S.Watch) return Fail(TEXT("Hold Fast ends the oath"));
	}
	{
		FRange R(TEXT("varangian"),6);
		auto& P=R.Hero(); P.Fervour=100; P.Hp=80;
		P.Build.Talents.Add(TEXT("blood_price"));
		R.Target(2.42f,6); R.Target(-2.42f,6); R.Target(0,9);
		R.Send(Button::SkillR); R.AdvanceTicks(93);
		if (R.Count(TEXT("loose"),TEXT("shipbreaker"))!=3 || R.Count(TEXT("hit"),TEXT("shipbreaker"))!=4 ||
			P.Hp!=125 || !R.Foe().Combat.Rung) return Fail(TEXT("three penetrating bronze lanes, heal capped once per lane"));
	}
	{
		FRange R(TEXT("spatharios"),1.7f);
		auto& P=R.Hero(); auto& B=R.Foe();
		P.Fervour=100;
		P.Build.Talents={TEXT("mirror_bloom"),TEXT("mirror_length")};
		R.Send(Button::SkillE); R.AdvanceTicks(7);
		if (P.Active!=51 || Hit(R.S,B,P,TEXT("backstab"),20,0,0)!=TEXT("perfect")) return Fail(TEXT("Mirror Guard catches a rear strike"));
		Hit(R.S,B,P,TEXT("overhead"),12,0,UE_PI);
		if (R.Count(TEXT("hit"),TEXT("mirror_guard"))!=1 || R.S.Shots.Num()!=5 || P.Hp!=P.MaxHp)
			return Fail(TEXT("Mirror Guard counters once per cast"));
		R.AdvanceTicks(70); R.Send(Button::Light);
		if (P.Windup!=4) return Fail(TEXT("riposte cuts wind-up in half"));
		R.AdvanceTicks(10);
		const auto* E=R.Event(TEXT("hit"),TEXT("sabre_1"));
		if (!E || !E->Crit) return Fail(TEXT("riposte guarantees a critical hit"));
	}
	{
		FRange R(TEXT("spatharios"),1.5f);
		auto& P=R.Hero(); P.Fervour=100;
		P.Build.Talents={TEXT("scarlet_ribbon"),TEXT("long_thread")};
		R.Send(Button::SkillR); R.AdvanceTicks(66);
		if (R.Count(TEXT("hit"),TEXT("silk_cut"))!=3 || R.Foe().Hp!=4836 ||
			R.Foe().Combat.Bleeding-R.S.Tick<=300) return Fail(TEXT("Silk Cut turns, blood and final strike"));
	}
	{
		FRange R(TEXT("melodos"),5);
		auto& P=R.Hero(); P.Fervour=100;
		P.Build.Talents={TEXT("matins"),TEXT("warm_bells")};
		auto& Ally=R.AddHero(TEXT("martim"),0,2);
		Hurt(R.S,Ally,500,&R.Foe());
		R.Send(Button::SkillE); R.AdvanceTicks(143);
		if (Ally.Live() || Ally.ReviveProgress<.98f) return Fail(TEXT("Vespers revival wind-up"));
		R.AdvanceTicks(1);
		if (!Ally.Live() || Ally.Hp!=56 || Ally.Shield!=28 || R.Count(TEXT("revived"))!=1)
			return Fail(TEXT("Matins revives and shields an ally"));
		R.AdvanceTicks(61);
		if (Ally.Hp<=56) return Fail(TEXT("Vespers continues to heal after revival"));
	}
	{
		FRange R(TEXT("melodos"),4);
		auto& P=R.Hero(); P.Fervour=100; P.Build.Talents.Add(TEXT("fourth_bell"));
		R.Send(Button::SkillR); R.AdvanceTicks(223);
		if (R.Count(TEXT("hit"),TEXT("great_bell"))!=4 || R.Count(TEXT("shatter"))!=1 || !R.Foe().Combat.Rung)
			return Fail(TEXT("four bell pulses and gilded reaction"));
	}
	{
		FRange R(TEXT("alchemist"),5);
		auto& P=R.Hero(); P.Fervour=100;
		P.Build.Talents={TEXT("boiler"),TEXT("vapour"),TEXT("scald")};
		auto& Nearby=R.Target(2,5);
		R.Send(Button::SkillQ); R.AdvanceTicks(47);
		if (!R.Foe().Combat.Soaked || !Nearby.Combat.Soaked) return Fail(TEXT("Brine covers a cone"));
		R.Send(Button::SkillE); R.AdvanceTicks(22);
		if (R.Count(TEXT("impact"),TEXT("steam"))!=2 || R.Foe().Combat.Soaked || Nearby.Combat.Soaked ||
			P.Fervour!=53 || R.Foe().Stagger<50) return Fail(TEXT("wet targets flash to steam only once"));
	}
	{
		FRange R(TEXT("alchemist"),5);
		auto& P=R.Hero(); P.Fervour=100; P.Hp=50;
		P.Build.Talents={TEXT("sun_fountain"),TEXT("double_nozzle")};
		R.Send(Button::Dodge,0,-1); R.AdvanceTicks(30);
		R.Send(Button::Light); R.AdvanceTicks(28);
		if (R.Count(TEXT("loose"),TEXT("jet_1"))!=3 || P.Combat.PressureUntil) return Fail(TEXT("pressurised double nozzle"));
		R.Foe().Z=R.Foe().PrevZ=0;
		R.Send(Button::SkillR); R.AdvanceTicks(181);
		if (R.Count(TEXT("hit"),TEXT("wildfire"))!=12 || P.Hp!=74) return Fail(TEXT("sustained Wildfire pulses and healing"));
	}
	{
		FRange R;
		auto& P=R.Hero();
		R.S.State=TEXT("burning"); R.S.HazardTicks=1079;
		R.AdvanceTicks(1);
		if (R.S.Warnings.Num()!=1 || R.S.Fields.Num()!=1 || !R.S.Warnings[0].Red || R.S.Warnings[0].Lands-R.S.Tick!=90)
			return Fail(TEXT("Burning warning lasts 90 ticks"));
		P.Z=P.PrevZ=5;
		R.AdvanceTicks(89);
		if (P.Hp!=140) return Fail(TEXT("warning cannot hurt"));
		R.AdvanceTicks(1);
		if (P.Hp!=132 || !R.S.Warnings.IsEmpty()) return Fail(TEXT("river heat begins at the advertised tick"));
		R.S.Phase=TEXT("breath");
		Calm(R.S); R.AdvanceTicks(180);
		if (P.Hp!=132 || !R.S.Fields.IsEmpty()) return Fail(TEXT("count-in clears fire and pauses the hazard clock"));
	}
	{
		FRange R;
		auto& P=R.Hero(); P.Z=P.PrevZ=5;
		R.S.State=TEXT("drowned"); R.S.HazardTicks=0;
		R.AdvanceTicks(1);
		if (R.S.Fields.Num()!=2 || !(P.Conditions&Condition::Soaked) || R.S.Flood<=0) return Fail(TEXT("two tidal rivers"));
		R.AdvanceTicks(599);
		if (R.S.Flood || !R.S.Fields.IsEmpty()) return Fail(TEXT("tide recedes after ten seconds"));
	}
	{
		FRange R(TEXT("alchemist"),5);
		auto& P=R.Hero();
		R.Send(Button::Light); R.AdvanceTicks(P.Windup);
		const auto* E=R.Event(TEXT("loose"),TEXT("jet_1"));
		if (!E || FMath::Abs(E->Z-1.47f)>.001f || FMath::Abs(E->Y-1.20f)>.001f)
			return Fail(TEXT("open fire jet starts on the animated nozzle"));
		R.AdvanceTicks(30);
		R.Send(Button::HeavyHold); R.Send(); R.AdvanceTicks(P.Windup);
		E=R.Event(TEXT("loose"),TEXT("fire_pot"));
		if (!E || FMath::Abs(E->Z-1.41f)>.001f || FMath::Abs(E->Y-1.51f)>.001f)
			return Fail(TEXT("fire pot launches from the lifted muzzle"));
	}
	{
		FRange R(TEXT("alchemist"),1.1f);
		R.Send(Button::Light); R.AdvanceTicks(R.Hero().Windup);
		const auto* E=R.Event(TEXT("loose"),TEXT("jet_1"));
		if (!E || E->Z>=1 || R.Count(TEXT("hit"),TEXT("jet_1"))!=1 || !R.S.Shots.IsEmpty())
			return Fail(TEXT("shortened muzzle catches point-blank targets on release"));
	}
	{
		FRange R(TEXT("alchemist"),2.6f);
		Zone(R.S,R.Foe(),TEXT("column"),0,1.10f,.42f,600);
		R.Send(Button::Light); R.AdvanceTicks(R.Hero().Windup);
		const auto* E=R.Event(TEXT("land"),TEXT("jet_1"));
		if (!E || E->Z>=.5f || E->Material!=TEXT("marble") || R.Foe().Hp!=R.Foe().MaxHp)
			return Fail(TEXT("a column inside the tube length still blocks the jet"));
	}
	{
		FRange R(TEXT("martim"),2.6f);
		auto& B=R.Foe(); auto& P=R.Hero();
		Zone(R.S,B,TEXT("column"),0,1.5f,.5f,600);
		R.Send(Button::Light); R.AdvanceTicks(32);
		if (R.Count(TEXT("hit")) || B.Hp!=B.MaxHp) return Fail(TEXT("fallen column blocks a spear thrust"));
		R.S.Fields.Reset();
		P.X=P.Z=P.PrevX=P.PrevZ=0;
		B.PrevX=-1.2f; B.X=1.2f;
		if (!Touches(P,B,TEXT("line"),2.6f,.7f,0,0)) return Fail(TEXT("thin thrust catches a crossing enemy"));
		B.Z=B.PrevZ=2.6f+B.Radius+.01f;
		if (Touches(P,B,TEXT("line"),2.6f,.7f,0,0)) return Fail(TEXT("thin thrust cannot hit beyond steel plus tolerance"));
		B.X=B.PrevX=0; B.Z=B.PrevZ=1.8f; P.Active=7;
		if (Touches(P,B,TEXT("arc"),2.4f,170,1,0) || !Touches(P,B,TEXT("arc"),2.4f,170,1,3))
			return Fail(TEXT("sweep contacts on the correct side and frame"));
	}
	{
		FRange R(TEXT("alchemist"),6);
		auto& P=R.Hero();
		R.Send(Button::Dodge,1); R.AdvanceTicks(30);
		R.Send(Button::Light|Button::HeavyHold); R.AdvanceTicks(12); R.Send();
		R.AdvanceTicks(70);
		if (R.Count(TEXT("loose"),TEXT("fire_pot"))!=1 || R.Count(TEXT("loose"),TEXT("jet_1")) || !P.Combat.PressureUntil)
			return Fail(TEXT("converting a press to a pot does not waste pressure"));
		R.Send(Button::Light); R.AdvanceTicks(P.Windup);
		const auto* E=R.Event(TEXT("loose"),TEXT("jet_1"));
		if (!E || E->Power!=1 || P.Combat.PressureUntil) return Fail(TEXT("pressure consumed on jet release"));
	}
	{
		FRange R(TEXT("melodos"),5);
		auto& P=R.Hero(); auto& B=R.Foe(); auto& Ally=R.AddHero(TEXT("martim"),0,1.7f);
		P.Build.Talents={TEXT("steady_voice"),TEXT("kind_hands")}; P.Hp=65;
		Hurt(R.S,Ally,500,&B);
		R.Send(Button::Interact); R.AdvanceTicks(59);
		if (P.Action!=TEXT("revive") || FMath::Abs(Ally.ReviveProgress-.5f)>.001f) return Fail(TEXT("held revive progress"));
		R.Send(); R.AdvanceTicks(1);
		if (Ally.Live() || Ally.ReviveProgress) return Fail(TEXT("releasing revive resets progress"));
		R.Send(Button::Interact); R.AdvanceTicks(119);
		if (P.Hp!=89 || Ally.Hp!=56 || !(Ally.Conditions&Condition::Invulnerable) || R.Count(TEXT("revived"))!=1)
			return Fail(TEXT("held revive restores health and grants grace"));
		R.AdvanceTicks(84);
		if (Ally.Conditions&Condition::Invulnerable) return Fail(TEXT("revival grace expires"));
	}
	for (int32 Order=0; Order<3; ++Order)
	{
		FRange R(Order==0 ? TEXT("melodos") : TEXT("martim"),5);
		auto& First=R.Hero();
		auto& Second=R.AddHero(TEXT("melodos"),1,0);
		auto& Ally=R.AddHero(TEXT("toxotes"),0,1);
		Hurt(R.S,Ally,500,&R.Foe());
		if (Order<2) (Order==0 ? First : Second).Build.Talents.Add(TEXT("steady_voice"));
		First.Input.Buttons=Second.Input.Buttons=Button::Interact;
		R.AdvanceTicks(Order==2 ? 179 : 119);
		if (Ally.Live() || Ally.ReviveProgress<.99f) return Fail(TEXT("rescuers use the fastest rate in either order without stacking"));
		R.AdvanceTicks(1);
		if (!Ally.Live() || R.Count(TEXT("revived"))!=1) return Fail(TEXT("two rescuers complete one revive on schedule"));
	}
	{
		FRange R(TEXT("melodos"),5);
		auto& P=R.Hero();
		auto& Ally=R.AddHero(TEXT("martim"),0,1);
		Hurt(R.S,Ally,500,&R.Foe());
		P.Build.Talents.Add(TEXT("steady_voice"));
		Zone(R.S,P,TEXT("vespers"),0,0,4,360);
		R.AdvanceTicks(60); // one third from Vespers alone
		R.Send(Button::Interact); R.AdvanceTicks(39); // one third at the faster rate
		R.Send(); R.AdvanceTicks(58);
		if (Ally.Live() || Ally.ReviveProgress<.99f) return Fail(TEXT("field and held revive switch rates without stacking"));
		R.AdvanceTicks(1);
		if (!Ally.Live() || R.Count(TEXT("revived"))!=1) return Fail(TEXT("field finishes a continuous held revive"));
	}
	{
		FRange R(TEXT("melodos"),5);
		auto& Ally=R.AddHero(TEXT("martim"),0,1);
		Hurt(R.S,Ally,500,&R.Foe());
		R.Send(Button::Interact); R.AdvanceTicks(89);
		R.Send(); // one tick with no helper before the next field pass
		Zone(R.S,R.Hero(),TEXT("vespers"),0,0,4,360);
		R.AdvanceTicks(1);
		if (FMath::Abs(Ally.ReviveProgress-1.f/180.f)>.00001f) return Fail(TEXT("a gap resets held progress before a field resumes"));
	}
	{
		FRange R(TEXT("toxotes"),2.9f);
		auto& P=R.Hero();
		KnockDown(R.S,R.Foe());
		R.Send(Button::HeavyHold); R.Send(); R.AdvanceTicks(P.Windup+7);
		if (R.Count(TEXT("hit"),TEXT("execute"))!=1 || R.Count(TEXT("loose")))
			return Fail(TEXT("an archer can execute up close"));
	}
	{
		FRange R(TEXT("toxotes"),3.1f);
		auto& P=R.Hero();
		KnockDown(R.S,R.Foe());
		R.Send(Button::HeavyHold); R.Send(); R.AdvanceTicks(P.Windup+7);
		if (R.Count(TEXT("hit"),TEXT("execute")) || R.Count(TEXT("loose"),TEXT("loose"))!=1)
			return Fail(TEXT("ranged execution distance limit"));
	}
	{
		FRange R;
		auto& P=R.Hero(); auto& B=R.Foe();
		P.Boons={TEXT("deep_voice"),TEXT("toll"),TEXT("aftersound"),TEXT("last_leaf")};
		auto& Near=R.Target(1.3f,2); auto& Far=R.Target(0,8);
		B.MaxStagger=30;
		Poise(R.S,B,25,P.Id);
		if (B.Action!=TEXT("staggered") || !Near.Combat.Rung || Far.Combat.Rung)
			return Fail(TEXT("bronze chord rings nearby targets on stagger"));
		Hurt(R.S,P,100,&B);
		if (P.Shield!=40) return Fail(TEXT("Last Leaf triggers below 30 percent"));
		Hurt(R.S,P,41,&B);
		if (P.Hp!=39 || P.Shield) return Fail(TEXT("Last Leaf triggers once per Watch"));
		ResetWatch(R.S,P); P.Hp=140;
		Hurt(R.S,P,100,&B);
		if (P.Shield!=40) return Fail(TEXT("Last Leaf replenishes on reset"));
	}
	{
		FRange R(TEXT("kandelaptes"),5);
		auto& P=R.Hero(); auto& B=R.Foe(); P.Fervour=60;
		R.Send(Button::SkillQ); R.AdvanceTicks(10);
		Hit(R.S,B,P,TEXT("overhead"),14,0,UE_PI);
		if (P.Fervour!=35 || P.Cooldowns[0]<=R.S.Tick || R.S.Fields.Num()!=1)
			return Fail(TEXT("oil cannot refund once it lands"));
	}
	{
		FRange R(TEXT("alchemist"),5);
		auto& P=R.Hero(); auto& B=R.Foe();
		R.S.State=TEXT("drowned");
		R.AdvanceTicks(1);
		Zone(R.S,P,TEXT("oil"),0,5,3,600);
		FireAt(R.S,0,5,1);
		R.AdvanceTicks(239);
		if (R.Count(TEXT("impact"),TEXT("steam"))!=1 || B.Combat.Burning)
			return Fail(TEXT("wet oil does not repeat a steam burst every tick"));
		R.AdvanceTicks(1);
		if (R.Count(TEXT("impact"),TEXT("steam"))!=2) return Fail(TEXT("lit oil reacts again after four seconds"));
	}
	{
		FRange R;
		R.S.Online=true; R.S.Freeze=0;
		R.Send(Button::Light); R.AdvanceTicks(11);
		if (R.Hero().FrozenUntil!=R.S.Tick+3 || R.Foe().FrozenUntil!=R.S.Tick+3)
			return Fail(TEXT("online hit stop is independent of host accessibility settings"));
	}
	{
		FRange R(TEXT("martim"),15);
		auto& Team=R.Target(0,4.8f,TEXT("quadriga"));
		R.Send(Button::Light); R.AdvanceTicks(18);
		const auto* E=R.Event(TEXT("hit"),TEXT("thrust_1"));
		// The longer thrust now covers the centre of the team here. An
		// aimed strike on the chest wins over the two off-centre bridles.
		if (!E || E->Target!=Team.Id || E->Damage!=18 || Team.Enemy.ImpactRegion!=4 || E->Y>=2 || E->Z>=3.15f)
			return Fail(TEXT("Quadriga chest contact from a centred 4.8 metre thrust"));
	}
	{
		FRange R(TEXT("martim"),15);
		auto& Team=R.Target(0,4.9f,TEXT("quadriga"));
		R.Send(Button::Light); R.AdvanceTicks(18);
		const auto* E=R.Event(TEXT("hit"),TEXT("thrust_1"));
		if (!E || E->Target!=Team.Id || E->Damage!=20 || Team.Enemy.LastHead<0 || E->Y<2 || E->Z>=3.15f)
			return Fail(TEXT("Quadriga spear contact reaches a bridle and wears its head"));
	}
	{
		FRange R(TEXT("martim"),15);
		auto& Team=R.Target(0,6.8f,TEXT("quadriga")); Team.Yaw=0;
		R.Send(Button::Light); R.AdvanceTicks(18);
		const auto* E=R.Event(TEXT("hit"),TEXT("thrust_1"));
		if (!E || E->Target!=Team.Id || E->Damage!=15 || Team.Enemy.ImpactRegion!=5 || E->Z>=3 || Team.Stagger<9)
			return Fail(TEXT("Quadriga rear car is hittable outside the central capsule"));
	}
	{
		FRange R(TEXT("toxotes"),15);
		auto& Team=R.Target(0,7,TEXT("quadriga")); Team.Yaw=0;
		Zone(R.S,Team,TEXT("column"),0,1.7f,.5f,180);
		R.Send(Button::Light); R.AdvanceTicks(30);
		if (R.Count(TEXT("hit")) || Team.Enemy.PendingRegion>=0) return Fail(TEXT("a blocked projectile leaves no pending Quadriga hit"));
		R.S.Fields.Reset();
		R.AdvanceTicks(6); R.Send(Button::Light); R.AdvanceTicks(30);
		const auto* E=R.Event(TEXT("hit"));
		if (!E || E->Target!=Team.Id || E->Z>=3 || Team.Enemy.ImpactRegion!=5 || Team.Enemy.PendingRegion>=0)
			return Fail(TEXT("a moving projectile hits the Quadriga car first"));
	}
	{
		FRange R(TEXT("martim"),15);
		auto& P=R.Hero(); auto& Echo=R.Target(0,2,TEXT("echo"));
		Echo.Boons.Add(TEXT("gold_answer"));
		Echo.Act(R.S.Tick,TEXT("guard"),19);
		P.Build.Talents.Add(TEXT("bleed"));
		FImpact H{TEXT("sweep_3"),27,14,0};
		H.bWeapon=H.bFinisher=true;
		R.AdvanceTicks(7);
		if (Connect(R.S,P,Echo,H)!=TEXT("perfect") || Echo.Hp!=5000 || Echo.Stagger || Echo.Combat.Bleeding ||
			P.Fervour || !P.Combat.Gilded) return Fail(TEXT("Echo parry rejects on-hit effects and copies Gold Answer"));
		R.AdvanceTicks(1);
		if (Connect(R.S,P,Echo,H)==TEXT("perfect") || Echo.Hp!=4973 || !Echo.Combat.Bleeding)
			return Fail(TEXT("Echo parry ends exactly eight ticks after the guard starts"));
	}
	{
		FRange R(TEXT("martim"),15);
		auto& P=R.Hero(); auto& Echo=R.Target(0,2,TEXT("echo"));
		Echo.Act(R.S.Tick,TEXT("guard"),19);
		FImpact H{TEXT("heavy"),36,28,0};
		H.bWeapon=H.bHeavy=true; H.Power=1;
		Connect(R.S,P,Echo,H);
		Hit(R.S,P,Echo,TEXT("rear"),10,0,UE_PI);
		Hit(R.S,P,Echo,TEXT("red"),10,0,0,true);
		Pulse(R.S,P,P.X,P.Z,3,TEXT("great_bell"),20,10,TEXT("bronze"));
		if (Echo.Hp!=4901 || Echo.Stagger<=28) return Fail(TEXT("Echo has heavy, flanking, red and area counterplay"));
	}
	{
		FRange R(TEXT("toxotes"),15);
		auto& P=R.Hero(); auto& Echo=R.Target(0,4,TEXT("echo"));
		Echo.Act(R.S.Tick,TEXT("guard"),19);
		EmitShot(R.S,P,Weapon(P.Kind).Light[0],0,Echo.Id,0,0);
		R.AdvanceTicks(5);
		if (R.S.Shots.Num()!=1 || R.S.Shots[0].Friendly || R.S.Shots[0].By!=Echo.Id || R.S.Shots[0].Vz>=0)
			return Fail(TEXT("Echo turns a direct arrow back on its shooter"));
		R.AdvanceTicks(12);
		if (Echo.Hp!=5000 || P.Hp!=86 || R.Count(TEXT("hit"))!=2 || R.Count(TEXT("land"))!=1 || !R.S.Shots.IsEmpty())
			return Fail(TEXT("a turned arrow lands once and does not pass through the shooter"));
	}
	{
		FRange R(TEXT("martim"),15);
		auto& P=R.Hero(); auto& Echo=R.Target(0,2,TEXT("echo"));
		Echo.Boons.Add(TEXT("deep_voice"));
		R.Send(Button::Guard);
		if (Hit(R.S,Echo,P,TEXT("chain_1"),20,0,UE_PI)!=TEXT("perfect") || P.Stamina!=110)
			return Fail(TEXT("Deep Voice costs no stamina on perfect guard"));
		R.AdvanceTicks(12);
		if (Hit(R.S,Echo,P,TEXT("chain_1"),20,0,UE_PI)!=TEXT("guarded") || FMath::Abs(P.Stamina-93.2f)>.001f)
			return Fail(TEXT("Echo's Deep Voice increases ordinary guard cost by 20 percent"));
	}
#if defined(WITH_ENGINE) && WITH_ENGINE && !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(),TEXT("VigilCombatReference"))) return CheckReference(Error);
#endif
	return true;
}
} // namespace VigilCombat
