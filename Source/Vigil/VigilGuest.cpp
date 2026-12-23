#include "VigilGuest.h"

#include "VigilCombat.h"
#include "VigilSkills.h"
#include "VigilWire.h"

// A build that draws its own fighter between two ticks has this header. The
// guest's fighter is then drawn by the very same rule.
#if __has_include("VigilRenderTime.h")
#include "VigilRenderTime.h"
#define VIGIL_GUEST_RENDER_TIME 1
#else
#define VIGIL_GUEST_RENDER_TIME 0
#endif

namespace
{
    namespace Button = VigilButton;
    namespace Condition = VigilCondition;
    using VigilCombat::Detail::Weapon;

    // Only these reach a replay. Skills, the flask and every interaction wait
    // for the host, exactly as before.
    constexpr int32 HandButtons=Button::Light|Button::HeavyHold|Button::Guard|Button::Dodge|
        Button::Sprint|Button::CancelCharge;
    constexpr int32 MaxMoves=32, MaxFrames=48, MaxPresses=8;

    bool Plain(FName Action) { return Action==TEXT("locomotion") || Action==TEXT("guard"); }

    const VigilCombat::Detail::FMove* Light(const FVigilBody& B)
    {
        for (const auto& M:Weapon(B.Kind,B.Build.WeaponSet).Light) if (M.Id==B.Action) return &M;
        return nullptr;
    }

    // The actions a guest may start alone: steps, guard, charge, dodge and the
    // carried weapon's own strikes. Reactions, skills and executions are not.
    bool Handed(const FVigilBody& B)
    {
        if (Plain(B.Action) || B.Action==TEXT("charge") || B.Action==TEXT("dodge")) return true;
        const auto& W=Weapon(B.Kind,B.Build.WeaponSet);
        return B.Action==W.Heavy.Id || B.Action==W.Close.Id || Light(B)!=nullptr;
    }

    // Blows a fighter can only wait out. The rules do nothing else with them,
    // so a replay may pass through one and act the moment it ends.
    bool Waits(FName Action)
    {
        return Action==TEXT("hit_light") || Action==TEXT("hit_heavy") || Action==TEXT("guard_hit") ||
            Action==TEXT("perfect_guard") || Action==TEXT("guard_break") || Action==TEXT("staggered");
    }

    float Turn(float Radians) { return FMath::UnwindRadians(Radians); }

    // The fraction and the turn before a tick are newer fields. A build
    // without them draws whole ticks, as before.
    template<class T> void Fraction(T& Frame,float Value)
    {
        if constexpr (requires { Frame.PoseFraction; }) Frame.PoseFraction=Value;
    }
    template<class T> float Fraction(const T& Frame)
    {
        if constexpr (requires { Frame.PoseFraction; }) return Frame.PoseFraction;
        else return 0.f;
    }
    template<class T> void Before(T& Body,float X,float Z,float Yaw)
    {
        Body.PrevX=X; Body.PrevZ=Z;
        if constexpr (requires { Body.PrevYaw; }) Body.PrevYaw=Yaw;
    }
    template<class T> float YawBefore(const T& Body)
    {
        if constexpr (requires { Body.PrevYaw; }) return Body.PrevYaw;
        else return Body.Yaw;
    }
    // A night of the first campaign runs that campaign's rules, where a
    // build has them. The replay must run the ones the host does.
    template<class T,class U> void Campaign(T& Rules,const U& Frame)
    {
        if constexpr (requires { Frame.Original; }) Rules.Original=Frame.Original;
    }
}

void FVigilGuest::Reset()
{
    const FTuning Kept=Tuning;
    const FVigilBuild Mine=Own;
    const bool bMine=bOwn;
    // The frame presented last may be drawn again before another stream has
    // anything to show. What is owed to that frame outlives this.
    FOwed Still=MoveTemp(Owed);
    *this=FVigilGuest();
    Tuning=Kept; Own=Mine; bOwn=bMine;
    Owed=MoveTemp(Still);
    Behind=Tuning.Delay;
}

void FVigilGuest::Release()
{
    // Whatever was sent is replayed until the host answers it. Dropping it
    // here would put the fighter back by its whole lead for one round trip.
    Step=0; Taken=0;
}

void FVigilGuest::Build(const FVigilBuild& Mine)
{
    // The host fights with the build it could verify from the submission.
    // Replay with that same build, not with what the profile believes.
    TArray<uint8> Bytes;
    FVigilBuild Read;
    FString Name;
    Own=VigilWire::PackBuild(Mine,TEXT("Guest"),Bytes) && VigilWire::ReadBuild(Bytes,Read,Name) ? Read : Mine;
    bOwn=true;
}

void FVigilGuest::Receive(const FVigilFrame& Snapshot,int32 LocalId,double Seconds)
{
    // How far this snapshot trails its own tick, on the local clock.
    const double Late=Seconds*Vigil::Rate-Snapshot.Tick;
    const FVigilFrame* Last=Frames.IsEmpty() ? nullptr : &Frames.Last();
    // Only a fight is buffered. A lobby, a boon, a choice or the end of the
    // night is shown the moment it arrives, and so is a new room or night.
    const bool bBreak=!Last || LocalId!=Local || Snapshot.NightId!=Last->NightId || Snapshot.State!=Last->State ||
        Snapshot.Watch!=Last->Watch || Snapshot.Tick<Last->Tick || Snapshot.Tick-Last->Tick>Tuning.Lost ||
        !Snapshot.Fighting() || !Last->Fighting();
    if (bBreak)
    {
        Cuts+=Last && Last->Fighting() && Snapshot.Fighting();
        Frames.Reset();
        Cursor=Snapshot.Tick;
        bPrimed=false; Waited=0;
        Best=Late; Jitter=0; Behind=Tuning.Delay;
    }
    else
    {
        // The promptest arrival is the line at its best. How far the others
        // trail it is the depth the buffer needs.
        Best=FMath::Min(Late,Best+.01);
        Jitter=FMath::Max(float(Late-Best),Jitter*.997f);
        // A forced resend of one tick replaces it.
        if (Snapshot.Tick==Last->Tick) Frames.RemoveAt(Frames.Num()-1,1,EAllowShrinking::No);
    }
    Edge=Seconds*Vigil::Rate-Best;
    Frames.Add(Snapshot);
    Frames.Last().Events.Reset();
    if (Frames.Num()>MaxFrames)
    {
        Frames.RemoveAt(0,1,EAllowShrinking::No);
        Cursor=FMath::Max(Cursor,double(Frames[0].Tick));
    }
    Local=LocalId;
    Hands(Snapshot,bBreak);
}

bool FVigilGuest::Sample(float Dt,FVigilFrame& Out)
{
    Dt=FMath::Clamp(Dt,0.f,.25f);
    Elapsed=Dt;
    // The sender's input clock: a fifth of a second a frame at most, and the
    // whole ticks it sent are gone from it. A frame that sent one has less
    // than its own length left.
    const float Ticks=FMath::Min(Dt,.2f)*Vigil::Rate;
    Step=FMath::Clamp(Step+Ticks-float(Taken),0.f,Taken ? FMath::Min(Ticks,1.f) : 1.f);
    Taken=0;
    Quiet+=Dt;
    Edge+=double(Dt)*Vigil::Rate;
    if (Frames.IsEmpty())
    {
        Settle(Out);
        return false;
    }
    if (!Frames.Last().Fighting()) Step=0;
    if (bNear && NearLeft>Dt)
    {
        const float T=Dt/NearLeft;
        Near=FPlace{Near.X+(Goal.X-Near.X)*T,Near.Z+(Goal.Z-Near.Z)*T,
            Turn(Near.Yaw+Turn(Goal.Yaw-Near.Yaw)*T),Near.Y+(Goal.Y-Near.Y)*T};
        NearLeft-=Dt;
    }
    else if (bNear) { Near=Goal; NearLeft=0; }
    const float Wanted=FMath::Clamp(Jitter+Tuning.Margin,Tuning.Delay,Tuning.MaxDelay);
    Behind+=FMath::Clamp(Wanted-Behind,-Tuning.Fall*Dt,Tuning.Rise*Dt);
    const double Latest=Frames.Last().Tick;
    if (Frames.Num()<2 || !Frames.Last().Fighting())
    {
        Cursor=Latest;
        bPrimed=false; Waited=0;
    }
    else if (!bPrimed)
    {
        // Hold the first frame until a few more are in hand. Starting at once
        // would spend the next second one late packet away from a stop.
        Waited+=Dt;
        bPrimed=Latest-Cursor>=Behind || Waited>.25f;
    }
    if (bPrimed)
    {
        const double Drift=Latest-Behind-Cursor;
        const float Rate=Drift>1. ? Tuning.Faster : Drift<-1. ? Tuning.Slower : 1.f;
        Cursor=FMath::Max3(double(Frames[0].Tick),Latest-Behind-Tuning.Delay,
            FMath::Min(Latest,Cursor+double(Dt)*Vigil::Rate*Rate));
        Starved+=Cursor>=Latest;
    }
    for (;;)
    {
        while (Frames.Num()>1 && Frames[1].Tick<=Cursor) Frames.RemoveAt(0,1,EAllowShrinking::No);
        if (Frames.Num()<2 || Frames[1].Tick-Frames[0].Tick<=Tuning.MaxGap) break;
        // Nothing true can be drawn inside a long silence. Resume on its far
        // side and gather a little depth again before moving on.
        Cursor=Frames[1].Tick;
        bPrimed=false; Waited=0;
        ++Cuts;
    }
    if (Frames.Num()<2 || Cursor<=Frames[0].Tick)
    {
        Out=Frames[0];
        Cursor=Frames[0].Tick;
    }
    else
    {
        const auto& A=Frames[0];
        const auto& B=Frames[1];
        VigilWire::Interpolate(A,B,float((Cursor-A.Tick)/(B.Tick-A.Tick)),Out);
    }
    Out.Tick=FMath::FloorToInt(float(Cursor-Frames[0].Tick))+Frames[0].Tick;
    Fraction(Out,FMath::Clamp(float(Cursor-Out.Tick),0.f,.999999f));
    if (FVigilBody* V=bHand && bNear ? Out.Find(Local) : nullptr)
    {
        // A living fighter stands where the host last had it, not where the
        // buffered hall has it. Its own unanswered steps are replayed from
        // the newest snapshot, and must begin and end in the same place.
        Hall=FPlace{V->X,V->Z,V->Yaw,V->Y};
        V->X=Near.X; V->Z=Near.Z; V->Yaw=Near.Yaw; V->Y=Near.Y;
        V->Vx=Base.Vx; V->Vz=Base.Vz;
        Before(*V,V->X,V->Z,V->Yaw);
    }
    return true;
}

void FVigilGuest::Command(const FVigilInput& Intent,int32 Steps)
{
    if (!bBase) return;
    if (Intent.Seq<=Newest)
    {
        // The sender started counting again. Nothing older can be answered.
        Moves.Reset();
        Slot=Tap=FPress(); Pressed.Reset();
        Acked=FVigilInput(); AckedUp=0;
        for (auto& Old:Sent) Old=FSent();
        Mark=Spent=0; bPaced=false;
        Replay();
    }
    if (Quiet>.25f)
    {
        // Nothing was sent for a while. How the two clocks stand to each
        // other is measured again from the first answer to this intent.
        Mark=Intent.Seq-1; Spent=Skip=0; bPaced=false;
    }
    Quiet=0;
    Moves.Add(FMove{Intent,Steps});
    if (Moves.Num()>MaxMoves) Moves.RemoveAt(0,1,EAllowShrinking::No);
    if (Intent.Buttons&Button::Presses)
    {
        // The host keeps one press, the newest it has read. A skill or a
        // flask replaces a buffered strike there too, and leaves it empty.
        const bool bCancel=(Intent.Buttons&Button::CancelCharge)!=0;
        FPress Press;
        Press.Bits=Intent.Buttons&(bCancel ? Button::Dodge : Button::Light|Button::Dodge);
        Press.Seq=Intent.Seq; Press.Seen=BaseTick;
        Press.bHeld=!bCancel && (Intent.Buttons&Button::HeavyHold)!=0;
        if (Press.Bits&Button::Light) Tap=Press;
        Pressed.Add(Press);
        if (Pressed.Num()>MaxPresses) Pressed.RemoveAt(0,1,EAllowShrinking::No);
    }
    Taken+=Steps;
    Pace+=Steps;
    Sent[Intent.Seq&63]=FSent{Intent.Seq,Pace};
    Newest=Intent.Seq;
    const int32 Was=HeadTick;
    Advance(Intent,Steps);
    if (Steps) bStall=HeadTick==Was;
    bPeeked=false;
}

void FVigilGuest::Hands(const FVigilFrame& Snapshot,bool bBreak)
{
    const FVigilBody* A=Snapshot.Find(Local);
    const bool bWasHand=bHand;
    const FPlace Before{Head.X,Head.Z,Head.Yaw};
    // Unanswered intents outlive a wave, a breath and a late snapshot: the
    // host still has them to run. Only another stream leaves them behind.
    const bool bCut=bBreak || !bBase || !A;
    if (!A)
    {
        bBase=bHand=bRules=bNear=false;
        Moves.Reset();
        return;
    }
    const FPlace To{A->X,A->Z,A->Yaw,A->Y};
    if (bBreak || !bBase || !bNear || Snapshot.Tick-BaseTick>8 ||
        FMath::Square(To.X-Near.X)+FMath::Square(To.Z-Near.Z)>FMath::Square(Tuning.Snap))
    {
        Near=To; NearLeft=0;
    }
    else NearLeft=(Snapshot.Tick-BaseTick)*Vigil::Dt;
    Goal=To; bNear=true;
    if (bCut || !Snapshot.Fighting())
    {
        Moves.Reset();
        Slot=Tap=FPress(); Pressed.Reset();
        Acked=FVigilInput(); AckedUp=0;
        Mark=Newest; Spent=0; bPaced=false;
        bStall=false;
    }
    else
    {
        // The host steers each tick with the newest intent it has. While a
        // packet is late it holds the last one, and a fighter stopped by a
        // hit answers none. Either way those ticks are spent: when the late
        // intents arrive together only the newest of them is used. Count
        // them here and leave as many of the oldest unanswered steps out.
        const FSent& Ack=Sent[A->LastSeq&63];
        if (Ack.Seq!=A->LastSeq || A->LastSeq<=Mark) Spent=0;
        else
        {
            if (bPaced)
            {
                const int32 Ran=Ack.Pace-AckPace, Idle=Snapshot.Tick-BaseTick-Ran;
                // Answers that keep step with the ticks are a longer line,
                // not a late packet. Everything unanswered will be run.
                Spent=Ran>0 && !Idle ? 0 : FMath::Clamp(Spent+Idle,0,Tuning.Reach);
            }
            AckPace=Ack.Pace;
            bPaced=true;
        }
        int32 Done=0;
        while (Done<Moves.Num() && Moves[Done].Input.Seq<=A->LastSeq)
        {
            const auto& I=Moves[Done++].Input;
            if (!(I.Buttons&Button::HeavyHold) || (I.Buttons&Button::CancelCharge)) AckedUp=I.Seq;
            Acked=I;
        }
        Moves.RemoveAt(0,Done,EAllowShrinking::No);
    }
    FVigilBody Next=*A;
    Observe(Next,Snapshot.Tick,bCut ? nullptr : &Base);
    Base=MoveTemp(Next);
    BaseTick=Snapshot.Tick;
    bBase=true;
    bHand=Snapshot.Fighting() && !Snapshot.Paused && Base.IsHero() && Base.Live();
    bRules=bHand && Tuning.bHands && (Handed(Base) || Waits(Base.Action));
    if (!bHand && bWasHand)
    {
        // The screen is still a few ticks short of this fall.
        YieldTick=Snapshot.Tick;
        Landing=FPlace{A->X,A->Z,A->Yaw};
    }

    // The ground and the nearest foes as the host last had them. Strikes turn
    // and step toward them. Nothing in this copy is ever sent or shown.
    Sim.Tick=Snapshot.Tick;
    Campaign(Sim,Snapshot);
    Sim.Phase=Snapshot.Phase; Sim.State=Snapshot.State; Sim.Difficulty=Snapshot.Difficulty;
    Sim.Watch=Snapshot.Watch; Sim.Wave=Snapshot.Wave; Sim.Lamps=Snapshot.Lamps;
    Sim.Boss=Snapshot.Boss; Sim.Online=true; Sim.Paused=false;
    Sim.Oaths=Snapshot.Oaths;
    Sim.Bodies.Reset();
    Ground.Reset();
    if (bRules)
    {
        for (const auto& B:Snapshot.Bodies)
        {
            if (B.IsHero() || !B.Live() || B.Action==TEXT("spawn") ||
                FMath::Square(B.X-A->X)+FMath::Square(B.Z-A->Z)>FMath::Square(12.f+B.Radius)) continue;
            auto& Foe=Sim.Bodies.AddDefaulted_GetRef();
            Foe.Id=B.Id; Foe.Kind=B.Kind; Foe.Radius=B.Radius; Foe.Hp=B.Hp; Foe.Action=B.Action;
            Foe.X=Foe.PrevX=B.X; Foe.Z=Foe.PrevZ=B.Z;
        }
        for (const auto& V:Snapshot.Fields)
            if (V.Kind==TEXT("column") || V.Kind==TEXT("standard") || V.Kind==TEXT("tide")) Ground.Add(V);
    }
    Replay();
    if (bHand && bWasHand && Source==ESource::Head)
    {
        // Keep the fighter where it was drawn and let the correction fade.
        Error.X+=Before.X-Head.X; Error.Z+=Before.Z-Head.Z;
        Error.Yaw=Turn(Error.Yaw+Before.Yaw-Head.Yaw);
    }
}

void FVigilGuest::Observe(FVigilBody& New,int32 Tick,const FVigilBody* Old)
{
    // A snapshot carries what a fighter looks like. A replay also needs a few
    // of the host's private timers. Each is rebuilt from what the host showed.
    auto& C=New.Combat;
    if (bOwn && Own.Hero==New.Kind && Own.WeaponSet==New.Build.WeaponSet) New.Build=Own;
    const auto& W=Weapon(New.Kind,New.Build.WeaponSet);
    const auto* Swing=Light(New);
    const bool bClose=New.Action==W.Close.Id;
    // Hit stop moves the start of an action forward by its own length.
    const bool bSame=Old && Old->Action==New.Action && New.ActionTick>=Old->ActionTick &&
        New.ActionTick-Old->ActionTick<=Tuning.MaxHold;
    const int32 Age=Tick-New.ActionTick;
    if (Old)
    {
        C.Chain=Old->Combat.Chain;
        C.bInstant=Old->Combat.bInstant;
        C.GuardStart=Old->Combat.GuardStart;
    }
    if (bSame)
    {
        C.DeferredCost=Old->Combat.DeferredCost;
        C.ChargeStart=Old->Combat.ChargeStart+(New.ActionTick-Old->ActionTick);
        C.bRiverStep=Old->Combat.bRiverStep;
        C.LastPulse=Old->Combat.LastPulse;
    }
    else
    {
        if (Swing || bClose) C.Chain=New.ActionTick+New.Duration()+42;
        // A held attack begins as a light strike and settles at its windup.
        if (Swing && Tap.bHeld && New.ActionTick>Tap.Seen && AckedUp<Tap.Seq) C.DeferredCost=Swing->Stamina;
        if (New.Action==TEXT("dodge"))
        {
            C.bRiverStep=(New.Conditions&Condition::Soaked)!=0 && New.Boons.Contains(TEXT("river_step"));
            C.bInstant|=New.Build.Talents.Contains(TEXT("restock"));
        }
        const bool bTentative=Old && Old->Combat.DeferredCost>0 && Light(*Old)!=nullptr;
        if (New.Action==TEXT("charge")) C.ChargeStart=bTentative ? Old->ActionTick : New.ActionTick;
        if ((Swing && !Swing->Projectile.IsNone()) || New.Action==W.Heavy.Id) C.bInstant=false;
    }
    if (C.DeferredCost>0 && Tick>=New.FrozenUntil && Age>=New.Windup) C.DeferredCost=0;
    if (New.Action==TEXT("charge") && Tick>=New.FrozenUntil)
    {
        if (New.Charge>0 && New.Charge<1) C.ChargeStart=Tick-FMath::RoundToInt(11.f+43.f*New.Charge);
        else if (New.Charge>=1) C.ChargeStart=FMath::Min(C.ChargeStart,Tick-54);
    }
    C.Chain=New.Combo>0 ? FMath::Max(C.Chain,Tick) : 0;

    // The host's press buffer: one press, the newest it has read, kept for
    // twelve ticks and cleared when used. A press it has not read yet did
    // not start anything it shows, and replaces the buffer when it arrives.
    while (!Pressed.IsEmpty() && Pressed[0].Seq<=New.LastSeq)
    {
        Slot=Pressed[0];
        Pressed.RemoveAt(0,1,EAllowShrinking::No);
        // It was read on an earlier tick when the host has answered later
        // steps since, or when a snapshot was lost in between.
        const FSent& Mine=Sent[Slot.Seq&63];
        const FSent& Last=Sent[New.LastSeq&63];
        const int32 Since=Mine.Seq==Slot.Seq && Last.Seq==New.LastSeq ? Last.Pace-Mine.Pace : 0;
        Slot.Acked=Tick-FMath::Clamp(Since,0,FMath::Max(0,Tick-BaseTick-1));
    }
    if (Slot.Bits)
    {
        const bool bUsed=!bSame && New.ActionTick>Slot.Seen &&
            (((Slot.Bits&Button::Dodge) && New.Action==TEXT("dodge")) ||
             ((Slot.Bits&Button::Light) && (Swing || bClose)));
        if (bUsed || Tick>Slot.Acked+13) Slot.Bits=0;
    }
    C.Buffered=Slot.Bits;
    C.Expiry=Slot.Acked+11;
    C.bHeld=Slot.bHeld && AckedUp<Slot.Seq;
    if (Acked.Seq>0 && Acked.Seq==New.LastSeq)
    {
        New.Input=Acked;
        New.Input.Buttons&=HandButtons&~Button::Presses;
    }
}

void FVigilGuest::Replay()
{
    Head=Base;
    HeadTick=BaseTick;
    Skip=Spent;
    bDirty=bPeeked=false;
    if (!bHand) return;
    for (const auto& M:Moves) Advance(M.Input,M.Steps);
}

void FVigilGuest::Advance(const FVigilInput& Intent,int32 Steps)
{
    if (!bHand) return;
    if (!bRules)
    {
        // A skill, a drink or a rescue is the host's to run. Its clock runs on.
        for (int32 I=0;I<Steps;++I)
        {
            if (Skip>0) --Skip;
            else if (HeadTick-BaseTick<Tuning.Reach) ++HeadTick;
        }
        return;
    }
    if (!Steps)
    {
        // An edge sent between two ticks lands now and steers the next one.
        Land(Head,HeadTick,Intent,true);
        bDirty=true;
        return;
    }
    for (int32 I=0;I<Steps;++I)
    {
        const bool bSpent=Skip>0;
        if (bSpent) --Skip;
        if (bSpent || HeadTick-BaseTick>=Tuning.Reach)
        {
            if (!I) { Land(Head,HeadTick,Intent,true); bDirty=true; }
            continue;
        }
        Land(Head,HeadTick,Intent,!I);
        Run(Head,HeadTick);
        bDirty=false;
    }
}

void FVigilGuest::Land(FVigilBody& P,int32 At,const FVigilInput& Intent,bool bEdges)
{
    // The host reads an intent before the tick it steers. A press counts once.
    FVigilInput I=Intent;
    I.Buttons&=bEdges ? HandButtons : HandButtons&~Button::Presses;
    Sim.Tick=At;
    VigilCombat::Input(Sim,P,I);
    if (bEdges && (Intent.Buttons&Button::Presses) && !(I.Buttons&Button::Presses)) P.Combat.Buffered=0;
}

void FVigilGuest::Run(FVigilBody& P,int32& At)
{
    Sim.Tick=++At;
    Before(P,P.X,P.Z,P.Yaw);
    // Hit stop. The host skips the fighter too, and its clock was moved on.
    if (At<P.FrozenUntil) { P.Vx=P.Vz=0; return; }

    // The same footing VigilCombat::PredictMove gives a replayed step.
    auto& C=P.Combat;
    if (!C.Soaked && (P.Conditions&Condition::Soaked)) C.Soaked=MAX_int32;
    if (C.Soaked<At) C.Soaked=0;
    if (C.Pinned && C.Pinned<=At) P.Conditions&=~Condition::Pinned;
    C.Slow=C.AuraSlow;
    P.Conditions&=~(Condition::Standard|Condition::Soaked);
    Sim.Fields.Reset();
    for (const auto& V:Ground)
    {
        if (At<V.Start || At>=V.Until) continue;
        if (V.Kind==TEXT("column")) Sim.Fields.Add(V);
        else if (V.Kind==TEXT("standard") && FMath::Square(P.X-V.X)+FMath::Square(P.Z-V.Z)<=FMath::Square(V.R))
            P.Conditions|=Condition::Standard;
        else if (V.Kind==TEXT("tide") && FMath::Abs(P.Z-V.Z)<=V.R) C.Soaked=FMath::Max(C.Soaked,At+360);
    }
    if (C.Soaked) P.Conditions|=Condition::Soaked;
    const int32 Lamps=Sim.Lamps;
    VigilCombat::Player(Sim,P);
    P.Vx=(P.X-P.PrevX)*Vigil::Rate;
    P.Vz=(P.Z-P.PrevZ)*Vigil::Rate;
    // Whatever the rules announced or lit in this copy never happened.
    Sim.Events.Reset(); Sim.Shots.Reset(); Sim.Fields.Reset(); Sim.Warnings.Reset();
    Sim.Lamps=Lamps;
}

void FVigilGuest::Clock(const FVigilBody& S,int32 At,int32 Tick)
{
    // The replay runs ahead of the screen, on the input clock. Its action is
    // drawn on the display clock with a start tick that then stays put: a
    // start that moves by itself reads as a new action. Only a pause, the
    // same one hit stop makes, is allowed to move it.
    //
    // An action begun here is read where the replay has it, on the input
    // clock. An action the host began is read on the host's own clock: the
    // tick it has reached by now, and never far past the newest snapshot.
    const bool bTimed=S.Duration()>0;
    const int32 Their=FMath::Min(FMath::FloorToInt32(Edge),BaseTick+Tuning.Ahead);
    int32 Rest=0, Age=0, Start=0, Beat=0;
    const auto Read=[&](bool bTheirs)
    {
        const int32 Now=bTheirs ? Their : At;
        Rest=FMath::Max(0,S.FrozenUntil-Now);
        Age=FMath::Max(Now,S.FrozenUntil)-S.ActionTick;
        Start=Tick+Rest-Age;
        Beat=Tick-Now;
        Shown.At=Now;
    };
    bool bFresh=!Shown.bOn || Shown.Action!=S.Action;
    if (!bFresh && S.Action==TEXT("locomotion"))
    {
        // Steps have no pose to protect. Follow the host's clock, but not
        // for a single tick of wander between the two clocks.
        Read(false);
        if (Rest>0 || Shown.Frozen>Tick || FMath::Abs(Start-Shown.Start)>1)
        {
            Shown.Start=Start; Shown.Frozen=Rest>0 ? Tick+Rest : 0;
        }
        Shown.Beat=Beat; Shown.bTheirs=false;
    }
    else if (!bFresh)
    {
        Read(Shown.bTheirs);
        // Slip is how far the display clock has wandered from the clock the
        // pose is read on since it was set. The rest is the host: it stopped
        // for a hit, or began the action earlier or later than expected.
        const int32 Slip=Beat-Shown.Beat;
        const int32 Moved=FMath::Max(Tick,Shown.Frozen)-Shown.Start-Age-Slip;
        if (Rest>0 || FMath::Abs(Moved)>Tuning.Slack || (bTimed && FMath::Abs(Slip)>Tuning.Loose))
        {
            if (Age>Shown.Age)
            {
                // The screen is behind. Jump under one held tick, as a pause ends.
                Skips+=Shown.Frozen<=Tick;
                Shown.Start=Start; Shown.Frozen=FMath::Max(Tick+Rest,Tick+1);
            }
            else if (Shown.Age-Age>Tuning.MaxHold)
            {
                // Too far ahead to wait out. This is another swing.
                ++Restarts;
                bFresh=true;
            }
            else
            {
                // The screen is ahead. Hold its pose until the host's clock
                // arrives. The pose never runs backwards, not by the part of
                // a tick either, and a start only moves under a pause.
                Holds+=Shown.Frozen<=Tick && Shown.Age>Age;
                Shown.Start=Start; Shown.Frozen=FMath::Max(Start+Shown.Age+(Shown.Part>0),Tick+1);
            }
            Shown.Beat=Beat;
        }
    }
    if (bFresh)
    {
        Shown.bTheirs=bTimed && S.Action==Base.Action && S.ActionTick==Base.ActionTick;
        Read(Shown.bTheirs);
        Shown.Start=Start; Shown.Frozen=Rest>0 ? Tick+Rest : 0;
        Shown.Beat=Beat;
    }
    Shown.Action=S.Action;
    Shown.Windup=S.Windup; Shown.Active=S.Active; Shown.Recovery=S.Recovery;
    Shown.Charge=S.Charge; Shown.Buttons=S.Input.Buttons&Button::Guard;
    Shown.bOn=true;
}

void FVigilGuest::Settle(FVigilFrame& Out)
{
    // No snapshot is in hand, so the caller's frame is still the one drawn
    // last, and its fighter may carry hands that ran ahead of the host.
    // Nothing drawn ahead outlives the stream it was drawn from: the host's
    // own hands go back on, for the screen and for every listener.
    FVigilBody* V=Owed.bOn && Out.Tick==Owed.Tick && Out.NightId==Owed.Night ? Out.Find(Owed.Id) : nullptr;
    Owed.bOn=false;
    if (!V) return;
    const FShown& H=Owed.Hands;
    V->Action=H.Action; V->ActionTick=H.Start; V->FrozenUntil=H.Frozen;
    V->Windup=H.Windup; V->Active=H.Active; V->Recovery=H.Recovery;
    V->Charge=H.Charge; V->Input.Buttons=H.Buttons;
}

void FVigilGuest::Present(FVigilFrame& Out)
{
    bHost=false;
    // Sample() has seen to this already, unless the caller left it out.
    if (Frames.IsEmpty()) Settle(Out);
    Owed.bOn=false;
    FVigilBody* V=Out.Find(Local);
    if (!V || Frames.IsEmpty() || !bBase || !Out.Fighting())
    {
        Mode=EMode::Yield;
        Shown.bOn=false;
        bPlaced=false;
        Error=FPlace();
        return;
    }
    Host.Action=V->Action; Host.Start=V->ActionTick; Host.Frozen=V->FrozenUntil;
    Host.Windup=V->Windup; Host.Active=V->Active; Host.Recovery=V->Recovery;
    Host.Charge=V->Charge; Host.Buttons=V->Input.Buttons;
    bHost=true;

    const EMode Was=Mode;
    if (bHand) Mode=EMode::Hand;
    else if (Was!=EMode::Yield && Shown.bOn && Out.Tick<YieldTick && V->Live() && Coasted<.5f) Mode=EMode::Coast;
    else Mode=EMode::Yield;
    Coasted=Mode==EMode::Coast ? Coasted+Elapsed : 0.f;

    if (Mode==EMode::Hand)
    {
        // An intent that has landed but not yet stepped is shown one tick early.
        if (bDirty && !bPeeked)
        {
            Peek=Head;
            int32 At=HeadTick;
            Run(Peek,At);
            bPeeked=true;
        }
        Clock(bDirty ? Peek : Head,HeadTick+bDirty,Out.Tick);
    }
    else if (Mode==EMode::Yield) Shown.bOn=false;
    if (Shown.bOn)
    {
        Shown.Age=FMath::Max(Out.Tick,Shown.Frozen)-Shown.Start;
        Shown.Part=Shown.Frozen>Out.Tick ? 0.f : Fraction(Out);
        V->Action=Shown.Action; V->ActionTick=Shown.Start;
        V->FrozenUntil=Shown.Frozen>Out.Tick ? Shown.Frozen : 0;
        V->Windup=Shown.Windup; V->Active=Shown.Active; V->Recovery=Shown.Recovery;
        V->Charge=Shown.Charge;
        V->Input.Buttons=(V->Input.Buttons&~Button::Guard)|Shown.Buttons;
        Owed.Hands=Host; Owed.Night=Out.NightId; Owed.Id=Local; Owed.Tick=Out.Tick;
        Owed.bOn=true;
    }
    Place(*V);
}

void FVigilGuest::Place(FVigilBody& V)
{
    if (Tuning.Motion==EMotion::Pose) { bPlaced=false; return; }
    // The caller's own answer: the buffered fighter, or its replay of steps.
    FPlace Want{V.X,V.Z,V.Yaw}, Last=Want;
    float Vx=V.Vx, Vz=V.Vz;
    ESource From=ESource::Caller;
    if (Mode==EMode::Hand && bRules && Handed(Head) &&
        (Tuning.Motion==EMotion::All || !Plain(Base.Action) || !Plain(Head.Action)))
    {
        // A dodge or a stride is part of the action. It is drawn where the
        // rules put it, and between two ticks as a host draws its own.
        From=ESource::Head;
        Vx=Head.Vx; Vz=Head.Vz;
        Want=FPlace{Head.X,Head.Z,Head.Yaw};
        Last=FPlace{Head.PrevX,Head.PrevZ,YawBefore(Head)};
        if (Tuning.bLead) Between(Want,Last);
    }
    else if (Mode==EMode::Coast)
    {
        // Walk the fighter to where the host stopped it, arriving as the
        // screen does. The reaction then begins from that very spot.
        From=ESource::Coast;
        if (Source!=ESource::Coast || !bPlaced) Glide=bPlaced ? Placed : Want;
        const float Left=float(YieldTick-Cursor), Now=Elapsed*Vigil::Rate;
        const float T=Left>Now ? Now/Left : 1.f;
        const FPlace To{Glide.X+(Landing.X-Glide.X)*T,Glide.Z+(Landing.Z-Glide.Z)*T,
            Turn(Glide.Yaw+Turn(Landing.Yaw-Glide.Yaw)*T)};
        if (Elapsed>0) { Vx=(To.X-Glide.X)/Elapsed; Vz=(To.Z-Glide.Z)/Elapsed; }
        Want=Last=Glide=To;
    }
    if (From==ESource::Coast || !bPlaced) Error=FPlace();
    else if (From!=Source || Mode!=Placing)
    {
        // Another owner takes the fighter, or the host hands it back. Start
        // from where it was drawn and let the difference fade. The turn is
        // the action's own, a roll away from the aim, and is not eased.
        Error.X=Placed.X+Vx*Elapsed-Want.X; Error.Z=Placed.Z+Vz*Elapsed-Want.Z;
        Error.Yaw=0;
    }
    Placing=Mode;
    const float Keep=FMath::Exp(-Elapsed/FMath::Max(.001f,Tuning.Settle));
    Error.X*=Keep; Error.Z*=Keep; Error.Yaw*=Keep;
    if (FMath::Square(Error.X)+FMath::Square(Error.Z)>FMath::Square(Tuning.Snap))
    {
        ++Snaps;
        Error.X=Error.Z=0;
    }
    if (FMath::Abs(Error.Yaw)>1.5f) Error.Yaw=0;
    if (From!=ESource::Caller || FMath::Abs(Error.X)+FMath::Abs(Error.Z)>.002f || FMath::Abs(Error.Yaw)>.002f)
    {
        V.X=Want.X+Error.X; V.Z=Want.Z+Error.Z; V.Yaw=Turn(Want.Yaw+Error.Yaw);
        V.Vx=Vx; V.Vz=Vz;
        // This place is final for the frame. A later advance adds nothing,
        // unless the caller asked for whole ticks to advance by itself.
        if (Tuning.bLead || From!=ESource::Head) Before(V,V.X,V.Z,V.Yaw);
        else Before(V,Last.X+Error.X,Last.Z+Error.Z,Turn(Last.Yaw+Error.Yaw));
    }
    Placed=FPlace{V.X,V.Z,V.Yaw};
    Source=From;
    bPlaced=true;
}

void FVigilGuest::Between(FPlace& Want,FPlace& Last)
{
    // The part of a tick since Head last stepped. A tick the host had
    // already spent keeps the lead it was drawn with.
    const float Part=bStall ? .999999f : FMath::Clamp(Step,0.f,.999999f);
#if VIGIL_GUEST_RENDER_TIME
    Draft.Phase=Sim.Phase; Draft.State=Sim.State; Draft.Paused=false;
    Draft.Tick=HeadTick;
    Draft.Fields.Reset();
    for (const auto& F:Ground) if (F.Kind==TEXT("column") && HeadTick>=F.Start) Draft.Fields.Add(F);
    Draft.Bodies.SetNum(1,EAllowShrinking::No);
    Draft.Bodies[0]=Head;
    Fraction(Draft,Part);
    VigilRenderTime::Advance(Draft);
    const FVigilBody& Led=Draft.Bodies[0];
    Want=FPlace{Led.X,Led.Z,Led.Yaw};
    Last=Want;
#else
    (void)Part; (void)Want; (void)Last;
#endif
}

void FVigilGuest::Exchange(FVigilFrame& Frame)
{
    FVigilBody* V=bHost ? Frame.Find(Local) : nullptr;
    if (!V) return;
    Swap(V->Action,Host.Action); Swap(V->ActionTick,Host.Start); Swap(V->FrozenUntil,Host.Frozen);
    Swap(V->Windup,Host.Windup); Swap(V->Active,Host.Active); Swap(V->Recovery,Host.Recovery);
    Swap(V->Charge,Host.Charge); Swap(V->Input.Buttons,Host.Buttons);
}
