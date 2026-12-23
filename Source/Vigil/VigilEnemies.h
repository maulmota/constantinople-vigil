#pragma once

#include "CoreMinimal.h"

struct FVigilBody;
struct FVigilField;
struct FVigilSim;

namespace VigilEnemies
{
	void Init(FVigilBody& B);
	int32 Cost(FName Kind);
	FName Material(FName Kind);
	bool IsBoss(FName Kind);
	float Mass(FName Kind);

	// A hero can interrupt a weapon between its wind-up and this tick's hit.
	// Carry actor IDs only across the hero pass.
	using FPendingAttacks = TArray<int32, TInlineAllocator<20>>;
	void Step(FVigilSim& Sim, FPendingAttacks* Pending = nullptr);
	void Contacts(FVigilSim& Sim, const FPendingAttacks& Pending);
	void Separate(FVigilSim& Sim);
	bool Check(FString& Error);
	bool Locked(const FVigilBody& B, int32 Tick);
	void Interrupt(FVigilSim& Sim, FVigilBody& B);
	void AnswerBell(FVigilSim& Sim, const FVigilBody& Striker, FVigilBody& Bell);
	bool EchoWeapon(FName Move);
	void EchoContact(FVigilSim& Sim, FVigilBody& B, FVigilBody& Victim, FName Move, bool bFinisher);
	void EchoPulse(FVigilSim& Sim, const FVigilField& Field);
	void ModifyHit(FVigilSim& Sim, FVigilBody& Target, float& Damage, float& Stagger, bool Heavy);
	void Strain(FVigilSim& Sim, FVigilBody& Boss, float Damage);
	bool ChainContact(const FVigilSim& Sim, const FVigilBody& Attacker, const FVigilBody& Target, FName Shape,
		float Reach, float WidthOrDegrees, int32 Travel, int32 Age, FVigilBody& Probe);
	bool HitChain(FVigilSim& Sim, const FVigilBody& Attacker, FVigilBody& Target, FName Shape,
		float Reach, float WidthOrDegrees, int32 Travel, int32 Age, float Damage);
	bool HitRegion(FVigilSim& Sim, const FVigilBody& A, FVigilBody& B, FName Shape,
		float Reach, float Span, int32 Travel, int32 Age);
	float ShotRegion(FVigilBody& B, float AX, float AZ, float BX, float BZ, float R, float Height = 1.4f);
}
