#include "VigilCompany.h"
#include "VigilClient.h"
#include "VigilController.h"
#include "VigilMode.h"
#include "VigilWire.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogVigilRoom,Log,All);

namespace
{
    enum EPayload : uint8 { Build=1, Intent=2, Decision=3, FramePacket=4, WelcomePacket=5, Rejected=6 };
    enum EDecision : uint8 { Ready=1, Boon, Ring, Oath, Purse };
    // Numeric indices address only choices actually offered to this player.
    bool Choose(FVigilSim& Sim,int32 Id,uint8 Key,uint8 Value)
    {
        const auto* P=Sim.Find(Id);
        if (!P) return false;
        switch (Key)
        {
        case Ready: return Value<=1 && Sim.Choose(Id,TEXT("ready"),Value?FName(TEXT("1")):FName(TEXT("0")));
        case Boon: return P->Offers.IsValidIndex(Value) && Sim.Choose(Id,TEXT("boon"),P->Offers[Value]);
        case Ring: return Sim.Choose(Id,TEXT("ring"));
        case Oath: return Sim.OathOffers.IsValidIndex(Value) && Sim.Choose(Id,TEXT("oath"),Sim.OathOffers[Value]);
        case Purse:
            if (Value==255) return Sim.Choose(Id,TEXT("purse"));
            return P->Drops.IsValidIndex(Value) && Sim.Choose(Id,TEXT("purse"),P->Drops[Value]);
        default: return false;
        }
    }
    void Neutralize(FVigilInput& I)
    {
        I.Mx=I.Mz=0;
        I.Buttons=(I.Buttons&(VigilButton::HeavyHold|VigilButton::CancelCharge)) ? VigilButton::CancelCharge : 0;
    }

    void Pack(FArchive& Data,FVigilInput& I)
    {
        Data << I.Seq << I.Mx << I.Mz << I.Aim << I.Buttons << I.LockId;
    }
}

void FVigilCompany::SendIntent(FVigilInput I)
{
    if (!Link.IsReady() || bHostLost || bAwaitingView) return;
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes,true);
    uint8 Kind=Intent;
    Writer << Kind;
    Pack(Writer,I);
    Link.Send(0,Bytes);
}

bool FVigilCompany::Decide(const FVigilFrame& View,FName Command,FName Value)
{
    if (!Link.IsReady() || bHostLost || bAwaitingView) return false;
    const auto* P=View.Local();
    if (!P) return false;
    uint8 Action=0;
    int32 Index=0;
    if (Command==TEXT("ready")) { Action=Ready; Index=(Value==TEXT("1") || Value==TEXT("true")); }
    if (Command==TEXT("ring")) Action=Ring;
    if (Command==TEXT("boon")) { Action=Boon; Index=P->Offers.IndexOfByKey(Value); }
    if (Command==TEXT("oath")) { Action=Oath; Index=View.OathOffers.IndexOfByKey(Value); }
    if (Command==TEXT("purse")) { Action=Purse; Index=Value.IsNone()?255:P->Drops.IndexOfByKey(Value); }
    if (!Action || Index<0 || Index>255) return false;
    return Link.Send(0,{Decision,Action,uint8(Index)});
}

void FVigilCompany::Greeting(AVigilController& Local)
{
    if (!Link.IsReady() || bHostLost) return;
    TArray<uint8> Bytes;
    if (!VigilWire::PackBuild(Local.Profile.ComputeStats(),Local.Profile.Current().Name,Bytes))
    {
        Local.ClientReason_Implementation(TEXT("Could not prepare this fighter for co-op."));
        return;
    }
    Bytes.Insert(uint8(Build),0);
    // A broadcast can race the seat's resume when the relay attaches a
    // socket before the host processes the notification. Wait for the host
    // to confirm the seat before advancing the guest's event sequence.
    bAwaitingWelcome=true;
    bAwaitingView=true;
    bRequestSent=Link.Send(0,Bytes);
    LastRequest=FPlatformTime::Seconds();
}

void FVigilCompany::Welcome(int32 Seat,int32 Id)
{
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes,true);
    uint8 Kind=WelcomePacket;
    Writer << Kind << Id;
    Link.Send(Seat,Bytes);
}

void FVigilCompany::Broadcast(const TArray<uint8>& Frame)
{
    if (!Link.IsReady() || !Link.IsHost() || Frame.IsEmpty()) return;
    if (!Players[1].Id && !Players[2].Id && !Players[3].Id) return;
    TArray<uint8> Bytes;
    Bytes.Reserve(Frame.Num()+1); Bytes.Add(FramePacket); Bytes.Append(Frame);
    Link.Send(255,Bytes);
}

void FVigilCompany::GuestPacket(AVigilMode& M,int32 Seat,TArray<uint8>& Bytes)
{
    if (Seat<1 || Seat>3 || Bytes.Num()<2 || Bytes.Num()>256) return;
    auto& Player=Players[Seat];
    if (Player.Suspended) return;
    if (Bytes[0]==Build)
    {
        // Resuming the same seat cannot reset a body, loadout, rewards or position.
        const bool Returning=Player.Id!=0;
        if (!Returning)
        {
            FVigilBuild Kit;
            FString Name;
            Bytes.RemoveAt(0,1,EAllowShrinking::No);
            if (!VigilWire::ReadBuild(Bytes,Kit,Name)) { Link.Send(Seat,{Rejected,1}); return; }
            if (M.Sim.Original && !Vigil::FirstHero(Kit.Hero)) { Link.Send(Seat,{Rejected,4}); return; }
            if (!M.CanEnter()) { Link.Send(Seat,{Rejected,2}); return; }
            int32 Occupied=0;
            for (const auto& B:M.Sim.Bodies) Occupied+=B.IsHero();
            if (Occupied>=4) { Link.Send(Seat,{Rejected,3}); return; }
            Player.Id=M.Sim.AddHero(Kit,Name).Id;
            UE_LOG(LogVigilRoom,Display,TEXT("VIGIL_JOIN id=%d hero=%s party=%d"),Player.Id,*Kit.Hero.ToString(),M.Sim.Party());
        }
        Welcome(Seat,Player.Id);
        M.Broadcast(true,Returning);
        return;
    }
    if (!Player.Id) return;
    if (Bytes[0]==Intent && Bytes.Num()==25 && M.Sim.Fighting())
    {
        FMemoryReader Reader(Bytes,true);
        Reader.Seek(1);
        FVigilInput I;
        Pack(Reader,I);
        if (Reader.IsError() || I.Seq<=Player.Input.Seq || I.Buttons<0 || !FMath::IsFinite(I.Mx) || !FMath::IsFinite(I.Mz) ||
            !FMath::IsFinite(I.Aim) || FMath::Abs(I.Aim)>100.f) return;
        I.Mx=FMath::Clamp(I.Mx,-1.f,1.f);
        I.Mz=FMath::Clamp(I.Mz,-1.f,1.f);
        // Movement may arrive several times between combat ticks. A release
        // after cancellation must never turn into a fresh attack or use.
        I.Buttons|=Player.Input.Buttons&VigilButton::Presses;
        if (!(I.Buttons&VigilButton::Interact)) I.Buttons&=~VigilButton::InteractTargetMask;
        if (I.Buttons&VigilButton::CancelCharge)
            I.Buttons&=VigilButton::CancelCharge|VigilButton::Guard|VigilButton::Sprint|VigilButton::Dodge;
        I.LockId=FMath::Max(I.LockId,0);
        Player.Input=I; Player.Age=0;
    }
    if (Bytes[0]==Decision && Bytes.Num()==3 && Choose(M.Sim,Player.Id,Bytes[1],Bytes[2])) M.Broadcast(true);
}

void FVigilCompany::HostPacket(AVigilController& Local,TArray<uint8>& Bytes)
{
    if (Bytes.Num()<2 || !Local.Client) return;
    if (Bytes[0]==WelcomePacket && Bytes.Num()==5)
    {
        int32 Id=0;
        FMemoryReader Reader(Bytes,true);
        Reader.Seek(1); Reader << Id;
        if (Reader.IsError() || Id<1 || (Local.FighterId && Local.FighterId!=Id)) return;
        Local.FighterId=Id;
        bAwaitingWelcome=false;
        Local.Client->Guest.Reset();
        Local.Client->ControlAt=-1;
        UE_LOG(LogVigilRoom,Display,TEXT("VIGIL_ROOM_SEAT id=%d"),Id);
    }
    else if (Bytes[0]==FramePacket && Local.FighterId && !bAwaitingWelcome)
    {
        Bytes.RemoveAt(0,1,EAllowShrinking::No);
        const int32 Count=Local.Client->SnapshotCount;
        Local.AcceptView(Bytes,Local.FighterId);
        if (Local.Client->SnapshotCount>Count) bAwaitingView=false;
    }
    else if (Bytes[0]==Rejected)
    {
        Local.ClientReason_Implementation(Bytes[1]==1?TEXT("Please select another fighter and reconnect."):
            Bytes[1]==2?TEXT("The Watch has started. Join when the lamps are lit between Watches."):
            Bytes[1]==4?TEXT("This room plays the original night. Select Martim, Eudokia or Thekla."):TEXT("All four places are taken."));
    }
}

void FVigilCompany::Step(FVigilSim& Sim)
{
    if (!Link.IsHost() || !Sim.Fighting()) return;
    for (int32 Seat=1;Seat<=3;++Seat)
    {
        auto& Player=Players[Seat];
        if (!Player.Id) continue;
        // A reserved seat keeps its actor through a relay reconnect. A lost
        // name must stay available to the teammates who can still carry it.
        if (FVigilBody* Hero=Sim.Find(Player.Id); Hero && Hero->IsHero()) Hero->bSuspended=Player.Suspended;
        Player.Age+=Vigil::Dt;
        if (Player.Age>.32f || Player.Suspended)
        {
            Neutralize(Player.Input);
        }
        Sim.Input(Player.Id,Player.Input);
        Player.Input.Buttons&=~VigilButton::Presses;
    }
}

void FVigilCompany::Tick(AVigilMode& M,AVigilController& Local)
{
    if (!Local.Client) return;
    Link.Tick();
    for (auto& E:Link.Drain())
    {
        const bool Peer=E.Seat>0 && E.Seat<4;
        switch (E.Type)
        {
        case EVigilRoomEvent::Ready:
            if (bJoining) Greeting(Local);
            else
            {
                M.Sim.Address=Link.Code();
                if (Local.Client->IsTest) UE_LOG(LogVigilRoom,Display,TEXT("VIGIL_ROOM_OPEN code=%s"),*M.Sim.Address);
                M.Broadcast(true);
            }
            break;
        case EVigilRoomEvent::Packet:
            if (!bJoining) GuestPacket(M,E.Seat,E.Bytes);
            else if (!E.Seat) HostPacket(Local,E.Bytes);
            break;
        case EVigilRoomEvent::Suspend:
            if (!bJoining && Peer)
            {
                Players[E.Seat].Suspended=true;
                Neutralize(Players[E.Seat].Input);
            }
            if (bJoining && !E.Seat) bHostLost=true;
            if (E.Seat==Link.LocalSeat() || (bJoining && !E.Seat)) Local.Client->ResetAccess();
            Local.Warn(E.Seat==Link.LocalSeat()?TEXT("Connection lost. Rejoining the company…"):TEXT("A fighter is reconnecting…"));
            UE_LOG(LogVigilRoom,Display,TEXT("VIGIL_ROOM_SUSPEND seat=%d"),E.Seat);
            break;
        case EVigilRoomEvent::Resume:
            if (!bJoining && Peer)
            {
                auto& Player=Players[E.Seat];
                Player.Suspended=false;
                if (Player.Id) Welcome(E.Seat,Player.Id);
            }
            if (bJoining && !E.Seat) bHostLost=false;
            if (bJoining && (!E.Seat || E.Seat==Link.LocalSeat()))
            {
                Local.Client->ResetAccess();
                Greeting(Local);
            }
            else if (!bJoining) M.Broadcast(true,true);
            Local.Warn(TEXT("The company is connected again."));
            UE_LOG(LogVigilRoom,Display,TEXT("VIGIL_ROOM_RESUME seat=%d"),E.Seat);
            break;
        case EVigilRoomEvent::Left:
            if (!bJoining && Peer)
            {
                const int32 Id=Players[E.Seat].Id;
                Players[E.Seat]=FPlayer();
                if (Id)
                {
                    M.Sim.RemoveHero(Id);
                    UE_LOG(LogVigilRoom,Display,TEXT("VIGIL_LEAVE id=%d party=%d"),Id,M.Sim.Party());
                    M.Broadcast(true);
                }
            }
            break;
        case EVigilRoomEvent::Ended:
            if (Local.Client->Paid && Local.Frame().Phase==TEXT("over"))
            {
                Local.Warn(TEXT("The host has closed this room."));
                return;
            }
            Local.RoomEnded();
            Local.ClientReason_Implementation(E.Message.IsEmpty()?TEXT("The room closed."):E.Message);
            return;
        default: break;
        }
    }
    if (bJoining && bAwaitingView && Link.IsReady() && !bHostLost && FPlatformTime::Seconds()-LastRequest>2)
        Greeting(Local);
    if (bJoining && TestDropAt>0 && Local.FighterId && Local.Client->Seconds>=TestDropAt && Link.IsReady())
    {
        TestDropAt=0; Link.TestDrop();
    }
}
