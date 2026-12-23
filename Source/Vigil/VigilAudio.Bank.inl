// Portable parts of the generator are shared by the engine and Tools/Audio's
// offline listening tests. Only the adapter ever touches a UObject.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>

namespace VigilSound
{
constexpr int Rate = 48000;
constexpr int MaxTakes = 1152;
constexpr int MaxCues = 320;
constexpr int MaxVoices = 72;
constexpr int MaxRequests = 112;
constexpr float TwoPi = 6.28318530718f;

inline int Frames(float Seconds) { return static_cast<int>(Seconds * Rate + .5f); }
inline float Unit(float X) { return std::clamp(X, 0.f, 1.f); }
inline float Square(float X) { return X * X; }
inline float TimeConstant(float Seconds) { return 1.f - std::exp(-1.f / (Rate * Seconds)); }

enum class EBus : uint8_t { Foot, Foley, Blow, Host, Ambient, Sting, UI, Score, Air, Music, Room, Ending, Count };
constexpr int BusCount = static_cast<int>(EBus::Count);

struct FPolicy
{
    int Limit;
    float Send, Gain, Radius, Power, Dull, Pitch, Spread;
};

// Voice budgets are independent. Feet can never evict a tell, hit or ending.
// Music and air stems have dedicated players outside the one-shot pool.
constexpr FPolicy Strips[] =
{
    { 6, .031f, 1.24f, 3.7f, 1.68f, 5.f, .037f, .092f },
    { 7, .048f, 1.04f, 4.3f, 1.60f, 6.f, .029f, .093f },
    {24, .162f, 1.00f, 9.3f, 1.32f, 15.f, .026f, .056f },
    { 7, .155f, 1.02f, 10.f, 1.22f, 16.f, .022f, .049f },
    { 5, .21f,  1.05f, 8.f, 1.26f, 14.f, .029f, .081f },
    { 4, .235f, 1.00f, 19.f, 1.f, 42.f, 0, 0 },
    { 4, 0,     1.09f, 1000.f, 1.f, 1000.f, .006f, 0 },
    {}, {},
    { 3, 0,     1.f, 1000.f, 1.f, 1000.f, 0, 0 },
    {},
    { 1, 0,     1.f, 1000.f, 1.f, 1000.f, 0, 0 }
};
static_assert(sizeof(Strips)/sizeof(*Strips) == BusCount);

struct FRow
{
    char Name[32];
    uint32_t Offset, Length, SampleRate;
    uint8_t Channels;
    EBus Bus;
    uint8_t Priority, Copies;
    float Gain, Gap;
};
static_assert(sizeof(FRow) == 56);

struct FCue
{
    int First = 0;
    int Count = 0;
};

struct FTake
{
    FRow Row{};
    const int16_t* Samples = nullptr;

    float Read(int Index, int Channel = 0) const
    {
        return Samples[Index * static_cast<int>(Row.Channels) + Channel] * (1.f / 32768.f);
    }
};

struct FBank
{
    std::array<FTake, MaxTakes> Takes{};
    std::array<FCue, MaxCues> Cues{};
    int NumTakes = 0;
    int NumCues = 0;

    // Byte storage remains owned by the render link. No copies or decoding on
    // the render thread. Validate every length before exposing a PCM pointer.
    bool Open(const uint8_t* Bytes, size_t Size)
    {
        NumTakes = NumCues = 0;
        if (!Bytes || Size < 24 || std::memcmp(Bytes, "VIGPCM01", 8) != 0) return false;
        uint32_t Header[4];
        std::memcpy(Header, Bytes + 8, sizeof(Header));
        if (!Header[0] || Header[0] > MaxTakes || Header[1] != sizeof(FRow) ||
            Header[2] != Size || Header[3] != Rate || (reinterpret_cast<uintptr_t>(Bytes) & 1)) return false;
        const size_t FirstByte = 24 + sizeof(FRow) * Header[0];
        if (FirstByte > Size) return false;
        for (uint32_t I = 0; I < Header[0]; ++I)
        {
            FTake& Take = Takes[I];
            FRow& R = Take.Row;
            std::memcpy(&R, Bytes + 24 + I * sizeof(FRow), sizeof(FRow));
            if (!R.Name[0] || R.Name[31] || R.Channels < 1 || R.Channels > 2 ||
                R.SampleRate < 12000 || R.SampleRate > Rate || Rate % R.SampleRate ||
                R.Length < 4 || R.Length > 90u * Rate || R.Offset < FirstByte || (R.Offset & 1) ||
                R.Offset + uint64_t(R.Length) * R.Channels * sizeof(int16_t) > Size ||
                !(R.Gain > 0 && R.Gain < 32) || !(R.Gap >= 0 && R.Gap <= 30) ||
                R.Bus >= EBus::Count || !R.Copies || R.Copies > 16) return false;
            int Order = I ? std::strcmp(R.Name, Takes[I - 1].Row.Name) : 1;
            if (Order < 0) return false;
            if (Order > 0)
            {
                if (NumCues >= MaxCues) return false;
                Cues[NumCues++] = { static_cast<int>(I), 0 };
            }
            else if (R.Bus != Takes[I - 1].Row.Bus || R.Channels != Takes[I - 1].Row.Channels) return false;
            ++Cues[NumCues - 1].Count;
            Take.Samples = reinterpret_cast<const int16_t*>(Bytes + R.Offset);
        }
        NumTakes = static_cast<int>(Header[0]);
        return true;
    }

    int Find(const char* Name) const
    {
        int Lo = 0, Hi = NumCues;
        while (Lo < Hi)
        {
            const int Mid = (Lo + Hi) / 2;
            const int Order = std::strcmp(Name, Takes[Cues[Mid].First].Row.Name);
            if (Order == 0) return Mid;
            if (Order < 0) Hi = Mid;
            else Lo = Mid + 1;
        }
        return -1;
    }

    const FTake* First(const char* Name) const
    {
        const int Key = Find(Name);
        return Key >= 0 ? &Takes[Cues[Key].First] : nullptr;
    }
};

// The listener follows the fighter for level and the camera for direction.
// An unpositioned sound is the local fighter's hands, a menu or the score.
struct FPoint
{
    float X = 0, Z = 0;
    bool Spatial = false;
    FPoint() = default;
    FPoint(float InX, float InZ) : X(InX), Z(InZ), Spatial(true) {}
};

enum class EAir : uint8_t { Narthex, Gilded, Drowned, Burning };
enum class EBoss : uint8_t { None, Warden, Empress, Quadriga, Echo, Bellfounder, Sounder, Horologist, Keeper };
enum class EBellStop : uint8_t { None, Interrupt, Death };
enum class ETimbre : uint8_t { None, Gravel, Clear, Low };
enum class EAccent : uint8_t
{
    None, Hit, Heavy, Perfect, Execution, Release, Shaft, Tell, Danger, Bell, Rim, Choke, Bearing, Ring, Dawn, Fell,
    Shade, Tooth, Axis, Needle, Hold, Petal, Name, Wick, Guide, Cowl, Watch, Wave, Boss, Clear, Boon, Oath
};

inline bool Foreground(EAccent Accent)
{
    return Accent==EAccent::Danger || Accent==EAccent::Tell || Accent==EAccent::Rim || Accent==EAccent::Choke ||
           Accent==EAccent::Bearing || Accent==EAccent::Perfect || Accent==EAccent::Execution ||
           Accent==EAccent::Shade || Accent==EAccent::Tooth || Accent==EAccent::Axis ||
           Accent==EAccent::Needle || Accent==EAccent::Hold || Accent==EAccent::Name;
}

struct FRequest
{
    FPoint At;
    int Key = -1;
    float Gain = 1, Pitch = 1, Delay = 0, Carry = 1;
    int Loop = 0;
    EAccent Accent = EAccent::None;
    ETimbre Voice = ETimbre::None;
    float Decay = 0; // Optional time constant in seconds. Zero keeps the full recorded tail.
    float Heading = 0; // Lane angle for Bearing, screen pan for Petal.
};

struct FListener
{
    float X = 0, Z = 0, EyeX = 0, EyeZ = 0, ForwardX = 0, ForwardZ = -1;
    float Master = 1, Effects = 1, Music = .65f, Ambience = .7f, Intensity = 0;
    EAir Air = EAir::Narthex;
    EBoss Boss = EBoss::None;
    int Lamps = 4095, Watch = 1, Phase = 1;
    bool Safe = true, Paused = false, Dawn = false;
    bool KeeperDawn = false, LooseName = false, Guiding = false;
    FPoint Hood;

    float Distance(FPoint P) const { return P.Spatial ? std::sqrt(Square(P.X-X) + Square(P.Z-Z)) : 0.f; }
    float Pan(FPoint P) const
    {
        if (!P.Spatial) return 0;
        const float Dx = P.X - EyeX, Dz = P.Z - EyeZ;
        return std::clamp(.88f * (Dz*ForwardX - Dx*ForwardZ) / std::max(3.f, std::sqrt(Dx*Dx + Dz*Dz)), -.92f, .92f);
    }
};

struct FPacket
{
    FListener Ear;
    FRequest Requests[MaxRequests];
    int Count = 0;
    bool Reset = false;
    EBellStop BellStop = EBellStop::None;

    void Add(int Key, FPoint P = {}, float Gain = 1, float Pitch = 1, float Delay = 0,
             float Carry = 1, int Loop = 0, EAccent Accent = EAccent::None, ETimbre Voice = ETimbre::None,
             float Decay = 0, float Heading = 0)
    {
        if (Key<0) return;
        int Slot=Count;
        if (Count<MaxRequests) ++Count;
        else
        {
            // A sweep may have filled this frame before a parry or tell
            // arrived. Trade one incidental layer, never a held sound.
            if (!Foreground(Accent)) return;
            do { --Slot; } while (Slot>=0 && (Requests[Slot].Loop || Requests[Slot].Accent!=EAccent::None));
            if (Slot<0) return;
        }
        Requests[Slot] = {P, Key, Gain, Pitch, Delay, Carry, Loop, Accent, Voice, Decay, Heading};
    }
};

// Single game-thread writer, single generator reader. No locks, allocation,
// dangling frame pointers or waits. A sleeping device cannot grow a backlog.
struct FQueue
{
    static constexpr unsigned Count = 16;
    FPacket Entries[Count];
    std::atomic<unsigned> Write{0}, Read{0};

    bool Push(const FPacket& Data)
    {
        const unsigned W = Write.load(std::memory_order_relaxed);
        if (W - Read.load(std::memory_order_acquire) >= Count) return false;
        FPacket& P = Entries[W % Count];
        P.Ear = Data.Ear;
        P.Count = Data.Count;
        P.Reset = Data.Reset;
        P.BellStop = Data.BellStop;
        std::copy_n(Data.Requests, Data.Count, P.Requests);
        Write.store(W + 1, std::memory_order_release);
        return true;
    }

    template<typename Consumer>
    void Drain(Consumer&& Consume)
    {
        unsigned R = Read.load(std::memory_order_relaxed);
        const unsigned W = Write.load(std::memory_order_acquire);
        while (W != R)
        {
            Consume(Entries[R % Count]);
            ++R;
        }
        Read.store(R, std::memory_order_release);
    }
};
}
