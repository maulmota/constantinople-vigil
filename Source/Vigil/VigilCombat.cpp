#include "VigilCombat.h"

#include "VigilEnemies.h"
#include "VigilKeeper.h"
#include "VigilSkills.h"

namespace VigilCombat
{
using namespace Detail;
namespace Button = VigilButton;
namespace Condition = VigilCondition;

void InitHero(FVigilBody& B)
{
	const auto& K = Kit(B.Kind,B.Build.WeaponSet);
	B.Combat = {};
	B.MaxHp = B.Hp = FMath::RoundToFloat(K.Health*B.Build.Health);
	B.MaxStamina = B.Stamina = FMath::RoundToFloat(K.Stamina*B.Build.Stamina);
	B.MaxStagger = B.Stagger = 0;
	B.MaxFervour = 100;
	B.Fervour = B.Shield = B.Charge = 0;
	B.Radius = .43f; B.Height = 1.82f; B.Flasks = 3; B.SecondWind = true;
}

void ResetWatch(FVigilSim& S, FVigilBody& B)
{
	// End the timed ward, but keep any unspent Last Leaf shield in the
	// first campaign. It may trigger once more in the following Watch.
	if (S.Original) EndLeaf(S,B,false);
	// Normal skill cooldowns survive a Watch transition. So do the two
	// sequential Q recoveries, the selected tank and the passive gates.
	auto& C=B.Combat;
	FVigilCombatState Fresh;
	Fresh.OilCharges=C.OilCharges; Fresh.OilRecharge=C.OilRecharge;
	Fresh.QueuedRefund=C.QueuedRefund; Fresh.bBrine=C.bBrine;
	Fresh.OpenEyeReady=C.OpenEyeReady; Fresh.BellReady=C.BellReady;
	C=MoveTemp(Fresh);
	B.Combo = B.Conditions = B.FrozenUntil = B.Target = 0;
	B.Vx = B.Vz = B.Charge = B.ReviveProgress = 0;
	if (!S.Original) B.Shield = 0;
	B.Input.Buttons = 0;
	B.Input.Mx = B.Input.Mz = 0;
	if (B.Live()) B.Act(S.Tick,TEXT("locomotion"));
}

void Input(FVigilSim& S, FVigilBody& B, const FVigilInput& Command)
{
	auto& C = B.Combat;
	auto& I = B.Input;
	int32 Buttons=Command.Buttons;
	if (Buttons<0) return;
	if (Buttons&Button::CancelCharge)
	{
		// Resolve the edge even during hit stop. A later unheld frame can
		// never turn this cancellation into an unintended attack on release.
		Buttons&=Button::Guard|Button::Dodge|Button::Sprint;
		C.bHeld=false;
		C.Buffered=C.Expiry=0;
		if (B.Action==TEXT("charge") || C.DeferredCost>0)
		{
			B.Charge=C.Refund=0;
			B.Combo=C.Chain=C.ChargeStart=0;
			Act(S,B,TEXT("locomotion"));
		}
	}
	if (!(Buttons&Button::Interact)) Buttons&=~Button::InteractTargetMask;
	// Both network hosts repeat the last intent between packets. Once the
	// host has released its toggle, only a fresh intent may rearm that tag.
	const int32 Tag=Buttons&Button::InteractTargetMask;
	if (Tag && Command.Seq>0 && Command.Seq==I.Seq && Tag!=(I.Buttons&Button::InteractTargetMask))
		Buttons&=~(Button::Interact|Button::InteractTargetMask);
	const bool GuardEdge=(Buttons&Button::Guard) && !(I.Buttons&Button::Guard);
	if ((Buttons&Button::InteractTargetMask) && (GuardEdge || (Buttons&(Button::Presses|Button::HeavyHold))))
		Buttons&=~(Button::Interact|Button::InteractTargetMask);
	if (GuardEdge)
	{
		// Buffer a parry for at most 100 ms. Holding guard through a long
		// recovery must not create a brand-new perfect window at its end.
		const int32 Edge=S.Tick+1;
		const int32 Ready=FMath::Max(B.FrozenUntil,B.ActionTick+B.Duration());
		C.GuardStart = Ready-Edge <= 6 ? Edge : -100000;
	}
	if (!(Buttons&Button::Guard)) C.GuardStart=-100000;
	I=Command;
	I.Buttons=Buttons;
	if (!FMath::IsFinite(I.Aim) || FMath::Abs(I.Aim) > 1.e5f) I.Aim = B.Yaw;
	I.Aim=Delta(I.Aim);
	if (!FMath::IsFinite(I.Mx) || !FMath::IsFinite(I.Mz)) I.Mx=I.Mz=0;
	I.Mx=FMath::Clamp(I.Mx,-1.f,1.f); I.Mz=FMath::Clamp(I.Mz,-1.f,1.f);
	const float Scale=FMath::Max(1.f,Length(I.Mx,I.Mz));
	I.Mx/=Scale; I.Mz/=Scale;
	if (Buttons&Button::Presses)
	{
		C.Buffered=Buttons&Button::Presses;
		C.Expiry=S.Tick+12;
		C.bHeld=(Buttons&Button::HeavyHold)!=0;
	}
	if (!(Buttons&Button::HeavyHold)) C.bHeld=false;
}

bool Guarding(const FVigilBody& B)
{
	return (B.Action == TEXT("guard") && !Weapon(B.Kind,B.Build.WeaponSet).bAim) || B.Action == TEXT("guard_thrust") ||
		B.Action == TEXT("guard_hit") || B.Action == TEXT("perfect_guard") || B.Action == TEXT("shield_rush") ||
		B.Action == TEXT("buckler_check");
}

namespace Detail
{
#include "VigilBoons.inl"

void Act(FVigilSim& S, FVigilBody& B, FName Action, int32 W, int32 A, int32 R)
{
	auto& C=B.Combat;
	if ((B.Action == TEXT("spill_oil") || B.Action == TEXT("illuminate")) && !C.bContacted &&
		(Action == TEXT("hit_light") || Action == TEXT("hit_heavy") || Action == TEXT("down")))
	{
		B.Fervour=FMath::Min(B.MaxFervour,B.Fervour+Cost(B,0));
		RefundOil(S,B);
	}
	if (C.bRiposte && C.bContacted) { C.BorrowedUntil=0; C.BorrowedDamage=0; }
	B.Act(S.Tick,Action,W,A,R);
	C.Executions=0;
	C.LastDash=C.LastActive=C.LastPulse=-1;
	C.bContacted=C.bCountered=C.bRiposte=C.bPressurised=C.bStopped=false;
	C.DeferredCost=0;
	C.LaunchUntil=0;
	C.Struck.Reset();
	B.Y=0;
}

void Swing(FVigilSim& S, FVigilBody& B, const FMove& M)
{
	Act(S,B,M.Id,M.Windup,M.Active,M.Recovery);
	if (B.Kind == TEXT("spatharios") && S.Tick < B.Combat.RiposteUntil && M.Stamina > 0)
	{
		B.Combat.bRiposte=true;
		B.Windup=FMath::Max(1,B.Windup/2);
	}
}

static void Spend(FVigilSim& S, FVigilBody& B, float Amount)
{
	B.Stamina=FMath::Max(0.f,B.Stamina-Amount);
	B.Combat.Regen=S.Tick+33;
}

void Gain(FVigilBody& B, float Amount)
{
	B.Fervour=FMath::Min(B.MaxFervour,B.Fervour+Amount*B.Build.FervourGain);
}

void Heal(FVigilSim& S, FVigilBody& B, float Amount)
{
	if (!B.Live()) return;
	const float Net=FMath::Min(B.MaxHp-B.Hp,FMath::RoundToFloat(Amount*(S.State == TEXT("burning") ? .75f : 1.f)));
	if (Net <= 0) return;
	B.Hp += Net;
	auto& E=S.Emit(TEXT("heal"),B.Id,B.Id);
	E.X=B.X; E.Y=B.Height; E.Z=B.Z; E.Amount=Net;
}

void Assist(FVigilSim& S, FVigilBody& B, float Progress)
{
	if (!B.DownUntil || B.Out || B.RungOut) return;
	auto& C=B.Combat;
	if (C.ReviveTick!=S.Tick)
	{
		// Fields run before Status, so they must also notice a missed tick.
		C.ReviveBase=C.ReviveTick==S.Tick-1 ? B.ReviveProgress : 0.f;
		C.ReviveTick=S.Tick;
		B.ReviveProgress=C.ReviveBase;
	}
	// Each helper starts from the same progress. Only the best rate counts.
	B.ReviveProgress=FMath::Max(B.ReviveProgress,C.ReviveBase+Progress);
	if (B.ReviveProgress >= .99999f) Revive(S,B);
}

void Pin(FVigilSim& S, FVigilBody& B, int32 Ticks)
{
	if (B.IsBoss() || !Available(B)) return;
	B.Combat.Pinned=FMath::Max(B.Combat.Pinned,S.Tick+Ticks);
	B.Conditions |= Condition::Pinned;
}

static void Drive(FVigilSim& S, FVigilBody& P, float Base, float Run, bool Strafe, bool Attacking)
{
	if (P.Conditions&Condition::Pinned) { if (!Attacking) P.Yaw=P.Input.Aim; return; }
	const auto& I = P.Input;
	const float Magnitude = Length(I.Mx,I.Mz);
	const float Heading = Magnitude > .0001f ? FMath::Atan2(I.Mx,I.Mz) : I.Aim;
	const float Forward = FMath::Cos(Heading-I.Aim);
	float Limit = Base*(P.Combat.Soaked ? .85f : 1.f)*(1.f-FMath::Clamp(P.Combat.Slow,0.f,1.f));
	if (Strafe && Forward < 0) Limit *= 1+.2f*Forward;
	if (!Attacking && P.Action != TEXT("guard") && Magnitude && (I.Buttons&Button::Sprint) &&
		Forward>=.7f && P.Stamina>=.1f)
	{
		Limit *= 1.25f;
		Spend(S,P,.1f);
	}
	const float Speed=FMath::Min(Length(P.Vx,P.Vz),Run*1.25f);
	const float Desired=Limit*FMath::Min(1.f,Magnitude);
	const float Angle=Speed>.00001f ? FMath::Atan2(P.Vx,P.Vz) : Heading;
	const float Diff=Delta(Heading-Angle);
	const bool Plant=Desired>0 && FMath::Abs(Diff)>120*Rad;
	const float Path=Plant || Desired<=0 ? Angle : Angle+FMath::Clamp(Diff,-14*Rad,14*Rad);
	const float Target=Plant ? 0.f : Desired;
	const float Brake=FMath::Max3(Base,Speed,Run-Base)/(Plant || Attacking ? 5.f : 7.f);
	const float Next=Speed>Target ? FMath::Max(Target,Speed-Brake) : FMath::Min(Target,Speed+Limit/9.f);
	if (Strafe && !Attacking) P.Yaw=I.Aim;
	else if (!Attacking)
	{
		const float Slow=1-FMath::Min(1.f,Speed/FMath::Max(.01f,Base));
		const float Step=(12+6*Slow)*Rad;
		const float Turn=Delta(Heading-P.Yaw);
		P.Yaw=Delta(P.Yaw+(FMath::Abs(Turn)>UE_PI-.0002f ? Step : FMath::Clamp(Turn,-Step,Step)));
	}
	if (Next>.0071f || Target>0) Advance(S,P,Path,Next*Vigil::Dt);
}

static void ShootStep(FVigilSim& S, FVigilBody& P, const FMove& M)
{
	P.Yaw=P.Input.Aim;
	if (M.MoveShare <= 0) return;
	float Share=Talent(P,TEXT("loose_step")) ? (1+M.MoveShare)*.5f : M.MoveShare;
	const auto& W=Weapon(P.Kind,P.Build.WeaponSet);
	if (W.bAim && (P.Input.Buttons&Button::Guard)) Share=FMath::Min(Share,W.GuardSpeed);
	const float Run=Kit(P.Kind,P.Build.WeaponSet).RunSpeed;
	Drive(S,P,Run*Share,Run,true,true);
}

// In the original frame order, players stepped before enemies took their
// knockback. Use that same start-of-tick target for steering and footwork.
// Strike tests below still sweep the entire pair of paths.
struct FApproach
{
	float Gap, Angle;
	FApproach(const FVigilBody& P, const FVigilBody& B)
		: Gap(Length(B.PrevX-P.X,B.PrevZ-P.Z)-B.Radius),
		  Angle(FMath::Atan2(B.PrevX-P.X,B.PrevZ-P.Z)) {}
};

static void Aim(FVigilSim& S, FVigilBody& P, const FMove& M)
{
	P.Yaw=P.Input.Aim;
	float Best=MAX_flt;
	for (const auto& B : S.Bodies)
	{
		if (B.IsHero() || !Available(B)) continue;
		const FApproach A(P,B);
		if (A.Gap>M.Reach+M.Step || FMath::Abs(Delta(A.Angle-P.Input.Aim))>35*Rad ||
			S.Blocked(P.X,P.Z,B.PrevX,B.PrevZ)) continue;
		const float Score=P.Input.LockId==B.Id ? -1.f : A.Gap;
		if (Score < Best) { Best=Score; P.Yaw=A.Angle; }
	}
}

static void Stride(FVigilSim& S, FVigilBody& P, const FMove& M)
{
	// The first bow shove and staff sweep carry the fighter's incoming
	// momentum on the opening tick, even though neither adds a lunge.
	if (P.Windup <= 0 || (!S.Original && M.Step<=0) || (P.Conditions&Condition::Pinned)) return;
	const int32 Age = S.Tick-P.ActionTick;
	const int32 Remaining = 5-Age;
	// Remove the last authored step from measured velocity before carrying
	// the run into a lunge, otherwise every frame lengthens the attack.
	float Step=M.Step/P.Windup;
	if (Remaining > 1)
	{
		const float U=FMath::Sin(P.Yaw), V=FMath::Cos(P.Yaw);
		const float OldStride=Age ? FMath::Clamp((P.Vx*U+P.Vz*V)*Vigil::Dt,0.f,Step) : 0.f;
		const float Keep=float(Remaining-1)/Remaining;
		S.Move(P,(P.Vx*Vigil::Dt-U*OldStride)*Keep,(P.Vz*Vigil::Dt-V*OldStride)*Keep);
	}
	for (const auto& B : S.Bodies)
	{
		if (B.IsHero() || !Available(B)) continue;
		const FApproach A(P,B);
		if (FMath::Abs(Delta(A.Angle-P.Yaw))<=35*Rad)
			Step=FMath::Min(Step,FMath::Max(0.f,A.Gap-P.Radius-.1f));
	}
	if (Step>0) Advance(S,P,P.Yaw,Step);
}

static bool CloseRange(FVigilSim& S, const FVigilBody& P, const FWeapon& W)
{
	if (!W.bAim) return true;
	for (const auto& B : S.Bodies)
	{
		if (B.IsHero() || !Available(B)) continue;
		const FApproach A(P,B);
		if (A.Gap<=W.Close.Reach+W.Close.Step && FMath::Abs(Delta(A.Angle-P.Input.Aim))<=.5f*W.Close.Width*Rad &&
			!S.Blocked(P.X,P.Z,B.PrevX,B.PrevZ)) return true;
	}
	return false;
}

static void Dodge(FVigilSim& S, FVigilBody& P, const FMove* M, int32 Age)
{
	auto& C=P.Combat;
	if (!(C.Buffered&Button::Dodge)) return;
	int32 Cancel=P.Duration();
	if (M && M->Projectile==TEXT("bolt") && M->Stamina>0) Cancel=P.Windup+P.Active+P.Recovery/2;
	else if (M) Cancel = M->Cancel+(M == &Weapon(P.Kind,P.Build.WeaponSet).Heavy ? P.Windup-M->Windup : 0);
	else if (P.Action == TEXT("dodge")) Cancel=25;
	else if (P.Action == TEXT("perfect_guard") || P.Action == TEXT("wildfire")) Cancel=0;
	if (Age < Cancel) return;
	float Price=22*P.Build.DodgeCost;
	for (const FName Oath : S.Oaths) if (Oath == TEXT("heavy_hands")) Price*=1.4f;
	if (Talent(P,TEXT("light_sandals"))) Price*=.85f;
	Price=FMath::Min(Price,.6f*P.MaxStamina);
	if (P.Stamina < Price) return;
	Spend(S,P,Price);
	C.Buffered=P.Combo=0;
	P.Charge=0;
	Act(S,P,TEXT("dodge"),0,17,13);
	C.Pinned=0; P.Conditions&=~Condition::Pinned;
	const bool River=Boon(P,TEXT("river_step"));
	C.bRiverStep=C.Soaked && River;
	const auto& I=P.Input;
	P.Yaw=I.Mx || I.Mz ? FMath::Atan2(I.Mx,I.Mz) : I.Aim;
	if (Talent(P,TEXT("restock"))) C.bInstant=true;
	if (P.Kind == TEXT("alchemist"))
	{
		C.PressureUntil=S.Tick+(Talent(P,TEXT("quick_pump")) ? 360 : 240);
		if (Boon(P,TEXT("two_tanks")))
		{
			C.bBrine=!C.bBrine;
			BoonImpact(S,P,TEXT("two_tanks"),C.bBrine ? TEXT("water") : TEXT("fire")).On=C.bBrine;
		}
	}
	C.Grace=FMath::Max(C.Grace,S.Tick+P.Active);
	P.Conditions|=Condition::Invulnerable;
	auto& E=S.Emit(TEXT("dodge"),P.Id);
	if (River) { E.Move=TEXT("river_step"); E.Element=TEXT("water"); E.Power=C.bRiverStep ? 1.f : .5f; }
	E.X=P.X; E.Z=P.Z; E.Dx=FMath::Sin(P.Yaw); E.Dz=FMath::Cos(P.Yaw); E.Yaw=P.Yaw;
}

static bool Charge(FVigilSim& S, FVigilBody& P, const FMove& Heavy)
{
	auto& C=P.Combat;
	const int32 Held=S.Tick-C.ChargeStart;
	P.Yaw=P.Input.Aim;
	P.Charge=FMath::Clamp(float(Held-11)/43.f,0.f,1.f);
	if (P.Input.Buttons&Button::HeavyHold)
	{
		if (!Heavy.Projectile.IsNone()) ShootStep(S,P,Heavy);
		return true;
	}
	if (P.Stamina < Heavy.Stamina) { Act(S,P,TEXT("locomotion")); return false; }
	P.Charge=FMath::Min(P.Charge,(P.Stamina-Heavy.Stamina)/(32.f-Heavy.Stamina));
	C.bPatient=P.Stamina>=P.MaxStamina;
	C.Refund=Heavy.Stamina+P.Charge*(32.f-Heavy.Stamina);
	Spend(S,P,C.Refund);
	Swing(S,P,Heavy);
	P.Windup=C.bInstant ? 0 : FMath::Max(7,P.Windup-Held);
	C.bInstant=false;
	if (!Heavy.Projectile.IsNone()) ShootStep(S,P,Heavy);
	else { Aim(S,P,Heavy); Stride(S,P,Heavy); }
	return true;
}
} // namespace Detail

static bool CanUse(const FVigilSim& S, const FVigilBody& P, int32 Target)
{
	// Lamp numbers start at one. The remaining space contains hero IDs.
	// A stale toggle is released, never demoted to an untargeted hold.
	if (Target<=0) return false;
	if (Target<=12)
	{
		const int32 J=Target-1;
		return !((S.Lamps|VigilKeeper::LockedLamps(S))&(1<<J)) && Sq(P.X-Lamps[J].X)+Sq(P.Z-Lamps[J].Z)<=4 &&
			!S.Blocked(P.X,P.Z,Lamps[J].X,Lamps[J].Z);
	}
	const auto* Ally=S.Find(Target-12);
	return Ally && Ally->Id!=P.Id && Ally->IsHero() && !Ally->Out && !Ally->RungOut &&
		Ally->DownUntil>S.Tick && Dist(P,*Ally)<=2 && !S.Blocked(P.X,P.Z,Ally->X,Ally->Z);
}

static int32 UseTarget(const FVigilSim& S, FVigilBody& P)
{
	const int32 Target=(P.Input.Buttons&Button::InteractTargetMask)>>Button::InteractTargetShift;
	if (Target && (P.Input.Buttons&Button::Interact) && !CanUse(S,P,Target))
	{
		P.Input.Buttons&=~(Button::Interact|Button::InteractTargetMask);
		return 0;
	}
	return Target;
}

void Player(FVigilSim& S, FVigilBody& P)
{
	if (!P.Live() || S.Tick < P.FrozenUntil) return;
	const int32 Target=UseTarget(S,P);
	auto& C=P.Combat;
	const auto& I=P.Input;
	const auto& W=Weapon(P.Kind,P.Build.WeaponSet);
	const auto& K=Kit(P.Kind,P.Build.WeaponSet);
	const int32 T=S.Tick;
	const int32 Age=T-P.ActionTick;
	P.LastSeq=I.Seq;
	if (T > C.Expiry) C.Buffered=0;
	if (T > C.Chain) P.Combo=0;
	if (T >= C.Regen && P.Stamina < P.MaxStamina)
	{
		float Rate=34*Vigil::Dt;
		if (Guarding(P)) Rate*=.25f;
		if (P.Conditions&Condition::Standard) Rate*=1.4f;
		for (int32 J=0; J<12; ++J)
			if ((S.Lamps&(1<<J)) && Sq(P.X-Lamps[J].X)+Sq(P.Z-Lamps[J].Z) < 25)
			{ Rate*=1.15f; break; }
		P.Stamina=FMath::Min(P.MaxStamina,P.Stamina+Rate);
	}
	if (P.Action == TEXT("execute") && Age < P.Duration()) return;
	// Finish a drink before accepting a buffered dodge on its last tick.
	// An interruption changes the action and never reaches this point.
	if (P.Action==TEXT("flask") && Age>=P.Duration())
	{
		Heal(S,P,.45f*P.MaxHp*(S.Oaths.Contains(TEXT("shallow_cup")) ? .75f : 1.f));
		FlaskBoons(S,P);
	}
	const auto* M=MoveFor(P);
	if (M && M->Projectile==TEXT("bolt") && Age==P.Windup+P.Active+P.Recovery/2 && C.LastPulse!=Age)
	{
		// Resuming local hit stop can revisit the same action age.
		C.LastPulse=Age;
		Windlass(S,P);
	}
	Dodge(S,P,M,Age);
	if (P.Action == TEXT("dodge") && T-P.ActionTick<P.Duration())
	{
		if (Boon(P,TEXT("ember_step")) && (T-P.ActionTick)%10 == 0) Zone(S,P,TEXT("fire"),P.X,P.Z,1.25f,150);
		// Wetness is sampled at take-off. Crossing a tide mid-roll cannot
		// shorten a committed dodge or unexpectedly extend its landing.
		const float Distance=C.bRiverStep ? 4.75f : Boon(P,TEXT("river_step")) ? 4.275f : 3.8f;
		Advance(S,P,P.Yaw,Distance/30.f);
		return;
	}
	if (M && C.DeferredCost>0 && Age == P.Windup)
	{
		if (I.Buttons&Button::HeavyHold)
		{
			C.ChargeStart=P.ActionTick;
			Act(S,P,TEXT("charge"));
			P.Combo=0;
		}
		else { Spend(S,P,C.DeferredCost); C.DeferredCost=0; }
	}
	if (P.Action == TEXT("charge") && Charge(S,P,W.Heavy)) return;
	if (P.Duration() && T-P.ActionTick < P.Duration())
	{
		Sustain(S,P,Age);
		if (M && !M->Projectile.IsNone()) ShootStep(S,P,*M);
		else if (M && M->Step > 0 && Age<P.Windup) Stride(S,P,*M);
		return;
	}
	P.Charge=0;
	if (P.Duration()) Act(S,P,TEXT("locomotion"));
	if (I.Buttons&Button::Interact)
	{
		// Carrying a lost name home is the only way to relight its lamp.
		// A rescuer beside the same socket may still help another player.
		const int32 Unavailable=S.Lamps|VigilKeeper::LockedLamps(S);
		for (int32 J=0; J<12; ++J)
			if ((!Target || Target==J+1) && !(Unavailable&(1<<J)) && Sq(P.X-Lamps[J].X)+Sq(P.Z-Lamps[J].Z)<=4)
			{
				S.Lamps|=1<<J;
				if (Target) P.Input.Buttons&=~(Button::Interact|Button::InteractTargetMask);
			}
		for (auto& Ally : S.Bodies)
		{
			if (Target && Target-12!=Ally.Id) continue;
			if (!Ally.IsHero() || !Ally.DownUntil || Dist(P,Ally)>2 || S.Blocked(P.X,P.Z,Ally.X,Ally.Z)) continue;
			if (P.Action != TEXT("revive")) Act(S,P,TEXT("revive"));
			P.Yaw=Yaw(P,Ally);
			Assist(S,Ally,Talent(P,TEXT("steady_voice")) ? 1.f/120.f : 1.f/180.f);
			if (Target && Ally.Live()) P.Input.Buttons&=~(Button::Interact|Button::InteractTargetMask);
			if (Ally.Live() && Talent(P,TEXT("kind_hands"))) Heal(S,P,24);
			return;
		}
	}
	if ((C.Buffered&Button::Flask) && P.Flasks>0 && P.Hp<P.MaxHp)
	{
		--P.Flasks; C.Buffered=0;
		Act(S,P,TEXT("flask"),66);
		return;
	}
	if ((C.Buffered&Button::SkillQ) && Cast(S,P,0)) return;
	if ((C.Buffered&Button::SkillE) && Cast(S,P,1)) return;
	if ((C.Buffered&Button::SkillR) && Cast(S,P,2)) return;
	const bool Block=(I.Buttons&Button::Guard)!=0;
	if (C.Buffered&Button::Light)
	{
		const bool Close=Block && CloseRange(S,P,W);
		const auto& Move=Close ? W.Close : W.Light[P.Combo%3];
		if (P.Stamina >= Move.Stamina)
		{
			C.bPatient=P.Stamina>=P.MaxStamina;
			Swing(S,P,Move);
			C.DeferredCost=C.bHeld && !Close && !C.bInstant ? Move.Stamina : 0.f;
			if (!C.DeferredCost) Spend(S,P,Move.Stamina);
			P.Combo=Close ? 0 : P.Combo%3+1;
			C.Buffered=0;
			if (!Move.Projectile.IsNone())
			{
				if (C.bInstant) { P.Windup=0; C.bInstant=false; }
				ShootStep(S,P,Move);
			}
			else { Aim(S,P,Move); Stride(S,P,Move); }
			C.Chain=T+P.Duration()+42;
			return;
		}
	}
	else if ((I.Buttons&Button::HeavyHold) && P.Stamina>=W.Heavy.Stamina)
	{
		Act(S,P,TEXT("charge"));
		C.ChargeStart=T; P.Combo=0; P.Yaw=I.Aim;
		if (!W.Heavy.Projectile.IsNone()) ShootStep(S,P,W.Heavy);
		return;
	}
	const FName NextAction=Block ? TEXT("guard") : TEXT("locomotion");
	if (P.Action != NextAction) Act(S,P,NextAction);
	const float Haste=T<C.Haste ? 1.3f : 1.f;
	Drive(S,P,(Block ? K.WalkSpeed*W.GuardSpeed : K.RunSpeed)*Haste,K.RunSpeed*Haste,Block||I.LockId,false);
}

void PredictMove(FVigilFrame& F, FVigilBody& P, const FVigilInput& Intent)
{
	if (!F.Fighting() || F.Paused || !P.IsHero() || !P.Live() || F.Tick<P.FrozenUntil ||
		(P.Action!=TEXT("locomotion") && P.Action!=TEXT("guard"))) return;

	// Reuse actual input normalization, stamina, steering and collision. Only
	// guard and sprint are replayable. Combat and all other actors stay on
	// server time, including impulses, damage, pickups and revive progress.
	FVigilSim Step;
	Step.Tick=F.Tick-1;
	Step.Original=F.Original;
	Step.Lamps=F.Lamps;
	FVigilInput Move=Intent;
	Move.Buttons&=Button::Guard|Button::Sprint;
	auto& C=P.Combat;
	C.Buffered=0;
	Input(Step,P,Move);
	++Step.Tick;

	// Presentation snapshots can carry just the soaked bit. A known expiry
	// wins over the bit when replay crosses the last wet tick.
	if (!C.Soaked && (P.Conditions&Condition::Soaked)) C.Soaked=MAX_int32;
	if (C.Soaked<F.Tick) C.Soaked=0;
	if (C.Pinned && C.Pinned<=F.Tick) P.Conditions&=~Condition::Pinned;
	C.Slow=C.AuraSlow;
	P.Conditions&=~(Condition::Standard|Condition::Soaked);
	for (const auto& V : F.Fields)
	{
		if (F.Tick<V.Start || F.Tick>=V.Until) continue;
		if (V.Kind==TEXT("column")) Step.Fields.Add(V);
		else if (V.Kind==TEXT("standard") && Sq(P.X-V.X)+Sq(P.Z-V.Z)<=Sq(V.R)) P.Conditions|=Condition::Standard;
		else if (V.Kind==TEXT("tide") && FMath::Abs(P.Z-V.Z)<=V.R) C.Soaked=FMath::Max(C.Soaked,F.Tick+360);
	}
	if (C.Soaked) P.Conditions|=Condition::Soaked;
	P.PrevX=P.X; P.PrevZ=P.Z;
	Player(Step,P);
	P.Vx=(P.X-P.PrevX)*Vigil::Rate;
	P.Vz=(P.Z-P.PrevZ)*Vigil::Rate;
}

void Revive(FVigilSim& S, FVigilBody& B)
{
	if (!B.IsHero() || B.RungOut || B.Out) return;
	Act(S,B,TEXT("locomotion"));
	B.DownUntil=B.FrozenUntil=B.Combat.Buffered=0;
	B.Hp=FMath::RoundToFloat(B.MaxHp*.4f);
	B.ReviveProgress=0;
	B.Combat.Grace=S.Tick+84;
	B.Conditions=Condition::Invulnerable;
	auto& E=S.Emit(TEXT("revived"),B.Id,B.Id);
	E.X=B.X; E.Z=B.Z; E.Amount=B.Hp;
}

void KnockDown(FVigilSim& S, FVigilBody& B, int32 DurationTicks)
{
	if (!Available(B) || B.Combat.ExecutionOwner) return;
	if (!B.IsHero()) VigilEnemies::Interrupt(S,B);
	Act(S,B,TEXT("staggered"),DurationTicks);
	B.Stagger=B.MaxStagger;
	if (B.IsBoss()) B.Combat.Resist=S.Tick+DurationTicks+360;
	auto& E=S.Emit(TEXT("stagger"),0,B.Id);
	E.X=B.X; E.Z=B.Z; E.Kind=B.Kind;
}

void Poise(FVigilSim& S, FVigilBody& B, float Amount, int32 By)
{
	auto& C=B.Combat;
	if (Amount <= 0 || C.ExecutionOwner || !Available(B) || B.MaxStagger <= 0 || B.Action == TEXT("staggered") ||
		C.Resist>S.Tick || B.Action == TEXT("anchor")) return;
	auto* P=S.Find(By);
	C.Decay=S.Tick+150;
	if (P)
	{
		Amount*=P->Build.Stagger;
		if (Boon(*P,TEXT("deep_voice"))) Amount*=1.2f;
		if (C.Rung && Talent(*P,TEXT("bronze_choir"))) Amount*=1.2f;
	}
	B.Stagger += Amount*(C.Rung ? 1.35f : 1.f);
	if (B.Stagger < B.MaxStagger) return;
	KnockDown(S,B);
	if (!P) return;
	if (Talent(*P,TEXT("chime"))) Gain(*P,6);
	if (VigilDeck::Chord(*P,TEXT("bronze")))
		for (auto& Other : S.Bodies)
			if (!Other.IsHero() && Other.Live() && Dist(B,Other)<=6) Apply(S,Other,TEXT("rung"),By);
}

static int32 BurnTicks(const FVigilBody* Source)
{
	return Source && (Talent(*Source,TEXT("slow_burn")) || Talent(*Source,TEXT("smoulder"))) ? 312 : 240;
}

static void Apply(FVigilSim& S, FVigilBody& B, FName StatusName, int32 By, int32 ExtraBurn)
{
	if (!Available(B) || (B.Conditions&Condition::Invulnerable) || (!S.Original && B.Combat.ExecutionOwner)) return;
	auto& C=B.Combat;
	auto* P=S.Find(By);
	if (StatusName == TEXT("burning"))
	{
		// One wet enemy can be struck both by the ignition and by a nearby
		// Scald burst. Resolve that contact as steam once, not as a second burn.
		if (!S.Original && C.LastSteam == S.Tick) return;
		if (C.Soaked)
		{
			// Steam consumes the wet coat once. A tide can replace it on
			// the very next tick, but cannot hold a target in repeated stun.
			if (!S.Original && C.LastSteam>=0 && S.Tick-C.LastSteam<4*Vigil::Rate) return;
			C.LastSteam=S.Tick;
			C.Soaked=C.Burning=0;
			B.Conditions &= ~(Condition::Burning|Condition::Soaked);
			if (B.IsHero()) Act(S,B,TEXT("hit_heavy"),20);
			else Poise(S,B,P && Talent(*P,TEXT("boiler")) ? 35.f : 20.f,By);
			auto& E=S.Emit(TEXT("impact"),By,B.Id);
			E.X=B.X; E.Z=B.Z; E.Radius=B.Radius; E.Material=TEXT("water"); E.Move=TEXT("steam");
			if (P && !B.IsHero())
			{
				if (Talent(*P,TEXT("vapour"))) Gain(*P,4);
				if (Talent(*P,TEXT("scald")))
					for (auto& Other : S.Bodies)
						if (Other.Id!=B.Id && !Other.IsHero() && Available(Other) && Other.Combat.LastSteam!=S.Tick &&
							Dist(B,Other)<=2.5f) Apply(S,Other,TEXT("burning"),By);
			}
			return;
		}
		if (!C.Burning) C.LastDot=S.Tick;
		// Compare complete durations, including the native heavy bonus, before
		// assigning credit. Later ordinary flames cannot cut the long burn short.
		const int32 Until=S.Tick+BurnTicks(P)+ExtraBurn;
		if (S.Original || Until>=C.Burning) { C.Source=By; C.Burning=Until; }
		B.Conditions|=Condition::Burning;
		FireAt(S,B.X,B.Z,B.Radius);
	}
	else if (StatusName == TEXT("soaked"))
	{
		C.Soaked=FMath::Max(C.Soaked,S.Tick+(P && Talent(*P,TEXT("salt_crust")) ? 540 : 360));
		B.Conditions|=Condition::Soaked;
	}
	else if (StatusName == TEXT("rung"))
	{
		C.Rung=FMath::Max(C.Rung,S.Tick+(P && Talent(*P,TEXT("low_note")) ? 420 : 300));
		B.Conditions|=Condition::Rung;
	}
	else if (StatusName == TEXT("gilded"))
	{
		C.Gilded=S.Tick+360;
		B.Conditions|=Condition::Gilded;
	}
	else if (StatusName == TEXT("bleeding"))
	{
		if (!C.Bleeding) C.LastBleed=S.Tick;
		C.BleedSource=By;
		C.Bleeding=FMath::Max(C.Bleeding,S.Tick+(P && Talent(*P,TEXT("long_thread")) ? 420 : 300));
		B.Conditions|=Condition::Bleeding;
	}
}

void Apply(FVigilSim& S, FVigilBody& B, FName StatusName, int32 By)
{
	Apply(S,B,StatusName,By,0);
}

namespace Detail
{
static void Fall(FVigilSim& S, FVigilBody& B, FVigilBody* By, float Dx, float Dz, bool FromBoon)
{
	auto& C=B.Combat;
	B.DeathTick=S.Tick;
	if (By) B.Killer=By->Kind;
	if (B.IsHero())
	{
		Act(S,B,TEXT("down"));
		B.DownUntil=S.Tick+(B.Downs==0 ? 1800 : B.Downs==1 ? 1200 : 720);
		++B.Downs;
		B.ReviveProgress=B.Charge=B.Shield=C.PushX=C.PushZ=0;
		// An unheld frame cannot reach a downed actor. Forget any old
		// charge or latched interaction before a later rescue.
		C.bHeld=false;
		B.Input.Buttons&=~Button::HeavyHold;
		if (B.Input.Buttons&Button::InteractTargetMask)
			B.Input.Buttons&=~(Button::Interact|Button::InteractTargetMask);
		C.Wounds.Reset(); C.PaidUntil=C.BorrowedUntil=C.RiposteUntil=0; C.BorrowedDamage=0;
		C.ReviveTick=-1;
		B.Conditions=C.Bleeding=C.Burning=C.Soaked=C.Rung=C.Gilded=C.OathUntil=C.Grace=C.Buffered=0;
		auto& E=S.Emit(TEXT("down"),B.Id,B.Id);
		E.X=B.X; E.Z=B.Z; E.Dx=Dx; E.Dz=Dz;
		return;
	}
	// Browser XP is distributed in contact order. In particular a chain
	// reaction spends the cost of its first victim before the next one.
	if (S.Original) S.PayEnemy(B);
	PassMark(S,B);
	if (By && By->IsHero())
	{
		if (Talent(*By,TEXT("burst_step")) || Talent(*By,TEXT("courier"))) By->Combat.Haste=S.Tick+96;
		if (Talent(*By,TEXT("wind"))) By->Stamina=FMath::Min(By->MaxStamina,By->Stamina+12);
		if (Talent(*By,TEXT("oars_rest"))) By->Stamina=FMath::Min(By->MaxStamina,By->Stamina+8);
	}
	VigilEnemies::Interrupt(S,B);
	Act(S,B,TEXT("death"));
	auto& E=S.Emit(TEXT("death"),B.Id,B.Id);
	E.Id=B.Id; E.Kind=B.Kind; E.X=B.X; E.Z=B.Z; E.Dx=Dx; E.Dz=Dz;
	E.Material=VigilEnemies::Material(B.Kind); E.Boss=B.IsBoss();
	if (S.Oaths.Contains(TEXT("oil_on_water"))) Zone(S,B,TEXT("fire"),B.X,B.Z,1.25f,240);
	if (!C.Burning) return;
	if (const auto* Caster=S.Find(C.Source); Caster && Talent(*Caster,TEXT("conflagration")))
		for (auto& Other : S.Bodies)
			if (!Other.IsHero() && Available(Other) && Dist(B,Other)<=3.5f) Apply(S,Other,TEXT("burning"),Caster->Id);
	if (By && VigilDeck::Chord(*By,TEXT("flame")))
	{
		Burst(S,B.X,B.Z,2.6f,TEXT("ash"),By->Id);
		// Every burning victim still bursts visibly. Only a primary kill
		// damages its neighbours, so a dense group cannot detonate itself.
		if (FromBoon && !S.Original) return;
		for (auto& Other : S.Bodies)
			if (!Other.IsHero() && Available(Other) && Dist(B,Other)<=2.6f) HurtByBoon(S,Other,25,*By,TEXT("fire"));
	}
}

static float ResolveDamage(FVigilSim& S, FVigilBody& B, float Amount, FVigilBody* By,
	FName Element, float Dx, float Dz, bool FromBoon)
{
	auto& C=B.Combat;
	if (!Available(B) || Amount<=0 || C.ExecutionOwner || (B.Conditions&Condition::Invulnerable) ||
		(B.IsHero() && S.Phase == TEXT("breath"))) return 0;
	if (B.Conditions&Condition::Standard) Amount*=.7f;
	if (C.bDome) Amount*=.4f;
	if (C.Marked>S.Tick) Amount*=1.25f;
	if (C.OathUntil>S.Tick) Amount*=.65f;
	if (Element == TEXT("fire") && Talent(B,TEXT("oilskin"))) Amount*=.5f;
	if (C.Burning)
		if (const auto* Source=S.Find(C.Source); Source && Talent(*Source,TEXT("scorch"))) Amount*=1.12f;
	Amount=FMath::RoundToFloat(Amount);
	const float Absorbed=FMath::Min(B.Shield,Amount);
	B.Shield-=Absorbed;
	Amount-=Absorbed;
	if (B.Shield<=0) B.Conditions&=~Condition::Shielded;
	bool Saved=false;
	if (C.LeafOwner)
	{
		C.LeafShield=FMath::Max(0.f,C.LeafShield-Absorbed);
		const auto* Giver=S.Find(C.LeafOwner);
		if (Amount>=B.Hp && C.SavedWatch!=S.Watch && Giver && Talent(*Giver,TEXT("second_skin")))
		{
			Amount=B.Hp-1;
			Saved=true;
			C.SavedWatch=S.Watch;
		}
	}
	if (Amount>=B.Hp && C.OathUntil>S.Tick && C.SavedWatch!=S.Watch && Talent(B,TEXT("hold_fast")))
	{
		Amount=B.Hp-1;
		C.SavedWatch=S.Watch;
		C.OathUntil=0;
	}
	B.Hp=FMath::Max(0.f,B.Hp-Amount);
	if (C.LeafOwner && C.LeafShield<=0) EndLeaf(S,B,true,Saved);
	if (!Element.IsNone() && Amount>0)
	{
		auto& E=S.Emit(TEXT("tickDamage"),By ? By->Id : 0,B.Id);
		E.X=B.X; E.Y=B.Height*.65f; E.Z=B.Z; E.Element=Element;
		E.Damage=Amount; E.Killed=B.Hp<=0;
	}
	if (B.Hp<=0) Fall(S,B,By,Dx,Dz,FromBoon);
	else if (C.LastLeafWatch != S.Watch && Boon(B,TEXT("last_leaf")) && B.Hp<.3f*B.MaxHp)
	{
		C.LastLeafWatch=S.Watch;
		B.Shield+=40;
		B.Conditions|=Condition::Shielded;
	}
	return Amount;
}

float Hurt(FVigilSim& S, FVigilBody& B, float Amount, FVigilBody* By, FName Element, float Dx, float Dz)
{
	return ResolveDamage(S,B,Amount,By,Element,Dx,Dz,false);
}

float HurtByBoon(FVigilSim& S, FVigilBody& B, float Amount, FVigilBody& By, FName Element, float Dx, float Dz)
{
	return ResolveDamage(S,B,Amount,&By,Element,Dx,Dz,true);
}

bool GoldenHour(FVigilSim& S, bool bHostile)
{
	int32& Ready=bHostile ? S.EchoGoldenHourReady : S.GoldenHourReady;
	if (S.Tick<Ready) return false;
	for (const auto& Ally:S.Bodies)
		if ((bHostile ? Ally.Kind==TEXT("echo") : Ally.IsHero()) && Ally.Live() && Ally.Hp<Ally.MaxHp)
		{
			Ready=S.Tick+3*Vigil::Rate;
			return true;
		}
	return false;
}

static void Shatter(FVigilSim& S, FVigilBody& B, FVigilBody& P)
{
	B.Combat.Gilded=0;
	B.Conditions&=~Condition::Gilded;
	auto& E=S.Emit(TEXT("shatter"),P.Id,B.Id);
	E.X=B.X; E.Z=B.Z; E.Radius=2.8f; E.Element=TEXT("light");
	if (B.Live() && B.Combat.AssayReady<=S.Tick && Boon(P,TEXT("assay")))
	{
		B.Combat.AssayReady=S.Tick+300;
		const float Amount=HurtByBoon(S,B,20,P,TEXT("light"));
		if (Amount>0) BoonImpact(S,P,TEXT("assay"),TEXT("light"),&B,B.Radius,Amount);
	}
	const bool HealParty=VigilDeck::Chord(P,TEXT("gold")) && (S.Original || GoldenHour(S,false));
	for (auto& Other : S.Bodies)
	{
		if (Other.IsHero())
		{
			if (HealParty) Heal(S,Other,8);
		}
		else if (Other.Id != B.Id && Available(Other) && Dist(B,Other)<=2.8f)
			HurtByBoon(S,Other,40,P,TEXT("light"));
	}
}

static void Freeze(FVigilSim& S, FVigilBody& B, FName Weight)
{
	if (B.IsBoss() || (!S.Online && S.Freeze<=0)) return;
	const int32 Ms=Weight == TEXT("execution") ? 160 : Weight == TEXT("perfect") ? 120 :
		Weight == TEXT("heavy") ? 95 : Weight == TEXT("guarded") ? 30 : 45;
	const int32 End=S.Tick+Vigil::Ticks(Ms*(S.Online ? 1.f : FMath::Clamp(S.Freeze,0.f,1.f)));
	const int32 Extra=End-FMath::Max(S.Tick,B.FrozenUntil);
	if (Extra<=0) return;
	B.FrozenUntil=End;
	B.ActionTick+=Extra;
	if (B.Action == TEXT("charge")) B.Combat.ChargeStart+=Extra;
	if (B.Enemy.AimLock)
	{
		// The original locks to the announced bearing on schedule even
		// when a second player's hit pushes the release a few ticks later.
		const int32 AimDelay=S.Original ? 0 : Extra;
		B.Enemy.AimLock+=AimDelay;
		for (auto& W : S.Warnings)
			if (W.By==B.Id) { W.Lands+=Extra; W.AimLockTick+=AimDelay; }
	}
}
} // namespace Detail

void Status(FVigilSim& S, FVigilBody& B)
{
	auto& C=B.Combat;
	const int32 T=S.Tick;
	if (B.IsHero())
	{
		// The host skips Player during hit stop. A toggle that lost its
		// target while frozen must not resume when the actor can move again.
		if (T<B.FrozenUntil && (B.Input.Buttons&Button::InteractTargetMask)) UseTarget(S,B);
		RefreshOil(B,T);
		if (C.PaidUntil && T>=C.PaidUntil) { C.Wounds.Reset(); C.PaidUntil=0; }
		if (!C.bRiposte && T>=C.BorrowedUntil) { C.BorrowedUntil=0; C.BorrowedDamage=0; }
	}
	if (!B.Live())
	{
		if (B.DownUntil && S.Phase == TEXT("breath")) ++B.DownUntil;
		if (B.DownUntil && C.ReviveTick<T-1) B.ReviveProgress=0;
		return;
	}
	if (B.Action == TEXT("spawn")) return;
	if (C.LaunchUntil>0)
	{
		const float U=FMath::Clamp(1.f-(C.LaunchUntil-T)/24.f,0.f,1.f);
		B.Y=2.6f*U*(1-U);
		if (T>=C.LaunchUntil) C.LaunchUntil=0;
	}
	if (C.ExecutionOwner)
	{
		const auto* P=S.Find(C.ExecutionOwner);
		if (P && P->Live() && P->Action == TEXT("execute")) return;
		C.ExecutionOwner=0;
		Act(S,B,TEXT("staggered"),192);
	}
	B.Conditions=B.Shield>0 ? Condition::Shielded : 0;
	if (T<C.Grace || (B.Action == TEXT("execute") && T-B.ActionTick<B.Duration())) B.Conditions |= Condition::Invulnerable;
	const auto Expire=[&B,T](int32& Until,int32 Bit)
	{
		if (Until < T) Until=0;
		else if (Until>0) B.Conditions|=Bit;
	};
	Expire(C.Burning,Condition::Burning);
	Expire(C.Bleeding,Condition::Bleeding);
	Expire(C.Gilded,Condition::Gilded);
	Expire(C.Rung,Condition::Rung);
	Expire(C.Soaked,Condition::Soaked);
	if (T<C.Marked) B.Conditions|=Condition::Marked;
	else { C.Marked=C.Marker=0; C.bFirstCrit=false; }
	if (T<C.Pinned) B.Conditions|=Condition::Pinned;
	Inside(S,B);
	if (!B.Live()) return;
	if (C.Burning && T-C.LastDot>=60)
	{
		C.LastDot=T;
		auto* P=S.Find(C.Source);
		Hurt(S,B,6,P,TEXT("fire"));
		for (auto& Other : S.Bodies)
			if (Other.Id!=B.Id && Other.IsHero()==B.IsHero() && !Other.Combat.Burning && Dist(B,Other)<1.6f)
				Apply(S,Other,TEXT("burning"),C.Source);
	}
	if (!B.Live()) return;
	if (C.Bleeding && T-C.LastBleed>=60)
	{
		C.LastBleed=T;
		// First-edition bleeding had no hit owner and therefore could not
		// restore stamina, pass a kill bonus or start a Bonfire chain.
		Hurt(S,B,B.Vx || B.Vz ? 9.f : 5.f,S.Original ? nullptr : S.Find(C.BleedSource),TEXT("blade"));
	}
	if (!B.Live()) return;
	if (B.Stagger>0 && B.Action!=TEXT("staggered") && T>=C.Decay) B.Stagger=FMath::Max(0.f,B.Stagger-.1f);
	if (!S.Original) ApplyPush(S,B);
}

void ApplyPush(FVigilSim& S, FVigilBody& B)
{
	auto& C=B.Combat;
	if (S.Tick>=B.FrozenUntil && !VigilEnemies::Locked(B,S.Tick) && FMath::Abs(C.PushX)+FMath::Abs(C.PushZ)>.01f)
	{
		const float Scale=Vigil::Dt/(B.IsHero() ? 1.f : FMath::Max(.1f,VigilEnemies::Mass(B.Kind)));
		if (S.Move(B,C.PushX*Scale,C.PushZ*Scale)) C.PushX=C.PushZ=0;
		else { C.PushX*=PushDecay; C.PushZ*=PushDecay; }
	}
}

bool Touches(const FVigilBody& A, const FVigilBody& B, FName Shape, float Reach, float WidthOrDegrees, int32 Travel, int32 Age)
{
	// Relative motion in the weapon's local frame. Project both ends of the
	// tick, so two fast bodies crossing a narrow thrust cannot skip collision.
	const float X=B.X-A.X, Z=B.Z-A.Z, DX=B.PrevX-A.PrevX-X, DZ=B.PrevZ-A.PrevZ-Z;
	const float U=FMath::Sin(A.Yaw), V=FMath::Cos(A.Yaw);
	if (Shape == TEXT("line"))
	{
		const float Along=X*U+Z*V, Side=X*V-Z*U;
		const float DA=DX*U+DZ*V, DS=DX*V-DZ*U;
		const float Half=WidthOrDegrees*.5f+B.Radius;
		if (FMath::Max(Along,Along+DA)<0 || FMath::Min(Along,Along+DA)>Reach+B.Radius) return false;
		float Lo=0, Hi=1;
		if (FMath::Abs(DA)>.000001f)
		{
			const float Begin=-Along/DA, End=(Reach+B.Radius-Along)/DA;
			Lo=FMath::Max(0.f,FMath::Min(Begin,End));
			Hi=FMath::Min(1.f,FMath::Max(Begin,End));
		}
		return Lo<=Hi && FMath::Min(Side+Lo*DS,Side+Hi*DS)<=Half && FMath::Max(Side+Lo*DS,Side+Hi*DS)>=-Half;
	}
	const float T=FMath::Clamp(-(X*DX+Z*DZ)/FMath::Max(.000001f,Sq(DX)+Sq(DZ)),0.f,1.f);
	const float SX=X+T*DX, SZ=Z+T*DZ;
	const float D=Length(SX,SZ);
	if (D > Reach+B.Radius) return false;
	if (Shape == TEXT("ring")) return true;
	if (Shape != TEXT("arc")) return false;
	const float Span=WidthOrDegrees*Rad;
	if (!Travel || A.Active<=1) return SX*U+SZ*V>=D*FMath::Cos(.5f*Span)-B.Radius;
	const float Heading=FMath::Atan2(X,Z);
	const float Now=Delta(Heading-A.Yaw);
	const float Prev=Now+Delta(FMath::Atan2(X+DX,Z+DZ)-Heading);
	const float Step=Span/(A.Active-1);
	const float Start=.5f*Span + Travel*Prev-FMath::Max(0,Age-1)*Step;
	const float End=.5f*Span + Travel*Now-Age*Step;
	const float ArcRadius=FMath::Asin(FMath::Min(1.f,B.Radius/FMath::Max(.00001f,Length(X,Z))));
	return FMath::Min(Start,End)<=ArcRadius && FMath::Max(Start,End)>=-ArcRadius;
}

namespace Detail
{
#include "VigilChords.inl"

static void Perfect(FVigilSim& S, FVigilBody& Attacker, FVigilBody& P, bool Mirror)
{
	auto& C=P.Combat;
	Gain(P,14);
	if (P.Kind == TEXT("kandelaptes")) Shards(S,P,P.X,P.Z,true);
	if (Talent(P,TEXT("return"))) P.Stamina=FMath::Min(P.MaxStamina,P.Stamina+16);
	if (Talent(P,TEXT("living_gate")) && (S.Original || C.GateReady<=S.Tick))
	{
		C.Gate=S.Tick+180; C.GateReady=S.Tick+480;
	}
	if (Talent(P,TEXT("shockwave")))
	{
		Burst(S,P.X,P.Z,3,TEXT("gold"),P.Id);
		for (auto& E : S.Bodies)
			if (!E.IsHero() && Available(E) && Dist(P,E)<=3) Hurt(S,E,15,&P,TEXT("light"));
	}
	if (Talent(P,TEXT("clear_tone")))
		for (auto& E : S.Bodies) if (!E.IsHero() && Dist(P,E)<=4) Apply(S,E,TEXT("rung"),P.Id);
	if (Boon(P,TEXT("gold_answer"))) Apply(S,Attacker,TEXT("gilded"),P.Id);
	Poise(S,Attacker,P.Kind==TEXT("martim") && P.Build.WeaponSet==TEXT("mattock") ? 45.f : 35.f,P.Id);
	if (P.Kind != TEXT("spatharios")) return;
	C.RiposteUntil=S.Tick+180;
	if (Talent(P,TEXT("parry_return"))) P.Stamina=FMath::Min(P.MaxStamina,P.Stamina+14);
	if (Mirror && !C.bCountered)
	{
		C.bCountered=true;
		Burst(S,P.X,P.Z,3.2f,TEXT("glass"),P.Id);
		Pulse(S,P,P.X,P.Z,3.2f,TEXT("mirror_guard"),36,24,TEXT("glass"));
		if (Talent(P,TEXT("mirror_bloom"))) Shards(S,P,P.X,P.Z,false);
	}
}

static bool Trade(const FVigilSim& S, const FVigilBody& B)
{
	return B.Kind == TEXT("varangian") && B.Action == TEXT("axe_heavy") &&
		S.Tick-B.ActionTick<B.Windup+B.Active;
}

static void Defend(FVigilSim& S, FVigilBody& A, FVigilBody& B, const FImpact& H, float FacingAngle,
	float& Damage, float& Push, FName& Weight)
{
	auto& C=B.Combat;
	const auto& W=Weapon(B.Kind,B.Build.WeaponSet);
	const int32 Age=S.Tick-B.ActionTick;
	const bool Mirror=B.Action==TEXT("mirror_guard") && Age>=B.Windup && Age<B.Windup+B.Active;
	Damage*=S.DamageScale();
	if (!Secondary(H.Move) && Boon(B,TEXT("thin_glass"))) Damage*=1.1f;
	if (!H.bUnguardable && !Guarding(B) && !Mirror)
	{
		for (const auto& Ally : S.Bodies)
		{
			if (Ally.Id!=B.Id && Ally.IsHero() && Ally.Live() && Talent(Ally,TEXT("shelter")) && Guarding(Ally) &&
				Dist(Ally,B)<=2.5f && FMath::Abs(Delta(H.Angle+UE_PI-Ally.Yaw))<=75*Rad &&
				FMath::Abs(Delta(Yaw(Ally,B)-H.Angle))<45*Rad)
			{
				Damage*=.2f;
				Weight=TEXT("guarded");
				break;
			}
		}
	}
	if (!H.bUnguardable && (Mirror || ((Guarding(B) || S.Tick<C.Gate) && FacingAngle<=.5f*W.GuardArc*Rad)))
	{
		float Window=(!S.Online && S.GentleTiming ? 210.f : 140.f)*B.Build.PerfectWindow;
		if (Talent(B,TEXT("clear_eye"))) Window*=1.5f;
		if (Talent(B,TEXT("quick_parry"))) Window*=1.25f;
		if (Mirror || (S.Tick>=C.GuardStart && S.Tick-C.GuardStart<Vigil::Ticks(Window)))
		{
			Weight=TEXT("perfect");
			if (!Secondary(H.Move) && B.Kind==TEXT("spatharios") && Boon(B,TEXT("borrowed_blow")) && Damage>0)
			{
				C.BorrowedDamage=FMath::Min(30.f,Damage);
				C.BorrowedUntil=S.Tick+180;
			}
			Damage=Push=0;
			if (!Secondary(H.Move)) Perfect(S,A,B,Mirror);
			return;
		}
		if (S.Tick>=C.Gate)
		{
			float CostFactor=.7f*B.Build.GuardCost;
			if (A.Kind==TEXT("echo") && Boon(A,TEXT("deep_voice"))) CostFactor*=1.2f;
			if (Talent(B,TEXT("oak_haft"))) CostFactor*=.75f;
			if (Talent(B,TEXT("tower_guard"))) CostFactor*=.85f;
			Spend(S,B,Damage*CostFactor);
		}
		if (B.Stamina<=0 && S.Tick>=C.Gate)
		{
			Act(S,B,TEXT("guard_break"),54);
			C.Reaction=S.Tick;
			S.Emit(TEXT("guardBreak"),A.Id,B.Id);
		}
		else
		{
			Weight=TEXT("guarded");
			Damage*=W.GuardTaken;
			Push=Talent(B,TEXT("ballast")) ? .7f : 1.4f;
		}
	}
	if (Trade(S,B) && !Secondary(H.Move))
	{
		Damage*=.65f;
		C.LastTrade=S.Tick+180;
		Gain(B,Talent(B,TEXT("trade_fury")) ? 14.f : 6.f);
		if (Talent(B,TEXT("iron_grip"))) B.Stamina=FMath::Min(B.MaxStamina,B.Stamina+8);
	}
}

static void Offense(FVigilSim& S, FVigilBody& A, FVigilBody& B, const FImpact& H, bool Shield,
	float& Damage, float& Stun, float& Push, FName& Weight, bool& Critical, float& Borrowed)
{
	const auto* Shot=H.Shot;
	// The reflection raises a visible guard for 19 ticks. Only the opening
	// eight can turn aside a frontal cut or a direct shot. Heavy attacks,
	// executions, attacks from behind and detached pulses bypass the parry.
	if (B.Kind==TEXT("echo") && B.Action==TEXT("guard") && S.Tick>=B.ActionTick && S.Tick-B.ActionTick<8 &&
		!H.bExecute && !H.bHeavy && !H.bUnguardable && (!H.bRanged || Shot) &&
		FMath::Abs(Delta(H.Angle+UE_PI-B.Yaw))<=55*Rad)
	{
		Damage=Stun=Push=0;
		Weight=TEXT("perfect");
		if (Boon(B,TEXT("gold_answer"))) Apply(S,A,TEXT("gilded"),B.Id);
		return;
	}
	if (Shot && Shot->bRetreat && Talent(A,TEXT("parthian")) && !Shield)
	{
		Damage*=1.3f;
		Push=(1-PushDecay)*60;
	}
	if (H.bHeavy)
	{
		Damage*=1+.65f*H.Power;
		Stun+=H.Power*(42-Stun);
	}
	Damage*=H.bWeapon ? A.Build.Damage : A.Build.SkillDamage;
	if (H.bWeapon && H.bPatient && Talent(A,TEXT("patient"))) Damage*=1.1f;
	if (A.Hp<.5f*A.MaxHp && Talent(A,TEXT("cornered"))) Damage*=1.12f;
	if (H.bWeapon && A.Combat.LastTrade>S.Tick && Talent(A,TEXT("vengeance")))
	{
		Damage*=1.3f;
		A.Combat.LastTrade=0;
	}
	if (B.Action==TEXT("staggered") || (H.bExecute && !S.Original))
		for (const auto& Ally : S.Bodies)
			if (Ally.IsHero() && Ally.Live() && Talent(Ally,TEXT("exposed"))) { Damage*=1.25f; break; }
	if (H.bExecute) Damage*=3.2f*A.Build.Execution;
	if (Shield)
	{
		Weight=TEXT("guarded"); Damage*=.2f; Push=0;
	}
	else
	{
		float Chance=A.Build.CritChance;
		if (H.bWeapon && !H.bExecute && !H.bSplash && Boon(A,TEXT("cut_glass"))) Chance+=.08f;
		if (Shot && Shot->bAimed && A.Kind==TEXT("toxotes")) Chance+=A.Build.WeaponSet==TEXT("crossbow") ? .18f : .12f;
		if (Shot && Shot->Travel>10 && Talent(A,TEXT("farsight"))) Chance+=.1f;
		if (B.Combat.Bleeding && Talent(A,TEXT("seam_rip"))) Chance+=.12f;
		if ((Shot && Shot->bCrit) || (H.bWeapon && !H.bRanged && A.Combat.bRiposte) ||
			B.Combat.bFirstCrit || S.Roll()<Chance)
		{
			B.Combat.bFirstCrit=false;
			Critical=true;
			if (Talent(A,TEXT("keen"))) Gain(A,3);
			Damage*=1.6f;
		}
	}
	const float Kindling=B.Combat.Burning && Boon(A,TEXT("kindling")) ? .25f : 0.f;
	Damage*=1.f+Kindling+(ThinGlass(A,B,H) ? .15f : 0.f);
	if (B.Combat.Burning && Talent(A,TEXT("ash_mark"))) Damage*=1.1f;
	if (!Shield && H.bWeapon && !H.bExecute && !H.bRanged && !H.Hits && A.Combat.bRiposte &&
		A.Combat.BorrowedUntil>A.ActionTick && A.Combat.BorrowedDamage>0)
	{
		Borrowed=A.Combat.BorrowedDamage;
		A.Combat.BorrowedDamage=0; A.Combat.BorrowedUntil=0;
		Damage+=Borrowed;
	}
	if (B.Kind==TEXT("echo") && Boon(B,TEXT("thin_glass"))) Damage*=1.1f;
	if (B.Action==TEXT("leap") && S.Tick-B.ActionTick>=B.Windup && S.Tick-B.ActionTick<B.Windup+B.Active)
		Damage=FMath::Max(Damage,B.Hp);
	if (H.bWeapon)
	{
		const float Earned=H.Hits==0 ? (H.bHeavy ? 10.f : 5.f) : H.Hits<=5 ? 2.f : 0.f;
		Gain(A,Earned*(B.Combat.Bleeding && Talent(A,TEXT("red")) ? 1.5f : 1.f));
	}
	if (H.Move == TEXT("buckler_check") && Talent(A,TEXT("guard_bite"))) Stun*=1.7f;
	if (H.Move == TEXT("stock_check") && Talent(A,TEXT("stout_stock"))) Stun*=2;
	VigilEnemies::ModifyHit(S,B,Damage,Stun,Weight == TEXT("heavy") || H.bExecute);
}

static void AfterHit(FVigilSim& S, FVigilBody& A, FVigilBody& B, const FImpact& H, float Stun, bool Shatters)
{
	if (H.bExecute)
	{
		if (!H.Hits) PassingBell(S,A);
		if (Talent(A,TEXT("restore"))) Heal(S,A,18);
		B.Stagger=0;
		// Let the wound read on a surviving boss without extending the player's
		// own recovery or invulnerability. The Empress's doubles are decoys.
		const bool Boss=B.IsBoss() && !(B.Kind==TEXT("porphyry_empress") && B.Variant!=0);
		Act(S,B,TEXT("executed"),!B.Live() ? 72 : Boss && !S.Original ? 54 : 20);
	}
	else if (H.Move == TEXT("glass_shard") && Talent(A,TEXT("splinter")) && B.Action==TEXT("staggered"))
		B.Windup=FMath::Min(B.Windup+9,FMath::Max(B.Windup,252));
	else Poise(S,B,Stun,A.Id);
	if (Shatters) Shatter(S,B,A);
	if (H.bHeavy)
	{
		// A naturally incendiary projectile resolves Lit Edge once at its
		// direct or splash contact, with the two-second duration bonus.
		if (Boon(A,TEXT("lit_edge")) && (S.Original || !(H.Shot && H.Shot->bIgnites))) Apply(S,B,TEXT("burning"),A.Id);
		if (Boon(A,TEXT("toll"))) Apply(S,B,TEXT("rung"),A.Id);
		if (B.Combat.Rung && Talent(A,TEXT("resonance")))
		{
			Burst(S,B.X,B.Z,2.6f,TEXT("bronze"),A.Id);
			Pulse(S,A,B.X,B.Z,2.6f,TEXT("resonance"),16,15,TEXT("bronze"));
		}
	}
	if (H.bFinisher)
	{
		if (Talent(A,TEXT("bleed")) || Talent(A,TEXT("axe_bite")) || A.Kind==TEXT("spatharios"))
			Apply(S,B,TEXT("bleeding"),A.Id);
		if (Boon(A,TEXT("gilders_hand")) && H.Hits==0) Apply(S,B,TEXT("gilded"),A.Id);
		if (A.Kind==TEXT("melodos")) Apply(S,B,TEXT("rung"),A.Id);
		if (Talent(A,TEXT("tower_mace"))) A.Stamina=FMath::Min(A.MaxStamina,A.Stamina+6);
	}
	if (H.Move==TEXT("peal") || H.Move==TEXT("shipbreaker") || (H.Move==TEXT("keel_splitter") && Talent(A,TEXT("keel_bell"))))
		Apply(S,B,TEXT("rung"),A.Id);
	if (H.Move == TEXT("brine")) Apply(S,B,TEXT("soaked"),A.Id);
	if (H.Move == TEXT("needle_step") && Talent(A,TEXT("red_needle"))) Apply(S,B,TEXT("bleeding"),A.Id);
	if (H.Move == TEXT("shipbreaker") && H.Hits==0 && Talent(A,TEXT("blood_price"))) Heal(S,A,15);
	if (H.bWeapon && A.Combat.OathUntil>S.Tick && H.Hits==0) Heal(S,A,5);
	if (H.bWeapon && !H.bRanged && A.Combat.bRiposte)
	{
		if (H.Hits==0 && Talent(A,TEXT("quick_return"))) A.Cooldowns[0]=FMath::Max(S.Tick,A.Cooldowns[0]-120);
		if (!B.Live() && Talent(A,TEXT("last_word"))) A.Combat.RiposteUntil=S.Tick+180;
	}
}

static void Reaction(FVigilSim& S, FVigilBody& A, FVigilBody& B, const FImpact& H, FName Weight,
	bool Strong, bool Shield, float Dx, float Dz, float Push)
{
	auto& C=B.Combat;
	if (!B.Live() || B.IsBoss() || C.Reaction == S.Tick || H.bExecute || B.Action==TEXT("staggered")) return;
	C.Reaction=S.Tick;
	if (VigilEnemies::Locked(B,S.Tick)) Push=0;
	C.PushX=Dx*Push; C.PushZ=Dz*Push;
	if (!A.IsHero() && (Weight==TEXT("perfect") || Weight==TEXT("guarded")))
	{
		if (B.Action != TEXT("mirror_guard") && !MoveFor(B))
			Act(S,B,Weight==TEXT("perfect") ? TEXT("perfect_guard") : TEXT("guard_hit"),9);
		return;
	}
	if (Shield || (B.Charge>=1 && Talent(B,TEXT("steady"))) || C.OathUntil>S.Tick || Trade(S,B)) return;
	if (A.IsHero())
	{
		if (!B.Enemy.Move.IsNone() && (!Strong || B.Kind==TEXT("bronze_sentinel"))) return;
		VigilEnemies::Interrupt(S,B);
	}
	else if (B.Action==TEXT("harvest") || B.Action==TEXT("shield_rush") || B.Action==TEXT("shoulder_break")) return;
	Act(S,B,Strong ? TEXT("hit_heavy") : TEXT("hit_light"),Strong ? 20 : 11);
}

FName Connect(FVigilSim& S, FVigilBody& A, FVigilBody& B, const FImpact& H)
{
	// A caster's own delayed impact can still register while they finish
	// an execution. ResolveDamage and Poise keep the victim reserved.
	const bool OwnPulse=S.Original && H.bRanged && B.Combat.ExecutionOwner==A.Id;
	if (!Available(B) || A.IsHero()==B.IsHero() || (B.Combat.ExecutionOwner && !H.bExecute && !OwnPulse) ||
		(B.IsHero() && S.Phase==TEXT("breath"))) return NAME_None;
	auto& C=B.Combat;
	const bool Extra=Secondary(H.Move);
	const int32 PerfectTicks=!S.Online && S.GentleTiming && B.IsHero() ? 15 : 10;
	const bool TimedDodge=B.Action==TEXT("dodge") && S.Tick>=B.ActionTick && S.Tick-B.ActionTick<PerfectTicks;
	if (!Extra && TimedDodge && (B.Conditions&Condition::Invulnerable) && !H.bSplash)
		GlassVolley(S,B,A,true);
	if (!Extra && TimedDodge && C.LastPerfectDodge!=B.ActionTick)
	{
		const bool Answer=!S.Original && !H.bSplash && (B.Conditions&Condition::Invulnerable) && B.IsHero() &&
			Weapon(B.Kind,B.Build.WeaponSet).bAim && Boon(B,TEXT("gold_answer"));
		if (B.Kind==TEXT("toxotes") || Answer)
		{
			C.LastPerfectDodge=B.ActionTick;
			if (B.Kind==TEXT("toxotes"))
			{
				C.bNextCrit=true; Gain(B,14);
				if (!H.bSplash && (B.Conditions&Condition::Invulnerable)) OpenEye(S,B,A);
			}
			if (Answer) Apply(S,A,TEXT("gilded"),B.Id);
			S.Emit(TEXT("perfectDodge"),B.Id);
		}
	}
	if (B.Conditions&Condition::Invulnerable) return NAME_None;
	if (H.bExecute) { C.ExecutionOwner=0; ++A.Combat.Executions; }
	const bool Strong=H.bHeavy || H.bFinisher || (!H.bWeapon && H.Damage>=20);
	const float Blow=H.Push!=0 ? H.Angle : H.Angle+H.Travel*.5f*UE_PI;
	const float Dx=FMath::Sin(Blow), Dz=FMath::Cos(Blow);
	const float FacingAngle=FMath::Abs(Delta(H.Angle+UE_PI-B.Yaw));
	const bool Shield=B.Kind==TEXT("bronze_sentinel") && B.Action==TEXT("locomotion") && FacingAngle<55*Rad;
	float Damage=H.Damage, Stun=H.Stagger;
	// A Warden hook caught at point-blank range has no slack to draw in.
	// Preserve its zero pull instead of substituting the default heavy shove.
	float Push=(H.Push!=0 || H.Move==TEXT("hook")) ? H.Push*(1-PushDecay)*60 : Strong ? 4.f : 1.4f;
	float PushX=Dx, PushZ=Dz;
	float Borrowed=0;
	FName Weight=H.bExecute ? TEXT("execution") : Strong ? TEXT("heavy") : TEXT("light");
	bool Critical=false;
	const bool Direct=H.bWeapon && !H.bExecute && !H.bSplash && !Extra;
	const bool Mirror=A.Kind==TEXT("echo") && B.IsHero() && !H.bSplash && VigilEnemies::EchoWeapon(H.Move);
	if (Mirror)
	{
		const float Kindling=C.Burning>S.Tick && Boon(A,TEXT("kindling")) ? .25f : 0.f;
		Damage*=1.f+Kindling+(ThinGlass(A,B,H,true) ? .15f : 0.f);
	}
	const bool Wet=C.Soaked>S.Tick;
	const bool AlreadyWet=C.Soaked && C.Soaked>=S.Tick;
	if (A.IsHero() && Extra)
	{
		// Keep armour and boss-region rules. Secondary damage never spends
		// a guaranteed critical or grants charge, a hit-stop or another proc.
		if (Shield) { Weight=TEXT("guarded"); Damage*=.2f; }
		VigilEnemies::ModifyHit(S,B,Damage,Stun,false);
	}
	else if (A.IsHero()) Offense(S,A,B,H,Shield,Damage,Stun,Push,Weight,Critical,Borrowed);
	else Defend(S,A,B,H,FacingAngle,Damage,Push,Weight);
	const bool Open=Weight!=TEXT("guarded") && Weight!=TEXT("perfect");
	if (!Extra && Weight==TEXT("perfect") && !H.bSplash) GlassVolley(S,B,A,true);
	if (Mirror && Open && (Boon(A,TEXT("starfall")) || Boon(A,TEXT("cut_glass"))) &&
		S.Random()<(Boon(A,TEXT("cut_glass")) ? .14f : .06f))
	{
		Critical=true;
		Damage*=1.25f;
	}
	// A follow-up pulse can hit another region of the same team. Preserve
	// the point selected for this blow before resolving secondary damage.
	const bool Regional=B.Kind==TEXT("quadriga") && B.Enemy.ImpactRegion>=0;
	const float RX=B.Enemy.ImpactX, RY=B.Enemy.ImpactY, RZ=B.Enemy.ImpactZ;
	const bool Shatters=C.Gilded && (Strong || C.Rung);
	const float BeforeHp=B.Hp;
	Damage=Extra ? HurtByBoon(S,B,Damage,A,NAME_None,Dx,Dz) : Hurt(S,B,Damage,&A,NAME_None,Dx,Dz);
	const bool Killed=!B.Live();
	if (S.Original && !Killed && A.IsHero() && B.Enemy.Anchor>0) VigilEnemies::Strain(S,B,Damage);
	if (!Extra && B.Live() && Trade(S,B) && B.Hp<BeforeHp && Boon(B,TEXT("paid_back")))
	{
		C.Wounds.RemoveAll([&S](const FVigilTradeWound& W){ return W.Until<=S.Tick; });
		C.PaidUntil=S.Tick+180;
		C.Wounds.Add(FVigilTradeWound{C.PaidUntil,BeforeHp-B.Hp});
	}
	if (Damage>0 && Open)
	{
		if (Borrowed>0) BoonImpact(S,A,TEXT("borrowed_blow"),TEXT("glass"),&B,B.Radius,Borrowed);
		if (A.IsHero() && !Extra)
		{
			if (AlreadyWet && H.SkillStart) Backwash(S,A,H.Move,H.SkillStart);
			if (!H.bSplash && (Direct || H.SkillStart)) PayWounds(S,A);
		}
		if (Mirror && B.Live())
		{
			const bool Finish=H.Shot ? H.Shot->bFinisher && !H.Hits : A.Enemy.EchoBeat==3 && !A.Enemy.LastStrike[0];
			if (Finish && Boon(A,TEXT("undertow")))
			{
				// The contact normal of a travelling arc is tangential.
				// Undertow always draws the victim towards the attacker.
				const float D=Dist(A,B);
				Push=FMath::Clamp(D-A.Radius-B.Radius,0.f,.65f)*(1-PushDecay)*Vigil::Rate/FMath::Max(D,.001f);
				PushX=A.X-B.X; PushZ=A.Z-B.Z;
			}
			VigilEnemies::EchoContact(S,A,B,H.Move,Finish);
		}
		if (A.IsHero() && Direct && Wet) CoolBlood(S,A);
		if (Critical && (Mirror || (A.IsHero() && Direct))) GlassVolley(S,A,B,false);
	}
	if (B.Kind==TEXT("bellfounder") && A.IsHero() && Damage>0 && H.bWeapon && !H.bExecute && !H.bSplash)
		VigilEnemies::AnswerBell(S,A,B);
	if (A.IsHero() && Extra) Poise(S,B,Stun,0);
	else if (A.IsHero() && Weight!=TEXT("perfect")) AfterHit(S,A,B,H,Stun,Shatters);
	else if (H.Element==TEXT("fire") && Weight!=TEXT("perfect") && Weight!=TEXT("guarded"))
		Apply(S,B,TEXT("burning"),A.Id);
	if (!Extra)
	{
		Reaction(S,A,B,H,Weight,Strong,Shield,PushX,PushZ,Push);
		if (!H.bRanged) Freeze(S,A,Weight);
		Freeze(S,B,Weight);
	}
	if (H.Move==TEXT("shoulder_break") && A.IsHero() && B.Live() && Open && !B.IsBoss() &&
		B.Kind!=TEXT("bronze_sentinel") && B.Kind!=TEXT("practice_post") && !VigilEnemies::Locked(B,S.Tick))
	{
		C.LaunchUntil=FMath::Max(S.Tick,B.FrozenUntil)+24;
		if (B.Action==TEXT("hit_heavy")) B.Windup=FMath::Max(B.Windup,24);
		// A newly staggered foe also travels. Keep its execution window.
		C.PushX=Dx*Push; C.PushZ=Dz*Push;
	}
	if (A.IsHero() && Direct && H.bFinisher && !H.Shot && !H.Hits && Damage>0 && Open &&
		(Boon(A,TEXT("undertow")) || VigilDeck::Chord(A,TEXT("water"))))
		Undertow(S,A,B);
	float X=B.X-FMath::Sin(H.Angle)*B.Radius;
	float Z=B.Z-FMath::Cos(H.Angle)*B.Radius;
	if (H.bLinear && !H.bRanged)
	{
		const float U=FMath::Sin(A.Yaw), V=FMath::Cos(A.Yaw);
		const float Side=(B.X-A.X)*V-(B.Z-A.Z)*U, Along=(B.X-A.X)*U+(B.Z-A.Z)*V;
		if (FMath::Abs(Side)<B.Radius && Along>0)
		{
			const float Entry=Along-FMath::Sqrt(Sq(B.Radius)-Sq(Side));
			X=A.X+U*Entry; Z=A.Z+V*Entry;
		}
	}
	auto& E=S.Emit(TEXT("hit"),A.Id,B.Id);
	E.Move=H.Move; E.Weight=Weight; E.Element=H.Element; E.Crit=Critical;
	E.Damage=Damage; E.Killed=Killed; E.Power=H.Power;
	E.On=Damage>0 && (Mirror || (A.IsHero() && Direct)) && ThinGlass(A,B,H,Mirror);
	E.X=X; E.Y=B.Y+(B.IsBoss() ? 1.4f : FMath::Min(B.Height,H.Height)); E.Z=Z; E.Dx=Dx; E.Dz=Dz;
	if (Regional) { E.X=RX; E.Y=RY; E.Z=RZ; }
	E.Material=Weight==TEXT("perfect") || Weight==TEXT("guarded") ? FName(TEXT("bronze")) :
		B.IsHero() ? FName(TEXT("flesh")) : VigilEnemies::Material(B.Kind);
	return Weight;
}
} // namespace Detail

FName Hit(FVigilSim& S, FVigilBody& A, FVigilBody& B, FName Move, float Damage, float Stagger,
	float Angle, bool Unguardable, bool Ranged, float PushMeters, int32 Travel, float Height, FName Element)
{
	FImpact H{Move,Damage,Stagger,Angle,Element};
	H.bUnguardable=Unguardable; H.bRanged=Ranged;
	// For straight weapon strikes place the spark where the shaft's axis
	// enters the target's disc. Grazes still use the nearest surface point.
	H.bLinear=Move==TEXT("lunge") || Move==TEXT("leap") || Move==TEXT("chain_3") ||
		Move==TEXT("slam") || Move==TEXT("hook");
	H.Push=PushMeters; H.Travel=Travel; H.Height=Height;
	return Connect(S,A,B,H);
}

namespace Detail
{
static bool ExecutionContact(FVigilSim& S, const FVigilBody& P, FVigilBody& B, const FMove& M, int32 Age)
{
	return M.Projectile.IsNone() ? VigilEnemies::HitRegion(S,P,B,M.Shape,M.Reach,M.Width,M.Travel,Age) :
		Dist(P,B)<=3 && Facing(P,B,35) && !S.Blocked(P.X,P.Z,B.X,B.Z);
}
} // namespace Detail

bool CanExecute(const FVigilFrame& F, const FVigilBody& Actor, const FVigilBody& Target)
{
	if (!F.Fighting() || F.Paused || !Actor.IsHero() || !Actor.Live() || F.Tick<Actor.FrozenUntil ||
		Target.IsHero() || !Target.Live() || Target.Action!=TEXT("staggered") || Target.Combat.ExecutionOwner) return false;
	const bool Charging=Actor.Action==TEXT("charge");
	if (!Charging && Actor.Action!=TEXT("locomotion") && Actor.Action!=TEXT("guard")) return false;
	const auto& M=Weapon(Actor.Kind,Actor.Build.WeaponSet).Heavy;
	if (Actor.Stamina<M.Stamina) return false;

	// A fresh press takes one tick to start. A held strike releases next
	// tick. Charge also covers the opening light windup on a remote frame.
	const int32 Release=F.Tick+(Charging ? 1 : 2);
	int32 Held=Charging ? Release-Actor.ActionTick : 1;
	if (Charging && Actor.Combat.ChargeStart>0) Held=Release-Actor.Combat.ChargeStart;
	else if (Charging && Actor.Charge>0) Held=FMath::Max(Held,12+FMath::RoundToInt(43*Actor.Charge));
	const int32 Windup=Actor.Kind==TEXT("spatharios") && Release<Actor.Combat.RiposteUntil ?
		FMath::Max(1,M.Windup/2) : M.Windup;
	const int32 Lands=Release+(Actor.Combat.bInstant ? 0 : FMath::Max(7,Windup-Held));
	const int32 Recovers=Target.ActionTick+Target.Duration();
	if (Lands>=Recovers) return false;

	// HitRegion can reserve a Quadriga head. Keep that and the approach on
	// scratch bodies. Only nearby obstacles and opponents affect this test.
	FVigilSim S;
	S.Tick=F.Tick;
	for (const auto& V : F.Fields) if (V.Kind==TEXT("column") && V.Until>F.Tick) S.Fields.Add(V);
	FVigilBody P=Actor, B=Target;
	B.PrevX=B.X; B.PrevZ=B.Z;
	P.Active=M.Active;
	if (M.Projectile.IsNone() && M.Step>0)
	{
		for (const auto& Other : F.Bodies)
		{
			if (Other.IsHero() || !Available(Other) || Dist(P,Other)>M.Reach+M.Step+Other.Radius) continue;
			auto& Near=S.Bodies.AddDefaulted_GetRef();
			Near.Id=Other.Id; Near.Kind=Other.Kind; Near.Radius=Other.Radius;
			Near.PrevX=Near.X=Other.X; Near.PrevZ=Near.Z=Other.Z;
		}
		P.Input.Aim=P.Yaw;
		Aim(S,P,M);
		P.Vx=P.Vz=0; P.ActionTick=S.Tick; P.Windup=1;
		Stride(S,P,M);
	}
	P.PrevX=P.X; P.PrevZ=P.Z;
	for (int32 Age=0; Age<M.Active && Lands+Age<Recovers; ++Age)
		if (ExecutionContact(S,P,B,M,Age)) return true;
	return false;
}

namespace Detail
{
static bool PrepareExecution(FVigilSim& S, FVigilBody& P, const FMove& M, int32 Age)
{
	if (P.Action!=M.Id || &M!=&Weapon(P.Kind,P.Build.WeaponSet).Heavy || (!M.Projectile.IsNone() && P.Combat.bContacted)) return false;
	for (auto& B : S.Bodies)
	{
		if (B.IsHero() || !B.Live() || B.Action!=TEXT("staggered") || P.Combat.Struck.Contains(B.Id)) continue;
		if (!ExecutionContact(S,P,B,M,Age)) continue;
		const int32 Remaining=P.Active+P.Recovery-Age;
		if (P.Combat.bRiposte) P.Combat.RiposteUntil=0;
		Act(S,P,TEXT("execute"),7,1,FMath::Max(1,Remaining-8));
		P.Combat.Target=B.Id;
		P.Yaw=Yaw(P,B);
		P.Conditions|=Condition::Invulnerable;
		Act(S,B,TEXT("executed"),8);
		B.Combat.ExecutionOwner=P.Id;
		B.Combat.PushX=B.Combat.PushZ=0;
		return true;
	}
	return false;
}

static void Execution(FVigilSim& S, FVigilBody& P, const FMove& M)
{
	auto* B=S.Find(P.Combat.Target);
	if (!B || B->Combat.ExecutionOwner!=P.Id) return;
	auto& E=S.Emit(TEXT("swing"),P.Id);
	E.Move=TEXT("execute"); E.Weight=TEXT("heavy");
	FImpact H{TEXT("execute"),M.Damage,M.Stagger,Yaw(P,*B),M.Element};
	H.bExecute=H.bHeavy=H.bWeapon=true;
	H.Power=P.Charge; H.bPatient=P.Combat.bPatient;
	Connect(S,P,*B,H);
	if (!Talent(P,TEXT("clean_blow")) || P.Combat.Refund<=0) return;
	P.Stamina=FMath::Min(P.MaxStamina,P.Stamina+P.Combat.Refund);
	P.Combat.Refund=0;
	for (auto& Second : S.Bodies)
	{
		if (Second.Id == B->Id || Second.IsHero() || !Second.Live() || Second.Action != TEXT("staggered") ||
			Dist(P,Second)>4.4f || S.Blocked(P.X,P.Z,Second.X,Second.Z)) continue;
		P.Yaw=H.Angle=Yaw(P,Second);
		H.Hits=1;
		Connect(S,P,Second,H);
		break;
	}
}

static void CrackFloor(FVigilSim& S, FVigilBody& P)
{
	const float U=FMath::Sin(P.Yaw), V=FMath::Cos(P.Yaw);
	float X=P.X+U*1.65f, Z=P.Z+V*1.65f;
	// Follow the head down the shaft. A pillar can shorten the swing.
	for (int32 I=15; I>=0 && S.Blocked(P.X,P.Z,X,Z); --I)
	{
		X=P.X+U*(I*.1f); Z=P.Z+V*(I*.1f);
	}
	const float R=2.2f+.6f*P.Charge, Stun=14.f+8.f*P.Charge;
	auto& E=S.Emit(TEXT("impact"),P.Id);
	E.Move=TEXT("mattock_heavy"); E.Material=TEXT("marble"); E.Element=TEXT("bronze");
	E.Power=P.Charge; E.X=X; E.Y=0; E.Z=Z; E.Radius=R; E.Amount=Stun;
	for (auto& B : S.Bodies)
		if (!B.IsHero() && Available(B) && !(B.Conditions&Condition::Invulnerable) &&
			Sq(B.X-X)+Sq(B.Z-Z)<=Sq(R+B.Radius) && !S.Blocked(X,Z,B.X,B.Z))
			Poise(S,B,Stun,P.Id);
}

static void FirstContact(FVigilSim& S, FVigilBody& P, const FMove& M, bool Heavy, bool Finisher, float Reach)
{
	// A mouse hold starts as a tentative light attack. Only consume these
	// resources when the player actually strikes or opens the nozzle.
	if (P.Combat.bRiposte) P.Combat.RiposteUntil=0;
	if (M.Projectile == TEXT("fire_jet") && S.Tick < P.Combat.PressureUntil)
	{
		P.Combat.PressureUntil=0;
		P.Combat.bPressurised=true;
	}
	auto& E=S.Emit(TEXT("swing"),P.Id);
	E.Move=M.Id;
	if (M.Id==TEXT("peal") || M.Id==TEXT("brine")) E.Radius=Reach;
	E.Weight=Heavy || Finisher || (!M.Stamina && M.Damage>=20) ? TEXT("heavy") : TEXT("light");
	E.Element=M.Projectile==TEXT("fire_jet") && P.Combat.bBrine ? FName(TEXT("water")) : M.Element; E.Power=P.Charge;
	if (!M.Projectile.IsNone()) Loose(S,P,M);
	if ((M.Id == TEXT("shove") || M.Id == TEXT("stock_strike")) && Talent(P,TEXT("caltrops")))
		Zone(S,P,TEXT("caltrops"),P.X,P.Z,2.4f,270);
	if (M.Id == TEXT("mattock_heavy")) CrackFloor(S,P);
	if (M.Shape == TEXT("ring")) Burst(S,P.X,P.Z,M.Reach,M.Element==TEXT("light") ? TEXT("gold") : TEXT("bronze"),P.Id);
	if (!Heavy) return;
	if (Talent(P,TEXT("long_furrow")))
	{
		const auto Wave=FMove(TEXT("light_furrow"),1,1,1,0,0,18,0).Launch(TEXT("light_furrow"),14,.325f,44).Magic(TEXT("light"));
		EmitShot(S,P,Wave,P.Yaw,0,P.X,P.Z);
	}
	if (P.Charge<1) return;
	if (Talent(P,TEXT("breaker_wave")))
	{
		const auto Wave=FMove(TEXT("breaker_wave"),1,1,1,0,0,25,22).Launch(TEXT("bronze_wave"),15,.6f,10).Charged(15,8).Magic(TEXT("bronze"));
		EmitShot(S,P,Wave,P.Yaw,0,P.X,P.Z);
	}
	if (Boon(P,TEXT("aftersound")))
	{
		Burst(S,P.X,P.Z,3.2f,TEXT("bronze"),P.Id);
		for (auto& Target : S.Bodies)
			if (!Target.IsHero() && Available(Target) && Dist(P,Target)<=3.2f)
			{
				HurtByBoon(S,Target,15,P,TEXT("bronze"));
				Poise(S,Target,15,S.Original ? P.Id : 0);
			}
	}
}
} // namespace Detail

// A blow on an exposed link uses the same crit roll and weapon modifiers
// as a hit on the Warden. Only the chain loses health or breaks.
static void OriginalChain(FVigilSim& S, FVigilBody& P, FVigilBody& B, FImpact H,
	const FMove& M, float Reach, float Span, int32 Age)
{
	FVigilBody Link;
	if (!VigilEnemies::ChainContact(S,P,B,M.Shape,Reach,Span,M.Travel,Age,Link)) return;
	H.Hits=P.Combat.Struck.Num();
	H.Angle=Yaw(P,Link);
	float Damage=H.Damage, Stun=H.Stagger, Push=0, Borrowed=0;
	const bool Strong=H.bHeavy || H.bFinisher || H.Move==TEXT("harvest") || H.Move==TEXT("shield_rush") ||
		(!H.bWeapon && H.Damage>=20);
	FName Weight=Strong ? TEXT("heavy") : TEXT("light");
	bool Critical=false;
	Offense(S,P,B,H,false,Damage,Stun,Push,Weight,Critical,Borrowed);
	Damage=FMath::Min(B.Enemy.Anchor,FMath::RoundToFloat(Damage));
	VigilEnemies::Strain(S,B,Damage);
	Freeze(S,P,Weight);
	P.Combat.Struck.Add(B.Id);
	if (M.Dash>0) P.Combat.bStopped=true;
	auto& E=S.Emit(TEXT("hit"),P.Id,B.Id);
	E.Move=H.Move; E.Weight=Weight; E.Element=H.Element; E.Material=TEXT("bronze");
	E.Crit=Critical; E.Damage=Damage; E.Power=H.Power;
	E.X=Link.X; E.Y=Link.Radius; E.Z=Link.Z;
	const float Angle=H.Angle+(H.Push!=0 ? 0 : H.Travel*.5f*UE_PI);
	E.Dx=FMath::Sin(Angle); E.Dz=FMath::Cos(Angle);
}

void Attack(FVigilSim& S, FVigilBody& P)
{
	if (!P.Live() || S.Tick<P.FrozenUntil) return;
	const int32 Age=S.Tick-P.ActionTick-P.Windup;
	auto& C=P.Combat;
	if (Age<0 || Age>=P.Active || Age==C.LastActive) return;
	const auto* M=MoveFor(P);
	if (!M || PrepareExecution(S,P,*M,Age)) return;
	C.LastActive=Age;
	if (P.Action == TEXT("execute")) { Execution(S,P,*M); return; }
	const auto& W=Weapon(P.Kind,P.Build.WeaponSet);
	const bool Heavy=M==&W.Heavy;
	const bool Finisher=M==&W.Light[2];
	// Use the same resolved cone on remote clients and for hit tests.
	float Reach=M->Reach;
	if ((M->Id==TEXT("peal") && Talent(P,TEXT("ring_outward"))) || (M->Id==TEXT("brine") && Talent(P,TEXT("deep_well")))) Reach+=2;
	if (!C.bContacted)
	{
		C.bContacted=true;
		FirstContact(S,P,*M,Heavy,Finisher,Reach);
	}
	if (M->Shape.IsNone()) return;
	if (M->Dash>0 && C.LastDash!=Age && !C.bStopped)
	{
		C.LastDash=Age;
		const bool Long=(M->Id==TEXT("keel_splitter") && Talent(P,TEXT("long_keel"))) ||
			(M->Id==TEXT("needle_step") && Talent(P,TEXT("long_needle")));
		Advance(S,P,P.Yaw,(M->Dash+(Long ? 1.f : 0.f))/P.Active);
	}
	float Span=M->Width;
	if (M->Shape==TEXT("arc") && ((Finisher && Talent(P,TEXT("wide"))) || Talent(P,TEXT("broad_edge")))) Span*=1.15f;
	FImpact H{M->Id,M->Damage,M->Stagger,0,M->Element};
	H.bHeavy=Heavy; H.bFinisher=Finisher; H.bWeapon=M->Stamina>0; H.Power=P.Charge;
	if (!H.bWeapon) H.SkillStart=C.SkillStart;
	const bool Responding=M->Id==TEXT("peal") && Boon(P,TEXT("call_response"));
	const float BeforePeal=C.Spent;
	H.bLinear=M->Shape==TEXT("line"); H.Travel=M->Travel; H.Height=M->Height; H.Push=M->Push; H.bPatient=C.bPatient;
	for (auto& B : S.Bodies)
	{
		if (B.IsHero() || !Available(B) || B.Combat.ExecutionOwner || C.Struck.Contains(B.Id)) continue;
		if (!VigilEnemies::HitRegion(S,P,B,M->Shape,Reach,Span,M->Travel,Age))
		{
			if (B.Enemy.Anchor<=0) continue;
			if (S.Original) OriginalChain(S,P,B,H,*M,Reach,Span,Age);
			else if (VigilEnemies::HitChain(S,P,B,M->Shape,Reach,Span,M->Travel,Age,
				M->Damage*(H.bWeapon ? P.Build.Damage : P.Build.SkillDamage)*(Heavy ? 1+.65f*P.Charge : 1.f)))
			{
				if (H.bWeapon) Gain(P,C.Struck.IsEmpty() ? (Heavy ? 10.f : 5.f) : 2.f);
				C.Struck.Add(B.Id);
				Freeze(S,P,Heavy ? TEXT("heavy") : TEXT("light"));
			}
			continue;
		}
		H.Hits=C.Struck.Num();
		H.Angle=Yaw(P,B);
		if (Connect(S,P,B,H).IsNone()) { B.Enemy.PendingRegion=-1; continue; }
		if (P.Action!=M->Id) return;
		C.Struck.Add(B.Id);
		if (Responding && B.Combat.Rung>S.Tick) C.Spent=FMath::Min(12.f,C.Spent+3.f);
		if (M->Dash>0 && (B.IsBoss() || B.Kind==TEXT("bronze_sentinel"))) C.bStopped=true;
		if (M->Id==TEXT("harvest") && !B.Live() && C.Spent<56)
		{
			Heal(S,P,14);
			C.Spent+=14;
		}
	}
	if (Responding) Respond(S,P,BeforePeal);
}

namespace Detail
{
static float Entry(float X, float Z, float DX, float DZ, float R);
static float WallTime(const FVigilSim& S, const FVigilShot& P, float DX, float DZ);

static float NozzleReach(FVigilSim& S, const FVigilShot& Shot, float U, float V, float Forward)
{
	// Grip and lip are over a metre apart. Sweep the tube itself on release
	// so neither a close attacker nor a wall can end up behind the spawn point.
	const float DX=U*Forward, DZ=V*Forward;
	float Contact=FMath::Min(1.f,WallTime(S,Shot,DX,DZ));
	for (auto& B : S.Bodies)
	{
		if (B.IsHero()==Shot.Friendly || !Available(B) || B.Combat.ExecutionOwner) continue;
		if (B.Kind==TEXT("quadriga"))
		{
			Contact=FMath::Min(Contact,VigilEnemies::ShotRegion(B,Shot.X,Shot.Z,Shot.X+DX,Shot.Z+DZ,Shot.Combat.Radius,Shot.Y));
			B.Enemy.PendingRegion=-1;
		}
		else Contact=FMath::Min(Contact,Entry(Shot.X-B.X,Shot.Z-B.Z,DX,DZ,Shot.Combat.Radius+B.Radius));
	}
	return Forward*(Contact<1 ? FMath::Max(0.f,Contact-.001f) : 1.f);
}

void EmitShot(FVigilSim& S, FVigilBody& P, const FMove& M, float YawRad, int32 Target,
	float X, float Z, bool Muzzle)
{
	auto& Shot=S.Shots.AddDefaulted_GetRef();
	auto& C=Shot.Combat;
	const bool Friendly=P.IsHero();
	const bool Bow=P.Kind==TEXT("toxotes");
	const bool Jet=M.Projectile==TEXT("fire_jet") && Friendly;
	const bool Bolt=M.Projectile==TEXT("bolt"), Script=M.Projectile==TEXT("glass_script");
	const auto& W=Weapon(P.Kind,P.Build.WeaponSet);
	C.bWeapon=Friendly && M.Stamina>0;
	C.bHeavy=C.bWeapon && M.Id==W.Heavy.Id;
	C.bFinisher=C.bWeapon && M.Id==W.Light[2].Id;
	if (C.bFinisher && (Boon(P,TEXT("undertow")) || VigilDeck::Chord(P,TEXT("water")))) C.UndertowRelease=S.Tick;
	if (Friendly && !C.bWeapon && P.Action==M.Id) C.SkillStart=P.Combat.SkillStart;
	C.Move=M.Id; C.Element=M.Element;
	C.Damage=M.Damage; C.Stagger=M.Stagger; C.Push=M.Push;
	C.bCrit=P.Combat.bNextCrit; C.bPatient=P.Combat.bPatient;
	C.bAimed=Friendly && W.bAim && (P.Input.Buttons&Button::Guard);
	C.Target=Target; C.Radius=M.Radius; C.Range=M.Range; C.Splash=M.Splash;
	C.Gravity=M.Gravity; C.Seek=M.Seek;
	C.bIgnites=M.bIgnites || ((M.Projectile==TEXT("ember") || Script) && Talent(P,TEXT("kindle_all")));
	if (Jet)
	{
		if (Talent(P,TEXT("long_tube"))) C.Range+=2;
		if (C.bAimed) C.Range+=3;
		if (P.Combat.bPressurised) { C.Damage*=1.35f; C.bIgnites=true; }
		if (P.Combat.bBrine) { C.Element=TEXT("water"); C.bIgnites=false; }
	}
	if (M.Projectile==TEXT("fire_pot") && Talent(P,TEXT("wide_pot"))) C.Splash+=.5f;
	Shot.Id=S.Next++; Shot.By=P.Id; Shot.Kind=M.Projectile; Shot.Friendly=Friendly;
	if (Jet && P.Combat.bBrine) Shot.Kind=TEXT("brine_jet");
	Shot.Power=C.bHeavy ? P.Charge : Jet && P.Combat.bPressurised ? 1.f : 0.f;
	if (M.Id==TEXT("palimpsest") && Shot.Power>=1) C.bIgnites=true;
	C.Pierce=(Shot.Power>=1 || M.Projectile==TEXT("bronze_wave") || M.Id==TEXT("glyph_3")) ? M.Pierce : 0;
	C.Speed=(M.Speed+Shot.Power*(M.FullSpeed-M.Speed))*(C.bAimed && Bow ? 1.25f : 1.f);
	const float U=FMath::Sin(YawRad), V=FMath::Cos(YawRad);
	C.bRetreat=Bow && (((P.X-P.PrevX)*U+(P.Z-P.PrevZ)*V)<-.000001f ||
		(P.X==P.PrevX && P.Z==P.PrevZ && P.Input.Mx*U+P.Input.Mz*V<0));
	C.Travel=Muzzle ? FMath::Min(P.Radius,M.Radius+.22f) : 0;
	const bool Pot=Friendly && M.Projectile==TEXT("fire_pot");
	Shot.Y=Jet ? 1.2f : Pot ? 1.51f : M.Projectile==TEXT("light_furrow") || M.Projectile==TEXT("bronze_wave") ? .59f :
		M.Gravity ? P.Height : Friendly ? 1.15f : 1.05f;
	if (Bolt) Shot.Y=1.37f;
	if (Script) Shot.Y=1.30f;
	float RailX=U, RailZ=V;
	if (Jet || Pot || Bolt || Script)
	{
		const float Forward=Jet ? 1.47f : Pot ? 1.41f : Bolt ? .90f : .62f;
		// Sweep from the torso to the real hand socket before starting the
		// parallel firing lane. A close wall or enemy shortens both offsets.
		const float Slope=MuzzleSide(M.Projectile)/Forward;
		RailX+=V*Slope; RailZ-=U*Slope;
		Shot.X=X; Shot.Z=Z;
		C.Travel=NozzleReach(S,Shot,RailX,RailZ,Forward);
	}
	Shot.X=X+C.Travel*RailX; Shot.Z=Z+C.Travel*RailZ;
	Shot.Vx=C.Speed*U; Shot.Vz=C.Speed*V;
	const auto* B=S.Find(Target);
	const float Distance=C.Gravity>0 ? FMath::Min(C.Range,B ? Length(B->X-X,B->Z-Z) : 8.f) : C.Range;
	C.Left=FMath::Max(.001f,Distance-C.Travel);
	if (C.Gravity>0)
	{
		const float Flight=FMath::Max(Vigil::Dt,C.Left/C.Speed);
		Shot.Vy=.5f*C.Gravity*Flight-Shot.Y/Flight;
	}
	auto& E=S.Emit(TEXT("loose"),P.Id,Target);
	E.Kind=Shot.Kind; E.Move=C.Move; E.Projectile=Shot.Id; E.Power=Shot.Power;
	E.X=Shot.X; E.Z=Shot.Z; E.Y=Shot.Y; E.Dx=U; E.Dz=V; E.Yaw=YawRad; E.Element=C.Element;
}

void Loose(FVigilSim& S, FVigilBody& P, const FMove& M)
{
	auto* B=Sight(S,P,M.Range+(M.Projectile==TEXT("fire_jet") ? 5 : 0),M.Seek>0 ? 12.f : 7.f);
	float Angle=P.Input.Aim;
	if (B && (!M.Seek || P.Input.LockId==B->Id || FMath::Abs(Delta(Yaw(P,*B)-Angle))<=7*Rad))
		Angle+=Delta(Yaw(P,*B)-Angle)*(P.Input.LockId==B->Id ? 1.f : .75f);
	int32 Count=M.Count;
	float Spread=M.Spread;
	if (M.Projectile==TEXT("fire_jet"))
	{
		if (P.Combat.bPressurised && Talent(P,TEXT("double_nozzle"))) { Count+=2; Spread=8; }
		if (P.Input.Buttons&Button::Guard) Spread*=.5f;
	}
	for (int32 I=0; I<Count; ++I)
		EmitShot(S,P,M,Angle+(I-(Count-1)*.5f)*Spread*Rad,B ? B->Id : 0,P.X,P.Z);
	P.Combat.bNextCrit=false;
}

void Shards(FVigilSim& S, FVigilBody& P, float X, float Z, bool Forward)
{
	const int32 Count=Talent(P,TEXT("more_shards")) ? 8 : 5;
	TArray<int32,TInlineAllocator<24>> Targets;
	for (int32 I=0; I<S.Bodies.Num(); ++I)
	{
		const auto& B=S.Bodies[I];
		if (!B.IsHero() && Available(B) && (!Forward || Facing(P,B,90)) && !S.Blocked(X,Z,B.X,B.Z)) Targets.Add(I);
	}
	Targets.Sort([&S,X,Z](int32 I,int32 J) {
		const auto& A=S.Bodies[I]; const auto& B=S.Bodies[J];
		return Sq(A.X-X)+Sq(A.Z-Z)<Sq(B.X-X)+Sq(B.Z-Z);
	});
	const FMove Shard=FMove(TEXT("glass_shard"),1,1,1,0,0,12,10).Launch(TEXT("glass_shard"),22,.18f,20).Home(180).Magic(TEXT("glass"));
	const auto* Wounded=Shardseek(P) ? GlassTarget(S,P,X,Z,true) : nullptr;
	for (int32 I=0; I<Count; ++I)
	{
		const auto* B=Wounded ? Wounded : Targets.IsEmpty() ? nullptr : &S.Bodies[Targets[I%Targets.Num()]];
		const float Angle=(B ? FMath::Atan2(B->X-X,B->Z-Z) : P.Yaw)+(I-(Count-1)*.5f)*8*Rad;
		EmitShot(S,P,Shard,Angle,B ? B->Id : 0,X,Z,Forward);
	}
}
} // namespace Detail

void EnemyShot(FVigilSim& S, FVigilBody& A, int32 TargetId, FName Kind, float Damage, float Speed,
	float Radius, float Range, FName Element, bool Unguardable)
{
	const FMove M=FMove(Kind==TEXT("cinder_arrow") ? FName(TEXT("arrow")) : A.Action,1,1,1,0,0,Damage,0)
		.Launch(Kind,Speed,Radius,Range).Magic(Element);
	EmitShot(S,A,M,A.Yaw,TargetId,A.X,A.Z);
	S.Shots.Last().Combat.bUnguardable=Unguardable;
}

namespace Detail
{
// First root of a segment against a disc. Distances are fractions of the tick.
// Initial overlap is important for emitted shards and point-blank arrows.
static float Entry(float X, float Z, float DX, float DZ, float R)
{
	const float C=Sq(X)+Sq(Z)-Sq(R);
	if (C<=0) return 0;
	const float B=X*DX+Z*DZ, A=Sq(DX)+Sq(DZ), H=Sq(B)-A*C;
	return B<0 && A>.00000001f && H>=0 ? (-B-FMath::Sqrt(H))/A : MAX_flt;
}

static float WallTime(const FVigilSim& S, const FVigilShot& P, float DX, float DZ)
{
	// The same collision model drives static stone and boss-created cover.
	// Sample closer than the projectile radius, then refine first contact.
	const float R=P.Combat.Radius;
	const int32 N=FMath::Max(1,FMath::CeilToInt(Length(DX,DZ)/FMath::Max(.08f,FMath::Min(.18f,.8f*R))));
	const auto Touching=[&S,&P,DX,DZ,R](float T)
	{
		float X=P.X+DX*T, Z=P.Z+DZ*T;
		return S.Place(X,Z,R);
	};
	for (int32 I=0; I<=N; ++I)
	{
		float H=float(I)/N;
		if (!Touching(H)) continue;
		if (I==0) return 0;
		float L=float(I-1)/N;
		for (int32 J=0; J<10; ++J)
		{
			const float M=.5f*(L+H);
			if (Touching(M)) H=M; else L=M;
		}
		return H;
	}
	return MAX_flt;
}

static FName Contact(FVigilSim& S, FVigilBody& P, FVigilShot& Shot, FVigilBody& B, float Angle, bool Splash=false)
{
	auto& C=Shot.Combat;
	const bool Full=(Shot.Kind==TEXT("glass_arrow") || C.Move==TEXT("quarrel")) && Shot.Power>=1;
	const bool Twice=Full && B.Combat.Marked>S.Tick && Talent(P,TEXT("heartwood"));
	FImpact H{C.Move,C.Damage,C.Stagger,Angle,C.Element};
	H.bWeapon=C.bWeapon; H.bHeavy=C.bHeavy; H.bFinisher=C.bFinisher; H.bRanged=true;
	H.bSplash=Splash;
	H.bUnguardable=C.bUnguardable || (Splash && B.Kind==TEXT("echo")); H.bPatient=C.bPatient;
	H.Shot=&C; H.Hits=C.Struck.Num(); H.Power=Shot.Power; H.Push=C.Push;
	H.SkillStart=C.SkillStart;
	const float Before=B.Hp;
	const int32 Region=B.Enemy.PendingRegion;
	const FName Weight=Connect(S,P,B,H);
	C.Struck.Add(B.Id);
	B.Enemy.PendingRegion=-1;
	if (Weight.IsNone() || Weight==TEXT("perfect")) return Weight;
	if (C.Move==TEXT("pinning_roll") && Weight!=TEXT("guarded")) Pin(S,B,Shot.Friendly ? 105 : 36);
	if (Twice && B.Live()) { ++H.Hits; B.Enemy.PendingRegion=Region; Connect(S,P,B,H); }
	if (P.Kind == TEXT("toxotes"))
	{
		if (C.bFinisher && Talent(P,TEXT("pin"))) Pin(S,B,48);
		if (Full && C.First && Talent(P,TEXT("wire")))
		{
			Zone(S,P,TEXT("wire"),C.FirstX,C.FirstZ,.3f,144);
			auto& Wire=S.Fields.Last();
			Wire.Tx=B.X; Wire.Tz=B.Z;
			Pin(S,B,48);
		}
		if (Full && !B.Live() && Talent(P,TEXT("glass_net")))
		{
			Burst(S,B.X,B.Z,4,TEXT("glass"),P.Id);
			for (auto& E : S.Bodies)
				if (!E.IsHero() && Dist(B,E)<=4) Pin(S,E,96);
		}
	}
	C.First=B.Id; C.FirstX=B.X; C.FirstZ=B.Z;
	if (Shot.Kind==TEXT("brine_jet") && B.Hp<Before && Weight!=TEXT("guarded"))
		Apply(S,B,TEXT("soaked"),P.Id);
	if (Shot.Friendly && (C.bIgnites || (!S.Original && C.Element==TEXT("fire") && B.Combat.Soaked)))
	{
		const bool Longer=!S.Original && C.bHeavy && C.bIgnites && Boon(P,TEXT("lit_edge"));
		Apply(S,B,TEXT("burning"),P.Id,Longer ? 2*Vigil::Rate : 0);
	}
	if (Shot.Friendly && !Splash && C.UndertowRelease>=0 && B.Hp<Before && Weight!=TEXT("guarded"))
	{
		// Fire from the direct hit resolves first. Remove Undertow from the
		// rest of this volley, including siblings still travelling next tick.
		for (auto& Other : S.Shots)
			if (Other.By==P.Id && Other.Combat.UndertowRelease==C.UndertowRelease) Other.Combat.UndertowRelease=-1;
		C.UndertowRelease=-1;
		Undertow(S,P,B);
	}
	return Weight;
}

static void Land(FVigilSim& S, FVigilBody& P, FVigilShot& Shot, FName Material)
{
	auto& C=Shot.Combat;
	if (C.Splash>0)
		for (auto& B : S.Bodies)
		{
			if (Shot.Friendly==B.IsHero() || !Available(B) || (!S.Original && B.Combat.ExecutionOwner) ||
				C.Struck.Contains(B.Id)) continue;
			if (Sq(Shot.X-B.X)+Sq(Shot.Z-B.Z) <= Sq(C.Splash+B.Radius) && !S.Blocked(Shot.X,Shot.Z,B.X,B.Z))
				Contact(S,P,Shot,B,FMath::Atan2(B.X-Shot.X,B.Z-Shot.Z),true);
		}
	if ((Shot.Kind == TEXT("great_fire") || C.Move == TEXT("palimpsest")) && Talent(P,TEXT("glassfall")))
		Shards(S,P,Shot.X,Shot.Z,false);
	auto& E=S.Emit(TEXT("land"),P.Id);
	E.Projectile=Shot.Id; E.Kind=Shot.Kind; E.Move=C.Move; E.Material=Material; E.Element=C.Element;
	E.X=Shot.X; E.Y=FMath::Max(0.f,Shot.Y); E.Z=Shot.Z;
	E.Dx=Shot.Vx/C.Speed; E.Dz=Shot.Vz/C.Speed; E.Splash=C.Splash; E.Power=Shot.Power;
}

static bool Fly(FVigilSim& S, FVigilShot& Shot)
{
	auto* P=S.Find(Shot.By);
	auto& C=Shot.Combat;
	if (!P || C.Speed<=0) return true;
	float Angle=FMath::Atan2(Shot.Vx,Shot.Vz);
	if (C.Seek>0)
	{
		const auto* B=S.Find(C.Target);
		if (B && B->Live())
		{
			const float Max=C.Seek*Rad*Vigil::Dt;
			const float D=Delta(FMath::Atan2(B->X-Shot.X,B->Z-Shot.Z)-Angle);
			Angle+=FMath::Clamp(D,-Max,Max);
			Shot.Vx=FMath::Sin(Angle)*C.Speed;
			Shot.Vz=FMath::Cos(Angle)*C.Speed;
		}
	}
	const float DX=Shot.Vx*Vigil::Dt, DZ=Shot.Vz*Vigil::Dt;
	const float OX=Shot.X, OZ=Shot.Z;
	float Stop=FMath::Min(WallTime(S,Shot,DX,DZ),C.Left/(Vigil::Dt*C.Speed));
	FName Material=TEXT("marble");
	if (!Shot.Friendly)
		for (const auto& F : S.Fields)
		{
			if (F.Kind!=TEXT("dome") || F.Until<=S.Tick) continue;
			const float X=OX-F.X, Z=OZ-F.Z;
			// Trace back from outside for a shot leaving a dome.
			const float HitTime=Sq(X)+Sq(Z)>=Sq(F.R) ? Entry(X,Z,DX,DZ,F.R) :
				Sq(X+DX)+Sq(Z+DZ)>=Sq(F.R) ? 1-Entry(X+DX,Z+DZ,-DX,-DZ,F.R) : MAX_flt;
			if (HitTime>=0 && HitTime<Stop) { Stop=HitTime; Material=TEXT("glass"); }
		}
	for (;;)
	{
		FVigilBody* Victim=nullptr;
		float First=MAX_flt;
		for (auto& B : S.Bodies)
		{
			// In the first build a projectile crossing a teammate's reserved
			// victim counted that crossing. Connect still rejects the hit and
			// Contact records it without spending a penetration.
			if (B.IsHero()==Shot.Friendly || !Available(B) || (!S.Original && B.Combat.ExecutionOwner) ||
				C.Struck.Contains(B.Id)) continue;
			const float T=B.Kind==TEXT("quadriga") ?
				VigilEnemies::ShotRegion(B,OX,OZ,OX+DX,OZ+DZ,C.Radius,Shot.Y) :
				Entry(OX-B.PrevX,OZ-B.PrevZ,DX+B.PrevX-B.X,DZ+B.PrevZ-B.Z,B.Radius+C.Radius);
			if (T>1 || T>Stop || T>=First || (C.Gravity>0 && Shot.Y+Shot.Vy*Vigil::Dt*T>B.Height+B.Y+C.Radius))
			{
				B.Enemy.PendingRegion=-1;
				continue;
			}
			if (Victim) Victim->Enemy.PendingRegion=-1;
			Victim=&B; First=T;
		}
		if (!Victim) break;
		Shot.X=OX+DX*First; Shot.Z=OZ+DZ*First;
		const FName Result=Contact(S,*P,Shot,*Victim,Angle);
		if (Result.IsNone()) continue;
		if (Result==TEXT("perfect") && Victim->Kind!=TEXT("kandelaptes") && !Secondary(C.Move))
		{
			Shot.By=Victim->Id; Shot.Friendly=Victim->IsHero();
			C.Struck.Reset(); C.First=0; C.bCrit=false; C.SkillStart=0; C.UndertowRelease=-1;
			Shot.Vx=-Shot.Vx; Shot.Vz=-Shot.Vz;
			C.Left=C.Range; C.Travel=0; C.Target=P->Id; C.bIgnites=C.Element==TEXT("fire");
			return false;
		}
		if (C.Pierce<=0)
		{
			Stop=First;
			Material=Result==TEXT("perfect") || Result==TEXT("guarded") ? FName(TEXT("bronze")) :
				Victim->IsHero() ? FName(TEXT("flesh")) : VigilEnemies::Material(Victim->Kind);
			break;
		}
		--C.Pierce;
	}
	const float T=FMath::Clamp(Stop,0.f,1.f), Dt=T*Vigil::Dt;
	Shot.X=OX+DX*T; Shot.Z=OZ+DZ*T;
	Shot.Y+=Dt*(Shot.Vy-.5f*C.Gravity*Dt); Shot.Vy-=C.Gravity*Dt;
	C.Left-=Dt*C.Speed; C.Travel+=Dt*C.Speed;
	if (C.Element==TEXT("fire") || (Shot.Friendly && Shot.Kind==TEXT("glass_script") && C.bIgnites))
		FireAt(S,Shot.X,Shot.Z,Stop<=1 ? FMath::Max(C.Splash,C.Radius) : C.Radius);
	if (Stop<=1 || Shot.Y<=0 || C.Left<=.00001f)
	{
		Land(S,*P,Shot,Material);
		return true;
	}
	return false;
}
} // namespace Detail

void Shots(FVigilSim& S)
{
	// Sample the committed pose after movement for this frame's display.
	// Fields also resample before the next tick's protection checks.
	FollowStandards(S);
	// A perfect ward or a fire pot can create more shots while resolving a
	// contact. Move the current shot out so appending cannot invalidate it.
	// New shots start moving on the next tick.
	for (int32 I=S.Shots.Num()-1; I>=0; --I)
	{
		auto Shot=MoveTemp(S.Shots[I]);
		if (Fly(S,Shot)) S.Shots.RemoveAt(I,1,EAllowShrinking::No);
		else S.Shots[I]=MoveTemp(Shot);
	}
}
} // namespace VigilCombat

#include "VigilCombat.Check.inl"
