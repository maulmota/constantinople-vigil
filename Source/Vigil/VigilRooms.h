#pragma once

#include "CoreMinimal.h"

enum class EVigilRoomEvent : uint8
{
    Ready, Join, Suspend, Resume, Left, Packet, Ended
};

struct FVigilRoomEvent
{
    EVigilRoomEvent Type = EVigilRoomEvent::Ended;
    int32 Seat = INDEX_NONE; // Local for Ready, affected seat for changes, sender for Packet.
    TArray<uint8> Bytes;     // Includes the game kind byte.
    FString Message;         // Safe to display on Ended.
};

// Game thread only. Inert until Open. Tick and drain in order every frame.
class FVigilRooms final
{
public:
    FVigilRooms();
    ~FVigilRooms();
    FVigilRooms(const FVigilRooms&) = delete;
    FVigilRooms& operator=(const FVigilRooms&) = delete;

    // Empty Invite hosts. A rejected Open returns false and queues Ended.
    bool Open(const FString& URL, const FString& Invite = FString());
    void Close(); // Explicit leave, clears the queue and prevents retries.
    void Tick();
    TArray<FVigilRoomEvent> Drain();
    void Drain(TArray<FVigilRoomEvent>& Out);

    bool IsOpen() const;  // Includes connecting and automatic reconnection.
    bool IsReady() const; // Handshake complete, local seat connected.
    bool IsHost() const;
    int32 LocalSeat() const; // INDEX_NONE until Ready. Host 0, guests 1..3.
    FString Code() const;

    // Guests send to 0. Host sends to 1..3 or 255 for all connected guests.
    bool Send(int32 To, const TArray<uint8>& Bytes);

    // Loopback guest only. Simulates a transport loss and exercises normal resume.
    bool TestDrop();

private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};
