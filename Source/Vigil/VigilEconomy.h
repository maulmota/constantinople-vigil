#pragma once

#include "CoreMinimal.h"

// An Id names a rule. A UID names a particular owned copy, even in the chest.
struct FVigilGear
{
    int32 UID = 0;
    FName Id;
    int32 Rank = 0;
    bool bBound = false;
};

struct FVigilItem
{
    FName Id, Slot, Hero, Trait, Primary;
    FName WeaponSet; // None for the original kits and all shared gear.
    FString Name, Grade, TraitText;
    int32 Price = 0, Tier = 1;
    TMap<FName, int32> Stats;
};

struct FVigilTalent
{
    FName Id;
    FString Label, Text;
};

struct FVigilTalentPath
{
    FString Name;
    TArray<FVigilTalent> Tiles;
};

struct FVigilStock
{
    FName Charm;
    FString Dye;
    int32 DyePrice = 45;
};

struct FVigilEquipment
{
    TMap<FName, int32> Equipped;
    TArray<int32> Tiles = {0, 0, 0};
    int32 Spent() const { return Tiles.Num() == 3 ? Tiles[0] + Tiles[1] + Tiles[2] : 0; }
};

struct FVigilLoadout : FVigilEquipment
{
    bool bSaved = false;
};

struct FVigilFighter : FVigilEquipment
{
    FName Hero;
    FString Name;
    int32 Level = 1, XP = 0;
    TArray<FVigilGear> Bag;
    TMap<FName, FString> Look;
    TArray<FVigilLoadout> Builds;

    FVigilFighter() { Builds.SetNum(3); }
    const FVigilGear* FindGear(int32 UID) const
    {
        return Bag.FindByPredicate([UID](const FVigilGear& G) { return G.UID == UID; });
    }
};

struct FVigilNightResult
{
    FString Id;
    FName Outcome;
    int32 Banked = 0, Lost = 0, XP = 0, Watch = 1;
    FName Killer;
    TArray<FName> Drops;
    FName Purse;
    int32 PreviousLevel = 1;
};
