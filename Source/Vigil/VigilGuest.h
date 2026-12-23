#pragma once

#include "VigilSim.h"

// A joined client's own view of a hosted night. The host stays the only
// authority. Nothing here writes to the simulation, the wire, the receipt or
// the event queue, and nothing here makes a hit, a number, a roll or a sound.
//
// The hall is drawn a few ticks behind the newest snapshot, so an uneven line
// never stops it. The local fighter is drawn from the newest snapshot, as it
// always was, and its own hands from the rules the host is about to run, on
// intents the host has not answered yet.
//
//   Receive()   each accepted snapshot, in arrival order
//   Command()   each intent as it is sampled, with the ticks it covers
//   Release()   when the sender's input is put back to neutral
//   Sample()    once a frame: the buffered hall, its Tick and PoseFraction,
//               and the local fighter where the host last had it
//   Present()   once a frame, after any motion of the caller's own: the local
//               fighter's hands, and its place while the rules are replayed
//   FAuthority  around a listener that must be given the host's hands instead
struct FVigilGuest
{
    // Who places the local fighter while this adapter draws its hands.
    enum class EMotion : uint8
    {
        Pose,       // Nobody in Present(). Action, timing and charge only.
        Actions,    // Present() during a predicted or answered strike, dodge or charge.
        All         // Present() whenever the rules are replayed. Replaces the caller's replay.
    };
    enum class EMode : uint8
    {
        Yield,      // The host's fighter, exactly as buffered.
        Hand,       // Drawn from the newest snapshot, replayed past it where a guest acts alone.
        Coast       // The fighter has fallen. The screen has not reached it yet.
    };

    struct FTuning
    {
        // Snapshot buffer, in 60 Hz ticks. The first build used these numbers.
        float Delay=5.f, MaxDelay=14.f, Margin=3.f;
        // Depth gained and given back, in ticks per second.
        float Rise=10.f, Fall=2.f;
        // Playback rate while the cursor catches up or backs off.
        float Faster=1.05f, Slower=.9f;
        // A longer hole in the stream is cut to its far side, never slid across.
        int32 MaxGap=12;
        // A silence this long is a new line. Its timing is measured afresh.
        int32 Lost=30;
        // False replays nothing. The local fighter is then drawn from the
        // newest snapshot, exactly as it was before this adapter.
        bool bHands=true;
        // A caller that replays its own unanswered steps may keep them
        // between actions: Actions. Or keep the fighter's place: Pose.
        EMotion Motion=EMotion::All;
        // Draw the placed fighter between two ticks the way a host draws its
        // own. False leaves it on whole ticks, with the tick before it in
        // PrevX, PrevZ and PrevYaw for the caller's own advance.
        bool bLead=true;
        // Ticks the host may move an action before the pose follows, and the
        // longest pause that may hide it. A larger move restarts the pose.
        int32 Slack=2, MaxHold=12;
        // Ticks the screen clock may wander from the input clock mid-action.
        int32 Loose=4;
        // Most ticks an action the host began is run on past the newest
        // snapshot. Beyond that its pose waits for news.
        int32 Ahead=6;
        // Most ticks replayed past a snapshot.
        int32 Reach=30;
        // Position error fades with this time constant, in seconds. An error
        // above Snap metres is a forced move by the host and is not smoothed.
        float Settle=.08f, Snap=2.f;
    } Tuning;

    void Reset();
    // A menu, another pad or a window out of focus let go of every button and
    // started the sender's input clock again. The hall, the line's timing and
    // the intents already sent all stand: the host still runs those.
    void Release();
    // The local fighter's own build. Snapshots carry a presentation subset.
    void Build(const FVigilBuild& Mine);
    void Command(const FVigilInput& Intent,int32 Steps);
    // Snapshot is the newest accepted frame. Seconds is any steady clock.
    void Receive(const FVigilFrame& Snapshot,int32 LocalId,double Seconds);
    // False while no snapshot is in hand: before the first, and after a
    // Reset(). Out then stays as it was shown, but for the local fighter's
    // hands. If this adapter drew them, the host's own are put back.
    bool Sample(float Dt,FVigilFrame& Out);
    void Present(FVigilFrame& Out);

    // Hand sounds follow the host's action clock. Inside this scope the local
    // fighter carries the buffered, authoritative hands again.
    struct FAuthority
    {
        FAuthority(FVigilGuest& InGuest,FVigilFrame& InFrame) : Guest(InGuest), Frame(InFrame) { Guest.Exchange(Frame); }
        ~FAuthority() { Guest.Exchange(Frame); }
        FAuthority(const FAuthority&)=delete;
        FAuthority& operator=(const FAuthority&)=delete;
    private:
        FVigilGuest& Guest;
        FVigilFrame& Frame;
    };

    // Everything below is state. Checks and a network readout may read it.

    // Snapshot buffer. Best is the least any snapshot has trailed its tick,
    // and Edge the tick the host has reached by now on a line at its best.
    TArray<FVigilFrame> Frames;
    double Cursor=0, Best=0, Edge=0;
    float Jitter=0, Behind=5.f, Waited=0, Elapsed=0;
    bool bPrimed=false;
    int32 Local=0;
    // Frames spent waiting at the newest snapshot, and streams restarted.
    int32 Starved=0, Cuts=0;

    // Intents the host has not acknowledged, and every tick ever commanded.
    struct FMove
    {
        FVigilInput Input;
        int32 Steps=0;
    };
    TArray<FMove> Moves;
    int32 Pace=0;
    // The pace each recent intent was sent at, so an acknowledgement says how
    // many commanded ticks the host has really run. Spent counts the ticks it
    // ran without one of them: on an intent it held while a packet was late,
    // or on a fighter stopped by a hit. Those are never replayed again.
    struct FSent
    {
        int32 Seq=0, Pace=0;
    };
    FSent Sent[64];
    int32 Newest=0, Mark=0, AckPace=0, Spent=0;
    float Quiet=0;
    bool bPaced=false;
    // The newest acknowledged intent, and the newest one with heavy released.
    FVigilInput Acked;
    int32 AckedUp=0;

    // The host's single press buffer. Slot is the newest press it has read.
    // Presses still on their way wait in Pressed: the replay lands those.
    // Tap is the newest strike pressed, for a held attack.
    struct FPress
    {
        int32 Bits=0, Seq=0, Seen=0, Acked=0;
        bool bHeld=false;
    };
    FPress Slot, Tap;
    TArray<FPress> Pressed;

    // The newest authoritative fighter with the private timers a replay needs,
    // and the same fighter after every unacknowledged intent.
    FVigilSim Sim;
    TArray<FVigilField> Ground;
    FVigilBuild Own;
    FVigilBody Base, Head, Peek;
    int32 BaseTick=0, HeadTick=0, Skip=0, YieldTick=0;
    // The part of a tick left on the sender's input clock, the whole ticks it
    // has sent since the last frame, and whether the last of them moved Head.
    float Step=0;
    int32 Taken=0;
    bool bStall=false;
    // bHand draws the hands from the newest snapshot. bRules also replays
    // the rules past it. A skill, a drink or a rescue only has its clock run on.
    bool bOwn=false, bBase=false, bHand=false, bRules=false, bDirty=false, bPeeked=false;

    // The action instance on screen, in display ticks. An action begun here
    // is read on the input clock, ahead of the host. One the host began is
    // read on the host's own clock. At is the tick it was last read at, Beat
    // the display tick less that clock when the pose was last set, Age and
    // Part the whole ticks and the part of a tick it was last drawn at.
    struct FShown
    {
        FName Action;
        int32 Start=0, Frozen=0, Windup=0, Active=0, Recovery=0, Buttons=0, Beat=0, Age=0, At=0;
        float Charge=0, Part=0;
        bool bOn=false, bTheirs=false;
    } Shown;
    EMode Mode=EMode::Yield, Placing=EMode::Yield;
    float Coasted=0;
    int32 Holds=0, Skips=0, Restarts=0, Snaps=0;

    // Placement, and the host's hands for FAuthority.
    struct FPlace
    {
        float X=0, Z=0, Yaw=0, Y=0;
    };
    enum class ESource : uint8 { Caller, Head, Coast };
    FPlace Placed, Error, Glide, Landing;
    ESource Source=ESource::Caller;
    bool bPlaced=false;
    // Where the host last had the fighter, walked from one snapshot to the
    // next in the time between them, and where the buffered hall has it.
    FPlace Near, Goal, Hall;
    float NearLeft=0;
    bool bNear=false;
    FShown Host;
    bool bHost=false;
    // The frame last given hands of this adapter's own, and the host's hands
    // for it. Reset() keeps this: that frame may be drawn once more.
    struct FOwed
    {
        FShown Hands;
        FString Night;
        int32 Id=0, Tick=0;
        bool bOn=false;
    } Owed;
    // One fighter on its own floor, for the game's render-time advance.
    FVigilFrame Draft;

private:
    void Exchange(FVigilFrame& Frame);
    void Settle(FVigilFrame& Out);
    void Hands(const FVigilFrame& Snapshot,bool bBreak);
    void Observe(FVigilBody& New,int32 Tick,const FVigilBody* Old);
    void Replay();
    void Advance(const FVigilInput& Intent,int32 Steps);
    void Land(FVigilBody& P,int32 At,const FVigilInput& Intent,bool bEdges);
    void Run(FVigilBody& P,int32& At);
    void Clock(const FVigilBody& S,int32 At,int32 Tick);
    void Place(FVigilBody& V);
    void Between(FPlace& Want,FPlace& Last);
};
