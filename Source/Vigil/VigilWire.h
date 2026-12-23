#pragma once

#include "VigilTypes.h"

namespace VigilWire
{
    // Each packet stands alone. Failed writes clear Bytes. Failed reads leave
    // the caller's objects untouched. Only ReadBuild accepts client data.
    bool Encode(const FVigilFrame& Frame, TArray<uint8>& Bytes);
    bool Decode(const TArray<uint8>& Bytes, FVigilFrame& Frame);
    // Direct-IP snapshots repeat a few ticks. Queue only events newer than
    // the last accepted ordinal. Different hits can share a tick and a target.
    int32 QueueEvents(const FVigilFrame& Incoming, const FVigilFrame* Previous, TArray<FVigilEvent>& Pending);
    // Room history is sent on reconnect only. Direct packets carry a shorter overlap.
    void TrimHistory(TArray<FVigilEvent>& Recent, int32 Tick, bool Room=false);
    bool PackBuild(const FVigilBuild& Build, const FString& Name, TArray<uint8>& Bytes);
    bool ReadBuild(const TArray<uint8>& Bytes, FVigilBuild& Build, FString& Name);

    // Sample between two accepted snapshots. Queue their Events separately
    // and consume those once at render time. Out.Events is always empty.
    void Interpolate(const FVigilFrame& A, const FVigilFrame& B, float Alpha, FVigilFrame& Out);
    bool SelfTest(FString& Error);
}
