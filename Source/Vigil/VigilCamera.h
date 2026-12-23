#pragma once
#include "VigilTypes.h"

struct FVigilHaptics
{
    float Strong=0, Weak=0, Duration=0;
};

struct FVigilCamera
{
    float Yaw=UE_PI, Pitch=.16f, HorizontalFov=86.76f;
    int32 Lock=0, Followed=0;
    int32 LastRecoil=INDEX_NONE, LastSlam=INDEX_NONE;
    bool Started=false, SplitSeen=false, Inspect=false, AutoRelock=false;
    float ScreenAspect=16.f/9.f;
    float Face=0,Chariot=0,Overtake=0,Tall=0,Mirror=0,ProjectionShift=0;
    float EyeX=0,EyeZ=0,Orbit=0,Shoulder=1;
    FName PortraitHero;
    FVector PortraitAnchor=FVector::ZeroVector;
    float X=0,Y=1.5f,Z=16,Distance=3.7f,Side=.5f,Squeeze=0,Crowd=0,Sight=0;
    FVector3f Kick=FVector3f::ZeroVector,Impulse=FVector3f::ZeroVector;
    float Roll=0,Spin=0,Punch=0;
    double Clock=0;
    float Bearing(const FVigilFrame& Frame,int32 ShooterId) const;
    float MovementYaw(const FVigilFrame& Frame,int32 FighterId) const;
    void ToggleLock(const FVigilFrame& Frame);
    void StepLock(const FVigilFrame& Frame,int32 Direction);
    void FramePortrait(FVigilFrame& Frame,const FVector& Eyes,float Aspect,float Dt);
    void Update(FVigilFrame& F,float Dt,float Aspect,bool ReducedMotion,FName Page);
    FVigilHaptics Impact(const FVigilEvent& Event,const FVigilFrame& F);
};
