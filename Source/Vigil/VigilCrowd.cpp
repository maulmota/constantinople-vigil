#include "VigilCrowd.h"

#include "VigilCombat.h"
#include "VigilMonsters.h"
#include "VigilSim.h"

namespace VigilCrowd
{
namespace
{
	constexpr int32 Party=4, Host=18, Count=Party+Host;
	constexpr float Cycle=2.f*UE_PI;
	// Added only during contact resolution. Keep the real kit's maximum HP
	// for UI, and never emit a death or replace a mesh during measurement.
	constexpr float Reserve=8192.f;

	float Ease(float T)
	{
		T=FMath::Clamp(T,0.f,1.f);
		return T*T*(3.f-2.f*T);
	}

	float Bearing(const FVigilBody& A,const FVigilBody& B)
	{
		return FMath::Atan2(B.X-A.X,B.Z-A.Z);
	}

	// The first frame uses dev/nave.html's exact ground marks. Keep the local
	// fighter in the inner left slot so the shoulder camera looks down the nave.
	void Formation(FVigilSim& S)
	{
		const float T=Cycle*float(S.Tick%720)/720.f;
		const int32 Beat=S.Tick%240;
		static constexpr int32 Slots[]={1,0,2,3};
		for (int32 I=0; I<Party; ++I)
		{
			auto& B=S.Bodies[I];
			const float Side=I ? .24f : .16f;
			B.X=(Slots[I]-1.5f)*1.62f+Side*FMath::Sin(T*(I+2));
			B.Z=14.5f+.18f*FMath::Sin(T*(I+3));
		}
		for (int32 N=0; N<Host; ++N)
		{
			auto& B=S.Bodies[Party+N];
			const float Phase=1.31f*N;
			const float Strafe=.34f*(FMath::Sin(T*3+Phase)-FMath::Sin(Phase));
			B.X=(N%6-2.5f)*2.8f+Strafe;
			B.Z=8.f-(N/6)*5.f+.45f*FMath::Sin(T*(2+N%3));
			B.Y=0;
			if (N==2)
			{
				// The hound bounds in, plants, and runs back across the line.
				const float Flight=FMath::Clamp((Beat-31)/19.f,0.f,1.f);
				const float Forward=Flight*(1-Ease((Beat-73)/117.f));
				B.Z+=Forward*(13.1f-B.Z);
				B.X+=Forward*(-.96f-B.X);
				B.Y=4.f*.92f*Flight*(1-Flight);
			}
			if (N==3)
			{
				const float Advance=Ease(Beat/91.f)*(1-Ease((Beat-151)/89.f));
				B.Z+=Advance*(12.35f-B.Z);
				B.X+=Advance*(1.93f-B.X);
			}
		}
	}

	void Warn(FVigilSim& S,FVigilBody& B,const VigilMonsters::FMove& M,int32 Age)
	{
		auto& W=S.Warnings.AddDefaulted_GetRef();
		W.Id=S.Next++; W.By=B.Id; W.Tick=S.Tick-Age; W.Lands=W.Tick+B.Windup;
		W.AimLockTick=W.Lands-12;
		W.Move=M.Id; W.Shape=M.Shape; W.Red=M.bRed; W.X=B.X; W.Z=B.Z; W.Yaw=B.Yaw;
		if (M.Shape==TEXT("line")) { W.Length=M.Reach+M.Dash; W.Width=M.Span; }
		else { W.Radius=M.Reach; W.Angle=M.Span; }
		// The source scene overlays these two reference tells. Keep their
		// ground coordinates and span even while the performers move.
		if (M.Id==TEXT("slam"))
		{
			W.X=-2; W.Z=10; W.Yaw=0; W.Length=5; W.Width=2.5f;
		}
		if (M.Id==TEXT("chain_1"))
		{
			W.X=1.6f; W.Z=10; W.Yaw=0; W.Radius=4; W.Angle=100;
		}
		auto& E=S.Emit(TEXT("telegraph"),B.Id,B.Target);
		E.Id=W.Id; E.Move=W.Move; E.Kind=W.Shape; E.X=W.X; E.Z=W.Z; E.Yaw=W.Yaw;
	}

	void PoseHost(FVigilSim& S,int32 N)
	{
		auto& B=S.Bodies[Party+N];
		const bool Archer=B.Kind==TEXT("cinder_archer");
		const bool Warden=N==15;
		const bool Hound=N==2;
		const bool Guard=N==3;
		const int32 T=S.Tick;
		auto& P=S.Bodies[Archer ? (N/4+T/840)%Party : Guard ? 3 : 0];
		const int32 Age=Archer ? (T+42*(N/4)+78)%210 :
			Warden ? (T+44)%240 : Hound ? T%240 : Guard ? (T+22)%120 : -1;
		const auto& M=VigilMonsters::Find(B.Kind).Moves[0];
		const int32 Wind=Vigil::Ticks(float(M.WindupMs));
		const int32 Active=Vigil::Ticks(float(M.ActiveMs));
		const int32 Recovery=Vigil::Ticks(float(M.RecoveryMs));
		if (Age<0 || Age>=Wind+Active+Recovery)
		{
			if (T-B.ActionTick>=B.Duration() && B.Action!=TEXT("locomotion"))
				B.Act(T,TEXT("locomotion"));
			B.Yaw=Bearing(B,P);
			return;
		}
		if (!Age || !T)
		{
			B.Target=P.Id;
			B.Yaw=Bearing(B,P);
			B.Act(T-Age,M.Id,Wind,Active,Recovery);
			// The first frame intentionally contains just the browser's two
			// warnings. Subsequent casts advertise every fresh wind-up.
			if (Age<Wind && (T>0 || Warden || Guard)) Warn(S,B,M,Age);
		}
		if (B.Action!=M.Id)
		{
			if (T-B.ActionTick>=B.Duration() && B.Action!=TEXT("locomotion")) B.Act(T,TEXT("locomotion"));
			return;
		}
		if (Hound && Age>=Wind && Age<Wind+Active)
		{
			// A live leap normally allows an instant kill. Allow contact again
			// as soon as the paws land to retain the full crowd.
			B.Conditions|=VigilCondition::Invulnerable;
		}
		if (Age!=Wind) return;
		auto& E=S.Emit(TEXT("swing"),B.Id,B.Target);
		E.Move=M.Id; E.Yaw=B.Yaw; E.Weight=M.bRed ? TEXT("heavy") : TEXT("light");
		if (Archer)
		{
			VigilCombat::EnemyShot(S,B,B.Target);
			return;
		}
		if (Warden)
		{
			auto& Ground=S.Emit(TEXT("impact"),B.Id);
			Ground.X=-2; Ground.Z=10; Ground.Yaw=0; Ground.Move=M.Id;
			Ground.Material=TEXT("water"); Ground.Radius=5;
		}
		if (Guard && VigilCombat::Touches(B,P,M.Shape,M.Reach,M.Span,M.Travel,0))
			VigilCombat::Hit(S,B,P,M.Id,M.Damage,0,Bearing(B,P));
	}

	void Perform(FVigilSim& S,int32 I)
	{
		auto& P=S.Bodies[I];
		const int32 T=S.Tick;
		const auto& Aim=S.Bodies[Party+(I==0 ? 2 : I==3 ? 3 : I==1 ? 1 : 4)];
		FVigilInput Cmd;
		Cmd.Seq=T; Cmd.Aim=Bearing(P,Aim); Cmd.LockId=Aim.Id;
		// Scripted input goes through the same action buffer, wind-ups,
		// projectile release and attached equipment as the playable kits.
		const int32 Beat=(T+I*43)%240;
		if (Beat==34 || Beat==86 || Beat==138) Cmd.Buttons=VigilButton::Light;
		if (Beat>=170 && Beat<218 && I==0 && P.Kind!=TEXT("toxotes") && P.Kind!=TEXT("alchemist"))
			Cmd.Buttons=VigilButton::Guard;
		if ((T+I*181)%960==195) Cmd.Buttons=VigilButton::SkillE;
		VigilCombat::Input(S,P,Cmd);
		// The camera follows small measured steps, never a dash out of the
		// ensemble. Preserve strike facing but keep the set's floor marks.
		const float X=P.X,Z=P.Z;
		P.Vx=P.Vz=0;
		VigilCombat::Player(S,P);
		P.X=X; P.Z=Z;
		VigilCombat::Attack(S,P);
	}

	void Lighting(FVigilSim& S)
	{
		// Keep all twelve lamps lit for the initial comparison. Briefly dim
		// alternating banks later to exercise the live lantern transitions.
		const int32 Beat=S.Tick%720;
		S.Lamps=Beat>=540 && Beat<600 ? 0xAAA : Beat>=600 && Beat<660 ? 0x555 : 0xFFF;
		if (S.State==TEXT("burning")) S.HazardTicks=4319+(S.Tick-1)%360;
		if (S.State==TEXT("drowned")) S.HazardTicks=(S.Tick-1)%600;
		VigilCombat::Fields(S);
	}
}

void Begin(FVigilSim& S,int32 LocalId)
{
	if (S.Online || S.Party()!=Party || !S.Find(LocalId) || !S.Find(LocalId)->IsHero()) return;
	S.Bodies.RemoveAll([](const FVigilBody& B){return !B.IsHero() || !B.Live();});
	if (S.Bodies.Num()!=Party) return;
	for (int32 I=1; I<Party; ++I)
		if (S.Bodies[I].Id==LocalId) Swap(S.Bodies[0],S.Bodies[I]);
	S.LocalId=LocalId;
	// SaveResult also runs when abandoning a night. An empty ID keeps this
	// scene out of that path, even if it is closed from the pause menu.
	S.NightId.Reset();
	S.Rng.Initialize(275);
	S.Tick=S.HazardTicks=S.WaveStart=S.Until=S.NextWave=0;
	S.Watch=3; S.Wave=S.Waves=2; S.Boss=true; S.Phase=TEXT("wave");
	S.Freeze=0; S.Flood=0; S.Lamps=0xFFF; S.EnemiesLeft=Host;
	S.Shots.Reset(); S.Fields.Reset(); S.Warnings.Reset(); S.Events.Reset();
	S.Bodies.Reserve(Count);
	for (auto& P:S.Bodies)
	{
		VigilCombat::ResetWatch(S,P);
		P.Hp=P.MaxHp; P.Stamina=P.MaxStamina; P.Fervour=P.MaxFervour;
		P.Yaw=P.Input.Aim=UE_PI;
	}
	const FName Kinds[]={TEXT("drowned_oarsman"),TEXT("cinder_archer"),TEXT("gilt_hound"),TEXT("bronze_sentinel")};
	for (int32 N=0; N<Host; ++N)
	{
		auto& B=S.Spawn(N==15 ? FName(TEXT("chain_warden")) : Kinds[N%4],0,0);
		B.Act(0,TEXT("locomotion"));
	}
	S.Events.Reset();
	Formation(S);
	for (auto& B:S.Bodies) { B.PrevX=B.X; B.PrevZ=B.Z; }
	for (int32 N=0; N<Host; ++N) PoseHost(S,N);
}

void Step(FVigilSim& S)
{
	if (S.Online || S.Paused || S.Phase!=TEXT("wave") || !S.NightId.IsEmpty() || S.Bodies.Num()!=Count) return;
	++S.Tick;
	S.Warnings.RemoveAll([&S](const FVigilWarning& W){return S.Tick>W.Lands;});
	for (auto& B:S.Bodies)
	{
		B.PrevX=B.X; B.PrevZ=B.Z;
		B.Hp+=Reserve;
		B.Combat.PushX=B.Combat.PushZ=0;
	}
	Formation(S);
	Lighting(S);
	for (auto& B:S.Bodies) VigilCombat::Status(S,B);
	for (int32 N=0; N<Host; ++N) PoseHost(S,N);
	for (int32 I=0; I<Party; ++I) Perform(S,I);
	VigilCombat::Shots(S);
	for (auto& B:S.Bodies)
	{
		B.Vx=(B.X-B.PrevX)*Vigil::Rate; B.Vz=(B.Z-B.PrevZ)*Vigil::Rate;
		B.Hp=FMath::Clamp(B.Hp-Reserve+.003f*B.MaxHp,.45f*B.MaxHp,B.MaxHp);
	}
}
} // namespace VigilCrowd
