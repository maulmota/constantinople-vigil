#pragma once

#include "VigilRooms.h"
#include "VigilTypes.h"

class AVigilMode;
class AVigilController;
struct FVigilSim;

// A room is only a transport. All calculations, including rewards, use the
// same host-side simulation and validation as the direct-address game.
struct FVigilCompany
{
    FVigilRooms Link;
    struct FPlayer
    {
        int32 Id=0;
        FVigilInput Input;
        float Age=1;
        bool Suspended=false;
    };
    FPlayer Players[4];
    float TestDropAt=0;
    bool bJoining=false;
    bool bHostLost=false;
    bool bAwaitingView=false;
    bool bAwaitingWelcome=false;
    bool bRequestSent=false;
    double LastRequest=0;
    void Tick(AVigilMode& M,AVigilController& Local);
    void Step(FVigilSim& Sim);
    void Broadcast(const TArray<uint8>& Frame);
    void SendIntent(FVigilInput Input);
    bool Decide(const FVigilFrame& View,FName Command,FName Value);
private:
    void Greeting(AVigilController& Local);
    void Welcome(int32 Seat,int32 Id);
    void GuestPacket(AVigilMode& M,int32 Seat,TArray<uint8>& Bytes);
    void HostPacket(AVigilController& Local,TArray<uint8>& Bytes);
};
