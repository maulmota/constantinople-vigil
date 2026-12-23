#include "VigilRooms.h"

#include "HAL/PlatformTime.h"
#include "IWebSocket.h"
#include "Modules/ModuleManager.h"
#include "WebSocketsModule.h"

namespace
{
    // One ordered binary stream. UE's libwebsockets backend delivers text and
    // binary on separate queues, so mixing them can reorder joins and packets.
    constexpr uint8 Host = 0x80, Join = 0x81, Rejoin = 0x82, Welcome = 0x83, Joined = 0x84;
    constexpr uint8 Suspended = 0x85, Resumed = 0x86, Departed = 0x87, Heartbeat = 0x88;
    constexpr uint8 Version = 1;
    constexpr int32 LeaveCode = 4100, DropCode = 4101;
    constexpr double ResumeSeconds = 30.0; // Match the seat lease in Tools/Rooms/server.cjs.
    constexpr int32 HostLimit = 52 * 1024, GuestLimit = 256;
    constexpr int32 QueueBytes = 2 * 1024 * 1024, QueueEvents = 512;

    bool ValidGamePacket(bool FromHost, uint8 Kind, int32 Size)
    {
        if (Size < 2) return false;
        return FromHost ? (Kind >= 4 && Kind <= 6 && Size <= HostLimit)
                        : (Kind >= 1 && Kind <= 3 && Size <= GuestLimit);
    }

    bool Letter(TCHAR Ch)
    {
        return (Ch >= 'A' && Ch <= 'Z') || (Ch >= 'a' && Ch <= 'z');
    }

    bool ValidEndpoint(FString& URL, bool& Loopback)
    {
        const bool Secure = URL.StartsWith(TEXT("wss://"), ESearchCase::CaseSensitive);
        if (URL.Len() > 512 || (!Secure && !URL.StartsWith(TEXT("ws://"), ESearchCase::CaseSensitive))) return false;
        FString Authority = URL.Mid(Secure ? 6 : 5), Path;
        int32 Offset;
        if (Authority.FindChar('/', Offset))
        {
            Path = Authority.Mid(Offset);
            Authority.LeftInline(Offset);
        }
        for (TCHAR Ch : Path)
        {
            if (!Letter(Ch) && !(Ch >= '0' && Ch <= '9') && Ch != '/' && Ch != '.' &&
                Ch != '-' && Ch != '_' && Ch != '~') return false;
        }

        FString Name = Authority;
        if (Authority.FindChar(':', Offset))
        {
            const FString Port = Authority.Mid(Offset + 1);
            if (Port.IsEmpty() || Port.Len() > 5) return false;
            for (TCHAR Ch : Port) if (Ch < '0' || Ch > '9') return false;
            const int32 Number = FCString::Atoi(*Port);
            if (Number == 0 || Number > 65535) return false;
            Name = Authority.Left(Offset);
        }
        if (Name.IsEmpty() || Name.Len() > 253) return false;
        for (TCHAR Ch : Name)
        {
            if (!Letter(Ch) && !(Ch >= '0' && Ch <= '9') && Ch != '-' && Ch != '.') return false;
        }
        Loopback = Name == TEXT("127.0.0.1") || Name.Equals(TEXT("localhost"), ESearchCase::IgnoreCase);
        if (!Secure && Loopback)
        {
            URL = TEXT("ws://127.0.0.1") + Authority.Mid(Name.Len()) + Path;
        }
        return Secure || Loopback;
    }

    const TCHAR* TerminalReason(int32 Status)
    {
        switch (Status)
        {
        case 4001: return TEXT("Room not found. Check the five-letter code.");
        case 4002: return TEXT("That room is full.");
        case 4003: return TEXT("The host is reconnecting. Try again shortly.");
        case 4004: return TEXT("The room closed because the host left or could not reconnect.");
        case 4006: return TEXT("Room packet rate exceeded.");
        case 4007: return TEXT("The room service is full.");
        case 4009: return TEXT("Your room seat expired.");
        case 4005:
        case 1002:
        case 1003:
        case 1008:
        case 1009: return TEXT("The room service rejected a packet.");
        default: return nullptr;
        }
    }

    // UE 5.9 dispatches these delegates on the game thread. Each connection
    // gets a fresh weak delegate target, so late callbacks cannot reach a retry
    // or a destroyed FVigilRooms. Only Tick changes game-visible state.
    struct FRoomInbox
    {
        bool Connected = false, Closed = false, Invalid = false;
        int32 Status = 0, Received = 0;
        TArray<uint8> Partial;
        TArray<TArray<uint8>> Messages;

        void OnConnect() { Connected = true; }
        void OnError(const FString&) { Closed = true; }
        void OnClose(int32 Code, const FString&, bool) { Closed = true; Status = Code; }
        void OnText(const FString&) { Invalid = true; }
        void OnBinary(const void* Data, SIZE_T Size, bool Last)
        {
            if (Invalid || Closed) return;
            if (Size > SIZE_T(HostLimit + 1 - Partial.Num()) || Size > SIZE_T(QueueBytes - Received) ||
                Messages.Num() >= QueueEvents)
            {
                Invalid = true;
                return;
            }
            if (Size) Partial.Append(static_cast<const uint8*>(Data), int32(Size));
            Received += int32(Size);
            if (Last) Messages.Add(MoveTemp(Partial));
        }
    };
}

struct FVigilRooms::FImpl
{
    TSharedPtr<IWebSocket> Socket;
    TSharedPtr<FRoomInbox> Inbox;
    TArray<FVigilRoomEvent> Events;
    TArray<uint8> Token;
    FString Endpoint, Room;
    bool Open = false, Ready = false, Hosting = false, Loopback = false, SentHello = false;
    int32 Seat = INDEX_NONE, Queued = 0;
    uint8 Live = 0;
    uint16 Serial[4] = {};
    double AttemptUntil = 0, RetryUntil = 0, RetryAt = 0, Delay = 0.35;
    double LastReceive = 0, NextBeat = 0;

    void Connect(double Now)
    {
        AttemptUntil = Token.IsEmpty() ? Now + 8.0 : FMath::Min(Now + 4.0, RetryUntil);
        SentHello = false;
        Socket = FWebSocketsModule::Get().CreateWebSocket(Endpoint);
        Socket->SetTextMessageMemoryLimit(256);
        Inbox = MakeShared<FRoomInbox>();
        Socket->OnConnected().AddSP(Inbox.ToSharedRef(), &FRoomInbox::OnConnect);
        Socket->OnConnectionError().AddSP(Inbox.ToSharedRef(), &FRoomInbox::OnError);
        Socket->OnClosed().AddSP(Inbox.ToSharedRef(), &FRoomInbox::OnClose);
        Socket->OnMessage().AddSP(Inbox.ToSharedRef(), &FRoomInbox::OnText);
        Socket->OnBinaryMessage().AddSP(Inbox.ToSharedRef(), &FRoomInbox::OnBinary);
        Socket->Connect();
    }

    void Disconnect(int32 Status)
    {
        const bool CloseSocket = Socket && Inbox && !Inbox->Closed;
        Inbox.Reset();
        if (CloseSocket && FModuleManager::Get().IsModuleLoaded(TEXT("WebSockets"))) Socket->Close(Status);
        Socket.Reset();
        Ready = false;
    }

    void End(const TCHAR* Reason)
    {
        Disconnect(LeaveCode);
        Open = false;
        Token.Empty();
        Room.Empty();
        Seat = INDEX_NONE;
        Events.Add({EVigilRoomEvent::Ended, INDEX_NONE, {}, FString(Reason)});
    }

    void Emit(EVigilRoomEvent Type, int32 Who)
    {
        Events.Add({Type, Who, {}, {}});
    }

    void Lost(double Now)
    {
        const int32 Status = Inbox->Status;
        if (Status == 4001 && !Token.IsEmpty()) return End(TEXT("The room is no longer available."));
        if (const TCHAR* Reason = TerminalReason(Status)) return End(Reason);
        if (Token.IsEmpty()) return End(TEXT("Could not connect to the room service."));
        if (Ready)
        {
            Emit(EVigilRoomEvent::Suspend, Seat);
            RetryUntil = Now + ResumeSeconds;
        }
        Disconnect(DropCode);
        // One deadline per outage. Shorten the final pauses so a two-second
        // backoff cannot consume the last useful part of the seat lease.
        const double DelayLimit = FMath::Max(0.35, (RetryUntil - Now) * 0.5);
        RetryAt = FMath::Min(RetryUntil, Now + FMath::Min(Delay, DelayLimit));
        Delay = FMath::Min(2.0, Delay * 1.6);
    }

    void Hello()
    {
        TArray<uint8> Bytes;
        Bytes.Add(!Token.IsEmpty() ? Rejoin : (Hosting ? Host : Join));
        Bytes.Add(Version);
        for (TCHAR Ch : Room) Bytes.Add(uint8(Ch));
        if (!Token.IsEmpty())
        {
            Bytes.Add(uint8(Seat));
            Bytes.Append(Token);
        }
        Socket->Send(Bytes.GetData(), Bytes.Num(), true);
        SentHello = true;
    }

    bool Accept(const TArray<uint8>& Data, double Now)
    {
        if (!SentHello || Data.Num() != 39 || Data[0] != Welcome || Data[1] != Version) return false;
        FString ReceivedCode;
        for (int32 I = 2; I < 7; ++I)
        {
            if (Data[I] < 'A' || Data[I] > 'Z') return false;
            ReceivedCode.AppendChar(TCHAR(Data[I]));
        }
        const bool Returning = !Token.IsEmpty();
        const int32 Id = Data[7];
        const uint8 Mask = Data[32];
        if (Id > 3 || Hosting != (Id == 0) || (!Room.IsEmpty() && Room != ReceivedCode) ||
            (Returning && (Seat != Id || FMemory::Memcmp(Token.GetData(), Data.GetData() + 8, 24))) ||
            (Hosting ? (Mask > 15 || !(Mask & 1)) : Mask > 1)) return false;

        uint16 Current[4] = {};
        for (int32 I = 1; I <= 3; ++I)
        {
            Current[I] = uint16((Data[31 + 2 * I] << 8) | Data[32 + 2 * I]);
            if ((!Hosting && Current[I]) || (!Current[I] && (Mask & (1 << I)))) return false;
        }
        Room = MoveTemp(ReceivedCode);
        Seat = Id;
        if (!Returning) Token.Append(Data.GetData() + 8, 24);
        Ready = true;
        RetryUntil = 0;
        Delay = 0.35;
        NextBeat = Now + 3.0;
        Emit(Returning ? EVigilRoomEvent::Resume : EVigilRoomEvent::Ready, Seat);

        if (Hosting)
        {
            for (int32 I = 1; I <= 3; ++I)
            {
                const int32 Bit = 1 << I;
                if (Serial[I] != Current[I])
                {
                    if (Serial[I]) Emit(EVigilRoomEvent::Left, I);
                    Serial[I] = Current[I];
                    if (Serial[I])
                    {
                        Emit(EVigilRoomEvent::Join, I);
                        if (!(Mask & Bit)) Emit(EVigilRoomEvent::Suspend, I);
                    }
                }
                else if ((Live ^ Mask) & Bit)
                {
                    Emit((Mask & Bit) ? EVigilRoomEvent::Resume : EVigilRoomEvent::Suspend, I);
                }
            }
        }
        else if ((Returning ? Live : 1) != Mask)
        {
            Emit(Mask ? EVigilRoomEvent::Resume : EVigilRoomEvent::Suspend, 0);
        }
        Live = Mask;
        return true;
    }

    bool Receive(const TArray<uint8>& Data, double Now)
    {
        if (Data.IsEmpty() || Events.Num() >= QueueEvents) return false;
        LastReceive = Now;
        if (!Ready) return Accept(Data, Now);
        const int32 Op = Data[0];
        if (Op == Heartbeat) return Data.Num() == 1;
        if (Op <= 3)
        {
            if (!(Live & (1 << Op)) || Hosting == (Op == 0) || Data.Num() < 3 ||
                !ValidGamePacket(!Hosting, Data[1], Data.Num() - 1)) return false;
            Queued += Data.Num() - 1;
            if (Queued > QueueBytes) return false;
            Emit(EVigilRoomEvent::Packet, Op);
            Events.Last().Bytes.Append(Data.GetData() + 1, Data.Num() - 1);
            return true;
        }

        if (Data.Num() != (Op == Joined ? 4 : 2)) return false;
        const int32 Who = Data[1];
        if (Who > 3 || Hosting == (Who == 0)) return false;
        const uint8 Bit = uint8(1 << Who);
        if (Op == Joined && Hosting && !Serial[Who])
        {
            Serial[Who] = uint16((Data[2] << 8) | Data[3]);
            if (!Serial[Who]) return false;
            Live |= Bit;
            Emit(EVigilRoomEvent::Join, Who);
        }
        else if (Op == Departed && Hosting && Serial[Who])
        {
            Serial[Who] = 0;
            Live &= ~Bit;
            Emit(EVigilRoomEvent::Left, Who);
        }
        else if (Op == Suspended && (Live & Bit))
        {
            Live &= ~Bit;
            Emit(EVigilRoomEvent::Suspend, Who);
        }
        else if (Op == Resumed && !(Live & Bit) && (!Hosting || Serial[Who]))
        {
            Live |= Bit;
            Emit(EVigilRoomEvent::Resume, Who);
        }
        else return false;
        return true;
    }

    void Update(double Now)
    {
        if (!Open) return;
        if (RetryUntil && Now >= RetryUntil) return End(TEXT("Unable to rejoin the room within 30 seconds."));
        if (!Socket)
        {
            if (Now >= RetryAt) Connect(Now);
            return;
        }
        if (Inbox->Invalid) return End(TEXT("Invalid or excessive room traffic."));
        if (Inbox->Connected && !SentHello && !Inbox->Closed) Hello();
        for (const TArray<uint8>& Data : Inbox->Messages)
        {
            if (!Receive(Data, Now)) return End(TEXT("Unexpected room data."));
        }
        Inbox->Messages.Reset();
        Inbox->Received = Inbox->Partial.Num();
        if (Inbox->Closed || (!Ready && Now >= AttemptUntil) || (Ready && Now - LastReceive >= 12.0))
        {
            return Lost(Now);
        }
        if (Ready && Now >= NextBeat)
        {
            Socket->Send(&Heartbeat, 1, true);
            NextBeat = Now + 3.0;
        }
    }
};

FVigilRooms::FVigilRooms() : Impl(MakeUnique<FImpl>()) {}
FVigilRooms::~FVigilRooms() { Close(); }

bool FVigilRooms::Open(const FString& URL, const FString& Invite)
{
    Close();
    Impl->Endpoint = URL;
    Impl->Room = Invite.TrimStartAndEnd();
    Impl->Hosting = Invite.IsEmpty();
    if (!ValidEndpoint(Impl->Endpoint, Impl->Loopback))
    {
        Impl->End(TEXT("Use a WSS room endpoint or a local loopback WS address."));
        return false;
    }
    bool ValidInvite = Impl->Room.Len() == 5;
    for (TCHAR Ch : Impl->Room) ValidInvite &= Letter(Ch);
    if (!Impl->Hosting && !ValidInvite)
    {
        Impl->End(TEXT("Enter a five-letter room code."));
        return false;
    }
    Impl->Room.ToUpperInline();
    Impl->Open = true;
    Impl->Connect(FPlatformTime::Seconds());
    return true;
}

void FVigilRooms::Close()
{
    Impl->Disconnect(LeaveCode);
    *Impl = FImpl{};
}

void FVigilRooms::Tick() { Impl->Update(FPlatformTime::Seconds()); }
bool FVigilRooms::IsOpen() const { return Impl->Open; }
bool FVigilRooms::IsReady() const { return Impl->Ready && !Impl->Inbox->Closed; }
bool FVigilRooms::IsHost() const { return Impl->Open && Impl->Hosting; }
int32 FVigilRooms::LocalSeat() const { return Impl->Seat; }
FString FVigilRooms::Code() const { return Impl->Room; }

TArray<FVigilRoomEvent> FVigilRooms::Drain()
{
    Impl->Queued = 0;
    return MoveTemp(Impl->Events);
}

void FVigilRooms::Drain(TArray<FVigilRoomEvent>& Out) { Out.Append(Drain()); }

bool FVigilRooms::Send(int32 To, const TArray<uint8>& Bytes)
{
    if (!IsReady() || Bytes.IsEmpty() || !ValidGamePacket(IsHost(), Bytes[0], Bytes.Num())) return false;
    if (IsHost() ? (To != 255 && (To < 1 || To > 3)) : To != 0) return false;
    if (To != 255 && !(Impl->Live & (1 << To))) return false;
    TArray<uint8> Data;
    Data.Reserve(Bytes.Num() + 1);
    Data.Add(uint8(To));
    Data.Append(Bytes);
    Impl->Socket->Send(Data.GetData(), Data.Num(), true);
    return true;
}

bool FVigilRooms::TestDrop()
{
    if (!IsReady() || IsHost() || !Impl->Loopback) return false;
    Impl->Lost(FPlatformTime::Seconds());
    return true;
}
