// Included only by development builds. Reference.mts supplies both inputs and
// answers so changing the C++ rule cannot silently change its expected result.
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "VigilCombat.ReferenceEdges.inl"

namespace VigilCombat::Detail
{
static bool CheckReference(FString& Result,FEdgeReport Report=nullptr)
{
	const FString Path=FPaths::ProjectSavedDir()/TEXT("CombatReference.tsv");
	TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines,*Path))
	{
		Result=FString::Printf(TEXT("Missing %s. Run Tools/Combat/Reference.mts first."),*Path);
		return false;
	}
	constexpr int32 Cases=57, Frames=240;
	if (Lines.Num()!=Cases*(Frames+1))
	{
		Result=FString::Printf(TEXT("Invalid combat reference length %d"),Lines.Num());
		return false;
	}
	TArray<FString> V;
	FString First;
	int32 Differences=0;
	for (int32 Case=0; Case<Cases; ++Case)
	{
		const int32 Header=Case*(Frames+1);
		if (Lines[Header].ParseIntoArray(V,TEXT("\t"),false)!=4)
		{
			Result=FString::Printf(TEXT("Invalid reference header at line %d"),Header+1);
			return false;
		}
		const FString Mode=V[0]+TEXT("/")+V[1];
		FVigilSim S;
		S.Rng.Initialize(7); S.Phase=TEXT("wave"); S.Difficulty=TEXT("dusk");
		S.Wave=S.Waves=1;
		S.Bodies.Reserve(128);
		FVigilBuild Build;
		Build.Hero=FName(*V[0]); Build.CritChance=0;
		auto& P=S.AddHero(Build,V[0]);
		P.Yaw=P.Input.Aim=0; P.Hp=55; P.Fervour=FCString::Atof(*V[3]);
		P.PrevX=P.PrevZ=P.X=P.Z=0;
		auto& B=S.Spawn(TEXT("drowned_oarsman"),0,FCString::Atof(*V[2]));
		B.MaxHp=B.Hp=B.MaxStagger=1000;
		int32 Hits=0;
		for (int32 I=1; I<=Frames; ++I)
		{
			if (Lines[Header+I].ParseIntoArray(V,TEXT("\t"),false)!=29 || FCString::Atoi(*V[0])!=I)
			{
				Result=FString::Printf(TEXT("Invalid reference frame at line %d"),Header+I+1);
				return false;
			}
			FVigilInput In;
			In.Seq=I; In.Buttons=FCString::Atoi(*V[1]);
			In.Mx=FCString::Atof(*V[2]); In.Mz=FCString::Atof(*V[3]); In.Aim=FCString::Atof(*V[4]);
			B.Act(S.Tick,TEXT("idle"),100000);
			S.Events.Reset();
			S.Input(P.Id,In);
			S.Step();
			for (const auto& E:S.Events) if (E.Type==TEXT("hit")) ++Hits;

			if (P.Action!=FName(*V[5]))
			{
				if (!Differences++) First=FString::Printf(TEXT("%s tick %d action %s expected %s"),*Mode,I,*P.Action.ToString(),*V[5]);
			}
			static const TCHAR* const Names[]={
				TEXT("actionTick"),TEXT("windup"),TEXT("active"),TEXT("recovery"),TEXT("x"),TEXT("z"),
				TEXT("vx"),TEXT("vz"),TEXT("yaw"),TEXT("stamina"),TEXT("charge"),TEXT("fervour"),TEXT("shield"),
				TEXT("flasks"),TEXT("combo"),TEXT("hp"),TEXT("shots"),TEXT("targetHP"),TEXT("hits"),TEXT("zones"),
				TEXT("conditions"),TEXT("targetConditions"),TEXT("stagger")
			};
			const float Data[]={
				float(P.ActionTick),float(P.Windup),float(P.Active),float(P.Recovery),P.X,P.Z,P.Vx,P.Vz,P.Yaw,
				P.Stamina,P.Charge,P.Fervour,P.Shield,float(P.Flasks),float(P.Combo),P.Hp,float(S.Shots.Num()),
				B.Hp,float(Hits),float(S.Fields.Num()),float(P.Conditions),float(B.Conditions),B.Stagger
			};
			static_assert(UE_ARRAY_COUNT(Data)==UE_ARRAY_COUNT(Names));
			for (int32 K=0; K<int32(UE_ARRAY_COUNT(Data)); ++K)
			{
				const float Expected=FCString::Atof(*V[K+6]);
				const float D=K==8 ? Delta(Data[K]-Expected) : Data[K]-Expected;
				if (FMath::IsFinite(D) && FMath::Abs(D)<.001f) continue;
				if (!Differences++) First=FString::Printf(TEXT("%s tick %d %s %.7f expected %s"),*Mode,I,Names[K],Data[K],*V[K+6]);
			}
		}
	}
	Result=FString::Printf(TEXT("Three.js reference, %d cases, %d frames, %d differences in %d fields %s"),
		Cases,Cases*Frames,Differences,Cases*Frames*24,*First);
	if (Differences!=0) return false;
	Lines.Reset();
	FString Edges;
	const bool Complete=CheckReferenceEdges(Path+TEXT(".edges"),Edges,Report);
	Result+=TEXT(" | ");
	Result+=Edges;
	return Complete;
}
} // namespace VigilCombat::Detail
