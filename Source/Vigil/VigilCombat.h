#pragma once

#include "CoreMinimal.h"

struct FVigilBody;
struct FVigilFrame;
struct FVigilSim;
struct FVigilInput;

struct FVigilSkill
{
	FName Id;
	const TCHAR* Name;
	const TCHAR* Description;
	int32 Cost;
	int32 CooldownMs;
};

struct FVigilKit
{
	float Health;
	float Stamina;
	float WalkSpeed;
	float RunSpeed;
	const TCHAR* Weapon;
	const TCHAR* Guard;
	const TCHAR* Passive;
	FVigilSkill Skills[3];
};

namespace VigilCombat
{
	bool Check(FString& Error);
	const FVigilKit& Kit(FName Kind, FName WeaponSet=NAME_None);
	int32 Cost(const FVigilBody& Body, int32 Index);
	void InitHero(FVigilBody& Body);
	void ResetWatch(FVigilSim& Sim, FVigilBody& Body);
	void Input(FVigilSim& Sim, FVigilBody& Body, const FVigilInput& Command);
	void Fields(FVigilSim& Sim);
	void Status(FVigilSim& Sim, FVigilBody& Body);
	void ApplyPush(FVigilSim& Sim, FVigilBody& Body);
	void Player(FVigilSim& Sim, FVigilBody& Body);
	// Replay one 60 Hz locomotion step on a scratch copy of the latest
	// authoritative fighter. Frame.Tick is the tick being predicted.
	void PredictMove(FVigilFrame& Frame, FVigilBody& Body, const FVigilInput& Intent);
	void Attack(FVigilSim& Sim, FVigilBody& Body);
	void Shots(FVigilSim& Sim);
	void Calm(FVigilSim& Sim);
	void Revive(FVigilSim& Sim, FVigilBody& Body);
	bool Guarding(const FVigilBody& Body);
	// Predict the next heavy reservation from this pose, without mutating the frame.
	bool CanExecute(const FVigilFrame& Frame, const FVigilBody& Actor, const FVigilBody& Target);
	bool Touches(const FVigilBody& A, const FVigilBody& B, FName Shape,
		float Reach, float WidthOrDegrees, int32 Travel, int32 Age);
	FName Hit(FVigilSim& Sim, FVigilBody& Attacker, FVigilBody& Target, FName Move,
		float Damage, float Stagger, float Angle, bool Unguardable = false,
		bool Ranged = false, float PushMeters = 0.f, int32 Travel = 0, float Height = 1.15f,
		FName Element = NAME_None);
	void EnemyShot(FVigilSim& Sim, FVigilBody& A, int32 TargetId,
		FName Kind = TEXT("cinder_arrow"), float Damage = 13.f, float Speed = 19.f,
		float Radius = .25f, float Range = 18.f, FName Element = TEXT("fire"),
		bool Unguardable = false);
	void KnockDown(FVigilSim& Sim, FVigilBody& B, int32 DurationTicks = 192);
	void Apply(FVigilSim& Sim, FVigilBody& B, FName Condition, int32 By = 0);
	void Poise(FVigilSim& Sim, FVigilBody& B, float Amount, int32 By = 0);
}
