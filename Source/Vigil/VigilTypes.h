#pragma once

#include "CoreMinimal.h"
#include "VigilCombatState.h"
#include "VigilEnemyState.h"

// The native rules keep the original units. X runs across the nave and Z runs
// down it. Y is height. Positive yaw turns toward +X. All timings are 60 Hz ticks.
namespace Vigil
{
    inline constexpr int32 Rate = 60;
    inline constexpr float Dt = 1.f / Rate;
    // Round half ticks up, as in the first game's msToTicks. Multiplying by
    // .06f can put the same 175 ms window on different sides of 10.5 when
    // the optimizer folds constants or fuses a floating-point operation.
    inline int32 Ticks(float Milliseconds)
    {
        return FMath::Max(1, int32(double(Milliseconds) * Rate + 500.) / 1000);
    }
    inline FVector World(float X, float Z, float Y=0.f) { return FVector(Z * 100.f, -X * 100.f, Y * 100.f); }
    inline FRotator Rotation(float Yaw) { return FRotator(0,-FMath::RadiansToDegrees(Yaw),0); }
    inline bool FirstHero(FName Kind)
    {
        return Kind==TEXT("martim") || Kind==TEXT("toxotes") || Kind==TEXT("kandelaptes");
    }
    inline bool Hero(FName Kind)
    {
        return FirstHero(Kind) || Kind==TEXT("varangian") || Kind==TEXT("spatharios") || Kind==TEXT("melodos") || Kind==TEXT("alchemist");
    }
    inline bool Boss(FName Kind)
    {
        return Kind==TEXT("chain_warden") || Kind==TEXT("bellfounder") || Kind==TEXT("porphyry_empress") || Kind==TEXT("sounder") || Kind==TEXT("quadriga") || Kind==TEXT("horologist") || Kind==TEXT("keeper") || Kind==TEXT("echo");
    }
}

namespace VigilButton
{
    enum : int32
    {
        Light=1, HeavyHold=2, Guard=4, Dodge=8, SkillQ=16, SkillE=32, SkillR=64,
        Flask=128, Interact=256, Sprint=512, CancelCharge=1024,
        Presses=Light|Dodge|SkillQ|SkillE|SkillR|Flask|CancelCharge,
        // An optional, positive target tag travels in the existing button word.
        InteractTargetShift=11, InteractTargetMask=0x7ffff800
    };
}

namespace VigilCondition
{
    enum : int32
    {
        Burning=1, Soaked=2, Gilded=4, Rung=8, Bleeding=16, Shielded=32, Standard=64, Invulnerable=128,
        Marked=256, Leafed=512, Oiled=1024, Pinned=2048
    };
}

struct FVigilInput
{
    int32 Seq=0;
    float Mx=0, Mz=0, Aim=PI;
    int32 Buttons=0, LockId=0;
};

struct FVigilBuild
{
    FName Hero=TEXT("martim");
    FName WeaponSet=NAME_None;
    TArray<FName> Perks, Talents;
    TMap<FName,FString> Look;
    int32 Gear=0, Tier=1;
    float Damage=1, Stagger=1, Health=1, Stamina=1, SkillDamage=1, FervourGain=1;
    float CritChance=0.06f, DodgeCost=1, PerfectWindow=1, Execution=1, GuardCost=1;
};

// Authoritative in memory. VigilWire encodes the presentation subset field by field.
struct FVigilBody
{
    int32 Id=0;
    FName Kind;
    FString Name;
    float X=0, Y=0, Z=0, Yaw=0, Vx=0, Vz=0, PrevX=0, PrevZ=0, PrevYaw=0;
    float Hp=100, MaxHp=100, Stagger=0, MaxStagger=100, Radius=0.4f, Height=1.8f;
    FName Action=TEXT("locomotion");
    int32 ActionTick=0, Windup=0, Active=0, Recovery=0, FrozenUntil=0, Conditions=0;
    int32 Phase=1, Phases=1, Variant=0, Target=0, SpawnTick=0, DeathTick=0;
    FName EchoOf, Trait;
    float Stamina=100, MaxStamina=100, Fervour=0, MaxFervour=100, Shield=0, Charge=0;
    int32 Cooldowns[3]={0,0,0};
    int32 Flasks=3, Combo=0, Tesserae=0, Experience=0, Banked=0, BaseLoot=0, SpawnWave=0;
    TArray<FName> Drops, Boons, Offers;
    FName Purse, Vote, Killer, Picked;
    int32 DownUntil=0, Downs=0, LastSeq=0, Gear=0, Tier=1;
    float ReviveProgress=0;
    bool Out=false, RungOut=false, SecondWind=true, Ready=false, Paid=false;
    // Teammates may have moved on by the time the final packet is read.
    // Bind the departure to the fighter, even on a timeout or a late join.
    int32 RungWatch=0;
    bool RungDawn=false;
    int32 SettlementWatch(int32 PartyWatch) const
    {
        return (RungOut || Out) && RungWatch>0 ? RungWatch : PartyWatch;
    }
    FName SettlementOutcome(FName TeamResult,bool Interrupted=false) const
    {
        if (Out) return TEXT("fell");
        if (RungOut) return RungDawn ? TEXT("dawn") : TEXT("rang_out");
        if (TeamResult==TEXT("dawn")) return TEXT("dawn");
        return Interrupted ? TEXT("rang_out") : TEXT("fell");
    }
    // Host-only reconnect grace. The inert body cannot hold a party objective.
    bool bSuspended=false;
    FVigilInput Input;
    FVigilBuild Build;
    FVigilCombatState Combat;
    FVigilEnemyState Enemy;

    bool IsHero() const { return Vigil::Hero(Kind); }
    bool IsBoss() const { return Vigil::Boss(Kind); }
    bool Live() const { return Hp>0 && !Out && !RungOut && !DownUntil; }
    int32 Duration() const { return Windup+Active+Recovery; }
    void Act(int32 Tick, FName NewAction, int32 W=0, int32 A=0, int32 R=0)
    {
        Action=NewAction; ActionTick=Tick; Windup=W; Active=A; Recovery=R;
    }
    FVector World(float Offset=0) const { return Vigil::World(X,Z,Y+Offset); }
};

struct FVigilShot
{
    int32 Id=0, By=0;
    FName Kind;
    float X=0, Y=0, Z=0, Vx=0, Vy=0, Vz=0, Power=0;
    bool Friendly=false;
    FVigilShotState Combat;
};

struct FVigilField
{
    int32 Id=0, By=0;
    FName Kind;
    float X=0, Z=0, R=0, Tx=0, Tz=0;
    int32 Warn=0, Start=0, End=0, Until=0, Lit=0;
    FVigilFieldState Combat;
};

struct FVigilWarning
{
    int32 Id=0, By=0, Tick=0, Lands=0, AimLockTick=0;
    FName Shape, Move;
    float X=0, Z=0, Yaw=0, Length=0, Width=0, Radius=0, Angle=0;
    bool Red=false;
};

struct FVigilEvent
{
    FName Type, Kind, Move, Weight, Element, Material, Result;
    int32 Tick=0, By=0, Target=0, Id=0, Projectile=0, Phase=0, Watch=0, Wave=0;
    float X=0, Y=0, Z=0, Dx=0, Dz=0, Tx=0, Tz=0, Yaw=0, Damage=0, Amount=0, Power=0, Radius=0, Splash=0;
    bool Killed=false, Crit=false, On=false, Broken=false, Boss=false;
};

// Simulation and the presentation copy share this state. Transient presentation
// events are consumed once per displayed frame, including between fixed steps.
struct FVigilFrame
{
    int32 Tick=0, LocalId=0, LockId=0, Host=0;
    // Ordinal of the last event in a network snapshot, scoped to NightId.
    int32 EventSequence=0;
    FName Phase=TEXT("hub"), State=TEXT("gilded"), Difficulty=TEXT("lamplight"), Result;
    int32 Watch=1, Wave=1, Waves=3, Until=0, NextWave=0, WaveStart=0, EnemiesLeft=0, Lamps=4095;
    bool Boss=false, Online=false, Paused=false, GentleTiming=false;
    // Rehearsals never join the network or post a night receipt.
    FName Practice;
    bool Defence=false;
    FName DefenceResult;
    int32 DefenceTick=0;
    int32 PracticeHits=0, PracticeStart=0, PracticeEnd=0;
    float PracticeDamage=0, PracticeLast=0;
    bool Original=false;
    bool Bellfounder=false, Sounding=false, Hour=false, Keeper=false;
    float Flood=0, RewardNow=1, RewardNext=1;
    TArray<FName> Oaths, OathOffers;
    TArray<FVigilBody> Bodies;
    TArray<FVigilShot> Shots;
    TArray<FVigilField> Fields;
    TArray<FVigilWarning> Warnings;
    TArray<FVigilEvent> Events;
    FString NightId, Address, Notice;
    // Presentation only. A dedicated model view requests its skin mips.
    bool HeroPreview=false;
    // Local camera progress. The host, saves and snapshot stream omit it.
    float DawnSeconds=-1.f, FaceStudy=0.f;
    float VictorySeconds=-1.f, TimeAtRest=-1.f;
    // Elapsed fraction of this rendered 60 Hz interval. Never used by rules.
    float PoseFraction=0.f;
    FVector Camera=FVector::ZeroVector;
    FRotator View=FRotator::ZeroRotator;
    float Volume=1, Music=0.65f, Effects=1, Ambience=0.7f, Flash=1, Shake=1, Freeze=1, Rumble=1;
    int32 Quality=2;

    const FVigilBody* Find(int32 Id) const { return Bodies.FindByPredicate([Id](const FVigilBody& B){return B.Id==Id;}); }
    FVigilBody* Find(int32 Id) { return Bodies.FindByPredicate([Id](const FVigilBody& B){return B.Id==Id;}); }
    const FVigilBody* Local() const { return Find(LocalId); }
    bool Fighting() const { return Phase==TEXT("wave") || Phase==TEXT("breath"); }
};
