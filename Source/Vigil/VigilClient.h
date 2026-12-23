#pragma once
#include "CoreMinimal.h"
#include "VigilActors.h"
#include "VigilAudio.h"
#include "VigilCamera.h"
#include "VigilGuest.h"
#include "VigilVictory.h"
#include "VigilEffects.h"
#include "VigilNave.h"
#include "VigilTypes.h"

struct FVigilClient
{
    TSharedPtr<struct FVigilHands> Hands;
    TSharedPtr<struct FVigilSettings> AccessProbe;
    FDelegateHandle DeviceHandle;
    FInputDeviceId ActivePad=INPUTDEVICEID_NONE;
    bool bPadActive=false;
    FVigilCamera Camera;
    FVigilFrame RenderSample;
    FVigilNave Nave;
    FVigilActors Actors;
    FVigilEffects FX;
    FVigilAudio Audio;
    TWeakObjectPtr<AActor> Scene;
    FVigilFrame B;
    FVigilGuest Guest;
    FVigilVictory Victory;
    TArray<FVigilEvent> Pending;
    int32 MissedEvents=0;
    float InputClock=0, IntentAge=0;
    int32 Edges=0, Seq=0, RosterIndex=INDEX_NONE;
    int32 PadPresses=0, HandsPresses=0;
    // Physical trigger levels survive menu changes. A held trigger must cross
    // neutral before it can act on a new page or with a new assignment.
    struct FTrigger
    {
        bool Digital=false, Analog=false;
        uint8 Sources=0;
        bool Update(bool Axis, float Value, float Threshold, bool& Down, bool& Duplicate);
    };
    FTrigger LeftTrigger, RightTrigger;
    struct FAccess
    {
        int32 Keys=0, Pad=0, UseTarget=0, FaceTarget=0, ChargeSequence=0, ChargeExpiry=0;
        bool Active=false, ModifierSeen=false, FaceUse=false, GuardEdge=false;
        bool ChargeEdge=false, Charging=false, SawCharge=false, SentHeavy=false;
        bool UseEdge=false, Cancel=false, Flicked=false;
    } Access;
    TWeakObjectPtr<class APawn> ControlPawn;
    int32 ControlId=0, CancelSequence=0;
    void ResetAccess();
    float LastMoveAxis=0.f;
    float DawnSeconds=-1.f;
    bool DawnCaptured=false;
    bool CreatingFighter=false, Guard=false, Sprint=false, Menu=true, SetInput=false, Active=false, Loaded=false;
    bool Auto=false, BossOnly=false, Checking=false, IsTest=false, Paid=false, bFreezeControls=false;
    float Seconds=0, AutoExit=0, AutoStart=0, NextLog=0, TimingStart=0;
    int32 FirstWatch=1, Seed=1, Frames=0, Quality=2, ControlAt=-1, SecondsOfIdle=0, NumRemote=0;
    int32 AutoRing=1, LeaveWatch=0, SnapshotCount=0, Contacts=0, Kills=0, Captures=0, PartySize=1, StartAt=0;
    double LastNotice=0, LastFrame=0;
    TArray<float> FrameTimes;
    TArray<float> ShotTimes;
    FString Label,Report,Notice,LastSave,Demo;
    FName OverrideHero,LastPhase,LastPage,TestState,TestDifficulty,TestCamera,Drill;
    bool bRemote=false, bAutostarted=false, Crowd=false, Closing=false;
};
