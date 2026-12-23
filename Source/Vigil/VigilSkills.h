#pragma once

#include "VigilCombat.h"
#include "VigilSim.h"
#include "VigilDeck.h"

// Private contract for combat resolution and the individual weapon kits.
namespace VigilCombat::Detail
{
	inline constexpr float Rad = UE_PI / 180.f;
	inline constexpr float PushDecay = .88f;
	inline constexpr float Rivers[] = {15.f, 5.f, -5.f, -15.f};
	struct FPool { float X, Z; };
	inline constexpr FPool Lamps[] = {
		{-7.5f,15}, {7.5f,15}, {-10.5f,5}, {0,9}, {10.5f,5},
		{-5,0}, {5,0}, {-10.5f,-5}, {0,-9}, {10.5f,-5}, {-7.5f,-15}, {7.5f,-15}
	};

	inline float Sq(float V) { return V * V; }
	// Signed lateral offset in simulation metres. Actor-right maps to -X
	// facing down the nave. Enemy warnings and shots share this sightline.
	inline float MuzzleSide(FName Kind)
	{
		return Kind==TEXT("bolt") ? -.083f : Kind==TEXT("glass_script") ? -.085f : 0.f;
	}
	inline float Length(float X, float Z) { return FMath::Sqrt(Sq(X) + Sq(Z)); }
	inline float Dist(const FVigilBody& A, const FVigilBody& B) { return Length(B.X - A.X, B.Z - A.Z); }
	inline float Yaw(const FVigilBody& A, const FVigilBody& B) { return FMath::Atan2(B.X - A.X, B.Z - A.Z); }
	inline float Delta(float V) { return FMath::UnwindRadians(V); }
	inline bool Talent(const FVigilBody& A, FName Id) { return A.Build.Talents.Contains(Id); }
	inline bool Boon(const FVigilBody& A, FName Id) { return A.Boons.Contains(Id); }
	inline bool Available(const FVigilBody& A) { return A.Live() && A.Action != TEXT("spawn"); }
	inline bool Facing(const FVigilBody& A, const FVigilBody& B, float Degrees)
	{
		return FMath::Abs(Delta(Yaw(A, B) - A.Yaw)) <= Degrees * Rad;
	}
	inline void Advance(FVigilSim& S, FVigilBody& B, float Heading, float Meters)
	{
		S.Move(B, FMath::Sin(Heading) * Meters, FMath::Cos(Heading) * Meters);
	}

	// A move's times are authored in milliseconds and converted once to ticks.
	// Ground travel and hit geometry are separate so an attack can reach a body
	// at the end of a step without sliding into or through that body.
	struct FMove
	{
		FName Id, Shape, Element, Projectile;
		int32 Windup, Active, Recovery, Cancel, Travel = 0, Count = 1, Pierce = 0;
		float Stamina, Damage, Stagger, Reach = 0, Width = 0, Step = 0, Push = 0, Dash = 0, Height = 1.15f;
		float Speed = 0, FullSpeed = 0, Radius = 0, Range = 0, MoveShare = 0, Spread = 0, Seek = 0;
		float Splash = 0, Gravity = 0;
		bool bIgnites = false;

		FMove(FName Name, int32 W, int32 A, int32 R, int32 D, float Cost, float DamageIn, float StaggerIn)
			: Id(Name), Windup(Vigil::Ticks(float(W))), Active(Vigil::Ticks(float(A))), Recovery(Vigil::Ticks(float(R))),
			  Cancel(D ? Vigil::Ticks(float(D)) : Windup + Active + Recovery),
			  Stamina(Cost), Damage(DamageIn), Stagger(StaggerIn) {}
		FMove& Line(float L, float W, float Stride = 0) { Shape=TEXT("line"); Reach=L; Width=W; Step=Stride; return *this; }
		FMove& Arc(float R, float Degrees, int32 Direction = 0, float Stride = 0)
		{
			Shape=TEXT("arc"); Reach=R; Width=Degrees; Travel=Direction; Step=Stride; return *this;
		}
		FMove& Ring(float R) { Shape=TEXT("ring"); Reach=R; return *this; }
		FMove& Lunge(float Meters) { Dash=Meters; return *this; }
		FMove& Shove(float Meters) { Push=Meters; return *this; }
		FMove& At(float Y) { Height=Y; return *this; }
		FMove& Magic(FName E) { Element=E; return *this; }
		FMove& Launch(FName Kind, float SpeedIn, float RadiusIn, float RangeIn, float Strafe=0)
		{
			Projectile=Kind; Speed=FullSpeed=SpeedIn; Radius=RadiusIn; Range=RangeIn; MoveShare=Strafe; return *this;
		}
		FMove& Charged(float S, int32 Penetrations=0) { FullSpeed=S; Pierce=Penetrations; return *this; }
		FMove& Fan(int32 N, float Degrees) { Count=N; Spread=Degrees; return *this; }
		FMove& Home(float Degrees) { Seek=Degrees; return *this; }
		FMove& Burst(float R, bool Ignite, float G=0) { Splash=R; bIgnites=Ignite; Gravity=G; return *this; }
	};

	struct FWeapon
	{
		FMove Light[3];
		FMove Heavy, Close;
		float GuardSpeed, GuardArc, GuardTaken;
		bool bAim;
	};

	struct FImpact
	{
		FName Move;
		float Damage, Stagger, Angle;
		FName Element = NAME_None;
		float Push = 0, Height = 1.15f, Power = 0;
		int32 Travel = 0, Hits = 0;
		bool bWeapon = false, bHeavy = false, bFinisher = false, bExecute = false;
		bool bLinear = false, bRanged = false, bUnguardable = false, bPatient = false;
		const FVigilShotState* Shot = nullptr;
		bool bSplash = false;
		int32 SkillStart = 0;
	};

	const FWeapon& Weapon(FName Kind, FName WeaponSet=NAME_None);
	void Windlass(FVigilSim& S, const FVigilBody& B);
	const FMove* MoveFor(const FVigilBody& B);
	void Act(FVigilSim& S, FVigilBody& B, FName Action, int32 W=0, int32 A=0, int32 R=0);
	void Swing(FVigilSim& S, FVigilBody& B, const FMove& Move);
	void Gain(FVigilBody& B, float Amount);
	void Heal(FVigilSim& S, FVigilBody& B, float Amount);
	void RefreshOil(FVigilBody& P, int32 Tick);
	void BeginSkill(FVigilSim& S, FVigilBody& P, int32 Index);
	void Backwash(FVigilSim& S, FVigilBody& P, FName Move, int32 Cast);
	void FollowStandards(FVigilSim& S);
	bool GoldenHour(FVigilSim& S, bool bHostile);
	void Assist(FVigilSim& S, FVigilBody& B, float Progress);
	void Pin(FVigilSim& S, FVigilBody& B, int32 Ticks);
	float Hurt(FVigilSim& S, FVigilBody& B, float Amount, FVigilBody* By, FName Element=NAME_None, float Dx=0, float Dz=0);
	// Resolve secondary kills with the true owner and normal death handling,
	// but never propagate another damaging boon from the same event.
	float HurtByBoon(FVigilSim& S, FVigilBody& B, float Amount, FVigilBody& By, FName Element, float Dx=0, float Dz=0);
	FName Connect(FVigilSim& S, FVigilBody& A, FVigilBody& B, const FImpact& Hit);
	void Burst(FVigilSim& S, float X, float Z, float Radius, FName Material, int32 By=0);
	void Pulse(FVigilSim& S, FVigilBody& P, float X, float Z, float Radius, FName Move,
		float Damage, float Stagger, FName Element, float Degrees=360.f, float Push=0.f, int32 Cast=-1);
	FVigilBody* Sight(FVigilSim& S, const FVigilBody& P, float Range, float Degrees);
	void EmitShot(FVigilSim& S, FVigilBody& P, const FMove& M, float YawRad, int32 Target,
		float X, float Z, bool Muzzle=true);
	void Loose(FVigilSim& S, FVigilBody& P, const FMove& M);
	void Shards(FVigilSim& S, FVigilBody& P, float X, float Z, bool Forward);
	bool Cast(FVigilSim& S, FVigilBody& P, int32 Index);
	void Sustain(FVigilSim& S, FVigilBody& P, int32 Age);
	void FireAt(FVigilSim& S, float X, float Z, float Radius);
	void Zone(FVigilSim& S, const FVigilBody& Owner, FName Kind, float X, float Z, float R, int32 Life);
	void Inside(FVigilSim& S, FVigilBody& B);
	void WaterEcho(FVigilSim& S, const FVigilField& F);
	void EndLeaf(FVigilSim& S, FVigilBody& B, bool Explode, bool Saved=false);
	void PassMark(FVigilSim& S, const FVigilBody& B);
}
