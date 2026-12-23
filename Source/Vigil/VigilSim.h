#pragma once

#include "VigilTypes.h"

struct FVigilSim : FVigilFrame
{
    int32 Next=1, HazardTicks=0;
    // One clock per side for the whole night. Reset() reconstructs this
    // simulation. Moving into another wave or replacing a fighter does not.
    int32 GoldenHourReady=0, EchoGoldenHourReady=0;
    FRandomStream Rng;
    // Server-side replay switch for pre-draft QA seeds. Reset clears it.
    bool LegacyDraft=false;
    // Local bot input keeps a readable pause even with untimed solo choices.
    int32 DecisionAt=0;
    // Only the first campaign uses the browser's shared 32-bit stream.
    // Keep all 32 bits until a range, index or critical roll is resolved.
    double Roll()
    {
        if (!Original) return Rng.FRand();
        OriginalSeed=OriginalSeed*1664525u+1013904223u;
        return double(OriginalSeed)/4294967296.0;
    }
    float Random() { return float(Roll()); }
    // A tide or telegraph in the browser did not occupy a body ID. The
    // first foe's attack pattern and a late arrival's drops depend on it.
    int32 CueId() { return Original ? NextCue++ : Next++; }
    void PayEnemy(FVigilBody& B);
    int32 Party() const;
    // Committed at the start of this Watch, alongside health and XP scaling.
    int32 WatchParty() const { return Playing; }
    bool Blocked(float AX,float AZ,float BX,float BZ) const;
    bool Place(float& X,float& Z,float R) const;
    bool Move(FVigilBody& Body,float Dx,float Dz) const;
    FVigilEvent& Emit(FName Type,int32 By=0,int32 Target=0);
    FVigilBody& Spawn(FName Kind,float X,float Z,int32 Variant=0);
    FVigilBody& AddHero(const FVigilBuild& Build,const FString& Name);
    void RemoveHero(int32 Id);
    void Reset(int32 Seed,FName NewState,FName NewDifficulty,bool IsOnline=false);
    void Start(int32 FirstWatch=1,bool BossOnly=false);
    void Input(int32 Id,const FVigilInput& Command);
    bool Choose(int32 Id,FName Command,FName Value=NAME_None);
    void Step();
    float HealthScale(bool IsBoss) const;
    float DamageScale() const;
    void UpdateRewards();
private:
    struct FEntry
    {
        FName Kind;
        int32 Wave=0, Mirror=0, Escort=0;
    };
    struct FPool
    {
        int32 Cost=0, XP=0;
        bool Rise=false;
        FName Last;
    };
    TArray<FEntry> Queue;
    FPool Pools[4];
    int32 Earned=0, WaveIndex=0, Deadline=0, Playing=1;
    uint32 OriginalSeed=1;
    int32 NextCue=1<<24;
    float SpawnHealth(float Base,bool IsBoss) const;
    bool TestBoss=false;
    int32 Budget(int32 Index,int32 Members) const;
    void Fill();
    bool HasEnemyFrom(int32 Index) const;
    void BeginWatch();
    void Breath();
    void BeginWave();
    void SpawnNext();
    void PayDeaths();
    void ClearWatch();
    void BoonPhase();
    void ChoicePhase();
    void ResolveVotes();
    void End(FName Outcome);
};
