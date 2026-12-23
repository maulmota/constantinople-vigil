#pragma once

#include "VigilTypes.h"

// A final blow belongs to presentation. The host still settles on its usual
// tick and players who leave during a fall have their real receipt already.
struct FVigilVictory
{
    struct FStroke
    {
        int32 Id,Start,Windup,Active,Recovery,Locked;
        FName Kind,Action;
        float Charge,Yaw;
    };
    TArray<FStroke,TInlineAllocator<4>> Strokes;
    FVigilFrame Shot;
    TArray<FVigilEvent> Ending;
    FString LastNight;
    int32 LastWatch=0,LastTick=-1,StartTick=0;
    float Seconds=-1.f,Rest=-1.f;
    bool bWasWave=false,bCut=false;
    bool Showing() const { return Seconds>=0.f; }

    void Remember(const FVigilFrame& F)
    {
        Strokes.Reset();
        for (const auto& B:F.Bodies)
        {
            if (!B.IsHero() || !B.Live() || B.Action==TEXT("locomotion") || B.Duration()<=0) continue;
            Strokes.Add(FStroke{B.Id,B.ActionTick,B.Windup,B.Active,B.Recovery,B.FrozenUntil,
                B.Kind,B.Action,B.Charge,B.Yaw});
        }
    }

    static bool MusicAtCut(const FVigilEvent& E)
    {
        return E.Type==TEXT("watchClear") || E.Type==TEXT("over") || E.Type==TEXT("loot") ||
               E.Type==TEXT("boon") || E.Type==TEXT("oath") || E.Type==TEXT("ringOut");
    }

    void Start(const FVigilFrame& F)
    {
        Seconds=0.f;
        StartTick=F.Tick;
        Shot=F;
        Shot.Phase=TEXT("wave"); Shot.Result=NAME_None;
        Shot.Boss=F.Boss || F.Bodies.ContainsByPredicate([](const FVigilBody& B)
        {
            return B.IsBoss() && B.Hp<=0 && B.DeathTick>0;
        });
        Shot.LockId=Shot.EnemiesLeft=0;
        Shot.Shots.Reset(); Shot.Fields.Reset(); Shot.Warnings.Reset();
        Shot.Paused=false; Shot.DawnSeconds=Shot.TimeAtRest=-1.f;
        // ClearWatch returns fighters to locomotion before broadcasting.
        // Keep the swing that was already visible. Keep the actual contact
        // positions, fired flasks, wounds and knocked-down status.
        for (const auto& S:Strokes)
        {
            auto* B=Shot.Find(S.Id);
            if (!B || B->Kind!=S.Kind || !B->Live() || B->Action!=TEXT("locomotion") ||
                F.Tick>=S.Start+S.Windup+S.Active+S.Recovery) continue;
            B->Act(S.Start,S.Action,S.Windup,S.Active,S.Recovery);
            B->Charge=S.Charge; B->Yaw=S.Yaw; B->FrozenUntil=S.Locked;
        }
        for (auto& B:Shot.Bodies)
        {
            B.PrevX=B.X; B.PrevZ=B.Z; B.PrevYaw=B.Yaw;
            B.Vx=B.Vz=0;
            B.Input={};
        }
    }

    // The source pose comes from the visible wave. A late join never
    // resurrects a stale body, even if the first packet has event history.
    void Step(FVigilFrame& F,float Dt,bool Play)
    {
        bCut=false;
        F.VictorySeconds=F.TimeAtRest=-1.f;
        const bool Same=F.NightId==LastNight && F.Watch==LastWatch && F.Tick>=LastTick;
        const auto* Me=F.Local();
        const bool End=F.Phase==TEXT("over") && (F.Result==TEXT("dawn") || F.Result==TEXT("won"));
        const bool Decision=F.Phase==TEXT("boon") || F.Phase==TEXT("choice");
        const bool Allowed=Play && Same && (End || Decision) && !F.Paused && Me && Me->Live();
        const float StepTime=FMath::Max(0.f,Dt);
        const bool Opening=Allowed && bWasWave && F.Tick-LastTick<=18 &&
            F.Bodies.ContainsByPredicate([&](const FVigilBody& B)
            {
                return !B.IsHero() && B.Hp<=0 && B.DeathTick>0 && B.DeathTick<=F.Tick &&
                    F.Tick-B.DeathTick<=18;
            });
        if (Opening) Start(F);
        else if (Showing())
        {
            Seconds+=StepTime;
            if (!Allowed || Seconds>=(Shot.Boss?1.4f:.6f))
            {
                Seconds=-1.f;
                bCut=Same && (End || Decision) && !Ending.IsEmpty();
                if (!bCut) Ending.Reset();
                Shot.Events.Reset();
            }
            else Shot.Events.Reset();
        }
        if (Showing())
        {
            // Audio receives the contact with the original tick. Hold only
            // the hand / payment cues until the cards or sunrise arrive.
            for (const auto& E:F.Events) if (MusicAtCut(E)) Ending.Add(E);
            const float Frames=Seconds*Vigil::Rate;
            const int32 Whole=FMath::FloorToInt(Frames);
            Shot.Tick=StartTick+Whole;
            Shot.PoseFraction=Frames-Whole;
            Shot.VictorySeconds=F.VictorySeconds=Seconds;
            for (auto& B:Shot.Bodies)
                if (B.IsHero() && B.Live() && B.Duration()>0 && Shot.Tick>=B.ActionTick+B.Duration())
                {
                    B.Act(Shot.Tick,TEXT("locomotion"));
                    B.Charge=0;
                }
        }
        const bool Still=Play && !Showing() && !F.HeroPreview && !F.Paused &&
            (Decision || F.Phase==TEXT("waiting"));
        Rest=Still ? (Same && Rest>=0.f ? FMath::Min(12.f,Rest+StepTime) : 0.f) : -1.f;
        F.TimeAtRest=Rest;
        bWasWave=Play && F.Phase==TEXT("wave") && !F.Paused && Me && Me->Live();
        if (bWasWave) Remember(F);
        LastTick=F.Tick; LastWatch=F.Watch;
        if (LastNight!=F.NightId) LastNight=F.NightId;
    }

    // Use the held picture's bodies but never its synthetic motion clock.
    // FX has already consumed the fresh loot tiles when this is called.
    const FVigilFrame& ForSound(const FVigilFrame& F)
    {
        if (bCut)
        {
            Shot=F;
            // The server continued ticking during its reward countdown.
            // Rebase only deferred cues to the instant the hand is revealed.
            for (auto& E:Ending) E.Tick=F.Tick;
            Shot.Events.Insert(Ending.GetData(),Ending.Num(),0);
            Ending.Reset();
            bCut=false;
            return Shot;
        }
        if (!Showing()) return F;
        Shot.Tick=StartTick;
        Shot.Events.RemoveAll([](const FVigilEvent& E){return MusicAtCut(E);});
        return Shot;
    }
};
