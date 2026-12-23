#pragma once

#include "CoreMinimal.h"

// Keep the authored units of Game idea/Data/enemies.json. Range decides when
// to plant the feet. Reach is the damaging shape from that planted origin,
// before the displacement of a lunge. Span is a full angle or a full width.
namespace VigilMonsters
{
	struct FMove
	{
		FName Id;
		int32 WindupMs;
		int32 ActiveMs;
		int32 RecoveryMs;
		float Damage;
		float Range;
		FName Shape;
		float Reach;
		float Span = 0;
		bool bRed = false;
		float Dash = 0;
		int32 Travel = 0;
		FName Next = NAME_None;
		bool bFollowUp = false;
	};

	struct FHost
	{
		FName Id;
		const TCHAR* Name;
		FName Material;
		int32 Cost;
		float Health;
		float Stagger;
		float Radius;
		float Height;
		float Speed;
		float Acceleration;
		float Turn;
		float Mass;
		int32 Period;
		bool bBoss;
		TConstArrayView<FMove> Moves;
	};

	const FHost& Find(FName Kind);
	TConstArrayView<FMove> Reflection(FName Hero, FName WeaponSet = NAME_None);
}
