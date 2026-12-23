#pragma once
#include <bit>
#include "VigilAudio.Room.inl"
#include "VigilAudio.Score.inl"

namespace VigilSound
{
struct FDuck
{
    float Value = 1, Target = 1, Recovery = .0001f;
    int Hold = 0;

    void Set(float Floor, float Seconds, float Release)
    {
        if (Hold > 0 && Target < Floor) return;
        Target = Floor;
        Hold = Frames(Seconds);
        Recovery = TimeConstant(Release);
    }

    float Sample()
    {
        if (Hold && --Hold == 0) Target = 1;
        Value += (Value > Target ? .0085f : Recovery)*(Target-Value);
        return Value;
    }
};

// Linked channels keep the image stable. Light compression above -16 dB,
// followed by a 1.5 ms lookahead peak limiter. The player fader is last.
struct FMaster
{
    static constexpr int Delay = 72;
    float L[Delay]{}, R[Delay]{};
    float Envelope = 0, Limiter = 1;
    int At = 0, Wait = 0;

    void Sample(float X, float Y, float Volume, float& Left, float& Right)
    {
        const float Power = (X*X+Y*Y)*.5f;
        Envelope += (Power>Envelope ? .00216f : .000121f)*(Power-Envelope);
        if (Envelope < 1.e-14f) Envelope = 0;
        const float Ratio = Envelope/.0251189f;
        const float Glue = Ratio > 1 ? 1.f/std::sqrt(std::sqrt(Ratio)) : 1.f;
        X *= Glue; Y *= Glue;
        const float Peak = std::max(std::abs(X), std::abs(Y));
        if (Peak*Limiter > .785f)
        {
            Limiter = .785f/Peak;
            Wait = Delay+1;
        }
        // A second, smaller over-ceiling peak can enter the delay while a
        // stronger one is holding gain down. Delay release past both peaks.
        else if (Peak > .785f) Wait=Delay+1;
        else if (Wait > 0) --Wait;
        else Limiter += .00022f*(1-Limiter);
        Left = std::clamp(L[At]*Limiter, -.79f, .79f)*Volume;
        Right = std::clamp(R[At]*Limiter, -.79f, .79f)*Volume;
        L[At] = X; R[At] = Y;
        At = (At+1)%Delay;
    }
};

struct FVoice
{
    const FTake* Take = nullptr;
    FRequest Cue;
    int64_t Start = 0;
    double Cursor = 0.;
    float RateNow = 1, Jitter = 1, Trim = 1, Priority = 0;
    float CurrentL = 0, CurrentR = 0, TargetL = 0, TargetR = 0;
    float LastL = 0, LastR = 0, Filter = 1, Wet = 0;
    float Fade = 1, FadeStep = 0, Damping = 1;
    float Edge = 0, Presence = 0;
    float Chest = 0, Air = 0;

    // Broad shelves on the original unvoiced breath. Preserve its timing
    // and mouth movement. No oscillator, formant sweep or added vowel.
    float Colour(float X)
    {
        Chest += .081f*(X-Chest);
        Air += .246f*(X-Air);
        if (Cue.Voice==ETimbre::Low) return .52f*X+.22f*Air+.61f*Chest;
        if (Cue.Voice==ETimbre::Clear) return 1.1f*X-.37f*Chest+.085f*(X-Air);
        const float Grain=.76f*X+.61f*(Air-Chest);
        return Grain/(1.f+.92f*std::abs(Grain));
    }
    bool Refreshed = false, EndingMusic = false;

    void Stop(float Seconds)
    {
        if (FadeStep >= 0) FadeStep = -1.f/std::max(1, Frames(Seconds));
    }

    void Place(const FListener& Ear, bool StartNow)
    {
        if (Cue.Accent==EAccent::Cowl && Ear.Hood.Spatial && !StartNow) Cue.At=Ear.Hood;
        const bool Flame=Cue.Accent==EAccent::Name || Cue.Accent==EAccent::Guide || Cue.Accent==EAccent::Wick;
        if (Flame && !StartNow) return; // Match the caption's onset bearing.
        const FPolicy& Policy = Strips[static_cast<int>(Take->Row.Bus)];
        const float Metres = Ear.Distance(Cue.At);
        const float Distance = Metres / std::max(.1f, Cue.Carry);
        const bool Bearing = Cue.Accent==EAccent::Bearing;
        const bool Shade = Cue.Accent==EAccent::Shade;
        const bool Clock = Cue.Accent==EAccent::Tooth || Cue.Accent==EAccent::Axis;
        const bool Alarm = Bearing || Shade || Clock || Cue.Accent==EAccent::Danger ||
                           Cue.Accent==EAccent::Tell || Cue.Accent==EAccent::Rim;
        const float Floor = Cue.Accent==EAccent::Danger ? .78f : Cue.Accent==EAccent::Guide ? .72f :
                            Cue.Accent==EAccent::Name ? .63f : Alarm ? .55f : 0.f;
        const float Attenuation = std::max(Floor, 1.f/(1.f+std::pow(Distance/Policy.Radius, Policy.Power)));
        const float Gain = Trim*Cue.Gain*Attenuation*Policy.Gain;
        float Pan = Ear.Pan(Cue.At);
        if (Flame && Cue.At.Spatial)
        {
            // Camera determines side. Distance stays relative to the fighter.
            const float X=Cue.At.X-Ear.EyeX, Z=Cue.At.Z-Ear.EyeZ;
            const float R=std::sqrt(X*X+Z*Z);
            Pan=R<.75f ? 0.f : .89f*(Z*Ear.ForwardX-X*Ear.ForwardZ)/R;
        }
        if (Cue.Accent==EAccent::Petal) Pan=Cue.Heading;
        if (Shade || Cue.Accent==EAccent::Needle)
        {
            // A recess can be only a step from the listener. Aim from the
            // fighter's feet on the camera axis, even on a long camera boom.
            const float Side=(Cue.At.Z-Ear.Z)*Ear.ForwardX-(Cue.At.X-Ear.X)*Ear.ForwardZ;
            const float BearingPan=.81f*Side/std::max(Shade ? 1.4f : 2.4f,Metres);
            Pan=Shade ? BearingPan : .73f*BearingPan+.27f*Pan;
        }
        if (Bearing)
        {
            // Project the signed distance to the opening onto screen right.
            // A long camera boom must not squeeze the two bearings together.
            // Crossing the lane or turning the view also moves a playing call.
            const float S=std::sin(Cue.Heading), C=std::cos(Cue.Heading);
            const float Across=(Cue.At.X-Ear.X)*C-(Cue.At.Z-Ear.Z)*S;
            const float Right=-Ear.ForwardZ*C-Ear.ForwardX*S;
            const float Side=std::copysign(Unit((std::abs(Across)-.78f)/.62f),Across);
            Pan=.79f*Right*Side;
        }
        const float Width = Take->Row.Channels == 2 ? 1.f : .5f;
        TargetL = Gain*std::sqrt(Width*(1-Pan));
        TargetR = Gain*std::sqrt(Width*(1+Pan));
        // A ranged hit carries for feedback but still loses high end in
        // the far aisle. Keep incoming warnings legible from either side.
        const float Depth = Alarm ? Distance : .4f*Distance+.6f*Metres;
        const float Cut = std::max(Alarm ? 9000.f : Flame ? 6600.f : 960.f,
                                   19800.f/(1.f + std::pow(Depth/Policy.Dull, 1.6f)));
        Filter = Cue.At.Spatial ? 1.f-std::exp(-TwoPi*Cut/Rate) : 1.f;
        Wet = Policy.Send * (Alarm || Cue.Accent==EAccent::Release ? .32f :
              Cue.At.Spatial ? 1.f+.85f*(1-Attenuation) : .78f);
        // The interruptible casting already has its own long, beating decay.
        // A light room send leaves the clapper stop clean without erasing
        // the other players' tails on the shared return.
        if (Bearing || Cue.Accent==EAccent::Bell || Cue.Accent==EAccent::Rim || Cue.Accent==EAccent::Choke)
            Wet*=.19f;
        if (Cue.Accent==EAccent::Axis) Wet=Policy.Send*1.08f;
        if (Flame) Wet=Policy.Send*.51f;
        if (Cue.Accent==EAccent::Tooth || Cue.Accent==EAccent::Hold) Wet*=.24f;
        RateNow = std::clamp(Cue.Pitch*Jitter, .55f, 1.75f)*Take->Row.SampleRate/Rate;
        if (StartNow)
        {
            CurrentL=TargetL;
            CurrentR=TargetR;
            Damping=Cue.Decay>0 ? std::exp(-1.f/(Rate*Cue.Decay)) : 1.f;
            Edge=Cue.Accent==EAccent::Release ? 1.34f : Cue.Accent==EAccent::Danger ? .96f :
                 Bearing ? .36f : Shade || Cue.Accent==EAccent::Tooth ? .32f :
                 Cue.Accent==EAccent::Tell || Cue.Accent==EAccent::Rim ? .53f : 0.f;
        }
    }

    bool Sample(float& L, float& R)
    {
        if (FadeStep != 0)
        {
            Fade += FadeStep;
            if (Fade <= 0) return false;
            if (Fade >= 1) { Fade=1; FadeStep=0; }
        }
        const int Length = static_cast<int>(Take->Row.Length);
        const int I = static_cast<int>(Cursor);
        const int J = I+1 < Length ? I+1 : Cue.Loop ? 0 : I;
        const float Fraction = static_cast<float>(Cursor - I);
        const float A = Take->Read(I);
        float SourceL = A+(Take->Read(J)-A)*Fraction;
        if (Cue.Voice!=ETimbre::None) SourceL=Colour(SourceL);
        // Lift the first flex of silk above the wooden body. Both strokes
        // of the red signal keep their edge. All three cues are mono.
        if (Edge>0)
        {
            Presence+=.206f*(SourceL-Presence);
            SourceL+=Edge*(SourceL-Presence);
            if (Cue.Accent==EAccent::Release) Edge*=.99865f;
        }
        float SourceR = SourceL;
        if (Take->Row.Channels == 2)
        {
            const float B = Take->Read(I, 1);
            SourceR = B+(Take->Read(J, 1)-B)*Fraction;
        }
        LastL += Filter*(SourceL-LastL);
        LastR += Filter*(SourceR-LastR);
        const float Slew=Cue.Accent==EAccent::Needle ? .0054f : .00136f;
        CurrentL += Slew*(TargetL-CurrentL);
        CurrentR += Slew*(TargetR-CurrentR);
        L = LastL*CurrentL*Fade;
        R = LastR*CurrentR*Fade;
        Fade *= Damping;
        Cursor += RateNow;
        if (Cursor >= Length)
        {
            if (!Cue.Loop) return false;
            Cursor -= Length;
        }
        return true;
    }
};

struct FMixer
{
    // Enter just before the A-B-A pickup. The original performance
    // resolves to D at 5.58 s. Its final ten kanun notes ring in full.
    static constexpr float SunrisePickup=3.56f;

    FBank Bank;
    FRoom Chamber, AirRoom;
    FScore Score;
    FMaster Master;
    FQueue Queue;
    FListener Ear;
    FVoice Playing[MaxVoices];
    int LastTake[MaxCues]{};
    uint32_t Unplayed[MaxCues]{};
    int64_t LastStart[MaxCues]{};
    int Live = 0;
    int64_t Clock = 0, ExecutionAt = -Rate, RingAt = -30*Rate;
    int64_t DawnFadeUntil = 0;
    uint32_t Seed = 1150;
    bool Heard = false;
    FDuck HitDuck, MusicDuck, AirDuck, WarningDuck;
    float MasterLevel=0, Effects=0, Ambience=0, Music=0, World=1, PauseMusic=1;

    bool Prepare(const uint8_t* Data, size_t Length)
    {
        if (!Bank.Open(Data, Length) || !Score.Prepare(Bank) ||
            !Chamber.Prepare(Bank) || !AirRoom.Prepare(Bank)) return false;
        std::fill_n(LastTake, MaxCues, -1);
        std::fill_n(Unplayed, MaxCues, 0u);
        std::fill_n(LastStart, MaxCues, -60*Rate);
        return Bank.Find("ring_city") >= 0 && Bank.Find("sting_ring") >= 0;
    }

    float Random()
    {
        Seed ^= Seed << 13;
        Seed ^= Seed >> 17;
        Seed ^= Seed << 5;
        return static_cast<float>(Seed >> 8)*(1.f/16777216.f);
    }

    void Accent(EAccent Kind, int Delay)
    {
        const float After = static_cast<float>(Delay)/Rate;
        switch (Kind)
        {
        case EAccent::Name: WarningDuck.Set(1.f-.18f*Ear.Effects,.195f+After,.121f); break;
        case EAccent::Bearing: WarningDuck.Set(1.f-.24f*Ear.Effects, .238f+After, .11f); break;
        case EAccent::Shade: WarningDuck.Set(1.f-.31f*Ear.Effects, .515f+After, .133f); break;
        case EAccent::Tooth: WarningDuck.Set(1.f-.24f*Ear.Effects, .085f+After, .069f); break;
        case EAccent::Axis: WarningDuck.Set(1.f-.29f*Ear.Effects, .157f+After, .142f); break;
        case EAccent::Rim:
        case EAccent::Tell: WarningDuck.Set(1.f-.19f*Ear.Effects, .104f+After, .095f); break;
        case EAccent::Danger: WarningDuck.Set(1.f-.39f*Ear.Effects, .149f+After, .136f); break;
        case EAccent::Shaft: HitDuck.Set(1.f-.065f*Ear.Effects, .038f, .087f); break;
        case EAccent::Hit: HitDuck.Set(.86f, .071f, .13f); AirDuck.Set(.76f, .42f, .29f); break;
        case EAccent::Heavy: HitDuck.Set(.59f, .102f, .165f); AirDuck.Set(.52f, .86f, .46f); break;
        case EAccent::Perfect: HitDuck.Set(.41f, .17f, .215f); AirDuck.Set(.43f, .75f, .43f); break;
        case EAccent::Execution:
            ExecutionAt = Clock;
            HitDuck.Set(.015f, .28f, .34f);
            AirDuck.Set(.08f, .34f, .38f);
            Chamber.Clear(Ear.Air == EAir::Narthex);
            AirRoom.Clear(Ear.Air == EAir::Narthex);
            break;
        case EAccent::Ring:
            RingAt = Clock;
            Chamber.Clear(Ear.Air == EAir::Narthex);
            AirRoom.Clear(Ear.Air == EAir::Narthex);
            for (int I=0; I<Live; ++I)
                if (Playing[I].Take->Row.Bus != EBus::Ending && !Playing[I].EndingMusic)
                    Playing[I].Stop(.018f);
            break;
        case EAccent::Watch: MusicDuck.Set(.43f, 2.5f+After, .65f); break;
        case EAccent::Wave: MusicDuck.Set(.63f, .92f+After, .38f); break;
        case EAccent::Clear: MusicDuck.Set(.32f, 2.57f+After, 1.06f); break;
        case EAccent::Boon: MusicDuck.Set(.56f, 1.26f+After, .78f); break;
        case EAccent::Oath: MusicDuck.Set(.42f, 2.15f+After, .9f); break;
        case EAccent::Boss: MusicDuck.Set(.28f, 2.38f+After, .53f); break;
        case EAccent::Fell: MusicDuck.Set(.08f, 5.2f, 1.6f); break;
        case EAccent::Dawn: MusicDuck.Set(0,8.68f-(Ear.Watch<12 ? SunrisePickup : 0.f),1.24f); break;
        default: break;
        }
    }

    // Draw without replacement. Even the first attack of the next round
    // must differ from the previous one. The shipping sets have <=8 takes.
    int Variation(int Key, int Count)
    {
        if (Count<2) return 0;
        const int Last=LastTake[Key];
        if (Count>32)
            return Last<0 ? static_cast<int>(Random()*Count) :
                   (Last+1+static_cast<int>(Random()*(Count-1)))%Count;
        uint32_t& Left=Unplayed[Key];
        if (!Left) Left=~uint32_t(0)>>(32-Count);
        uint32_t Choices=Left;
        if (Last>=0) Choices&=~(1u<<Last);
        int Skip=static_cast<int>(Random()*std::popcount(Choices));
        while (Skip-- > 0) Choices&=Choices-1;
        const int Pick=std::countr_zero(Choices);
        Left&=~(1u<<Pick);
        return Pick;
    }

    void Request(const FRequest& Cue)
    {
        if (Cue.Key < 0 || Cue.Key >= Bank.NumCues) return;
        const FCue& Group = Bank.Cues[Cue.Key];
        const FRow& Info = Bank.Takes[Group.First].Row;
        const EBus Bus = Info.Bus;
        const FPolicy& Policy = Strips[static_cast<int>(Bus)];
        if (!Policy.Limit || (Ear.Paused && Bus != EBus::UI)) return;
        // Once the effects fade is fully down, silent world voices must
        // not consume the next ambient take or drive a music duck. A held
        // source can rejoin on its next update as soon as the fader rises.
        if (Ear.Effects==0 && Effects==0 &&
            (Bus==EBus::Foot || Bus==EBus::Foley || Bus==EBus::Blow || Bus==EBus::Host)) return;

        int Delay = Frames(Cue.Delay);
        if (Cue.Accent >= EAccent::Watch)
            Delay += Score.Align(Cue.Accent == EAccent::Watch || Cue.Accent == EAccent::Boss);
        const int64_t Start = Clock + Delay;
        const float Distance = Ear.Distance(Cue.At)/std::max(.1f, Cue.Carry);
        const float Priority = Info.Priority + (Cue.At.Spatial ? 0.f : 1.8f) - Distance*.16f +
                               (Foreground(Cue.Accent) ? 6.f : Cue.Accent==EAccent::Release ? 3.f :
                                Cue.Accent!=EAccent::None ? .93f : 0) + .42f*Cue.Gain;
        if (!Cue.Loop && Cue.Gain/(1+std::pow(Distance/Policy.Radius, Policy.Power)) < .019f) return;
        if (!Cue.Loop && std::abs(Start-LastStart[Cue.Key]) < Frames(Info.Gap))
        {
            // Multiple snapshots can arrive in one callback. Within an onset
            // window keep the closest, most important attack irrespective of
            // packet order. An already audible take never jumps to a new spot.
            if (LastStart[Cue.Key]>=Clock)
            {
                for (int I=0; I<Live; ++I)
                {
                    FVoice& V=Playing[I];
                    if (V.Cue.Key!=Cue.Key || V.Start!=LastStart[Cue.Key] || V.FadeStep<0 ||
                        V.Cue.Loop || V.Priority>=Priority) continue;
                    V.Cue=Cue;
                    V.Start=LastStart[Cue.Key]=Start;
                    V.Priority=Priority;
                    V.Place(Ear,true);
                    Accent(Cue.Accent, Delay);
                    break;
                }
            }
            return;
        }

        int Copies = 0, Busy = 0;
        int Cheapest = -1, Oldest = -1;
        float Lowest = 1000.f;
        for (int I=0; I<Live; ++I)
        {
            FVoice& V = Playing[I];
            if (V.FadeStep < 0 || V.Take->Row.Bus != Bus) continue;
            if (Cue.Loop && V.Cue.Loop == Cue.Loop && V.Cue.Key == Cue.Key)
            {
                V.Cue = Cue;
                V.Refreshed = true;
                return;
            }
            ++Busy;
            if (V.Cue.Key == Cue.Key)
            {
                ++Copies;
                if (!V.Cue.Loop && (Oldest < 0 || V.Start < Playing[Oldest].Start)) Oldest = I;
            }
            if (V.Cue.Loop || V.EndingMusic) continue;
            if (Cue.Accent==EAccent::Name && (V.Cue.Accent==EAccent::Danger ||
                V.Cue.Accent==EAccent::Tell)) continue;
            const float Cost = V.Priority - std::clamp(static_cast<float>(Clock-V.Start)*(5.f/Rate), 0.f, 3.f);
            if (Cost < Lowest) { Lowest=Cost; Cheapest=I; }
        }
        const bool EndingMusic=Bus==EBus::Music && std::strcmp(Info.Name, "sting_ring")==0;
        const bool FirstLight=Ear.Dawn && (Cue.Accent==EAccent::Dawn || Bus==EBus::Sting);
        const int Reserve=(Bus==EBus::Ending || EndingMusic || FirstLight) ? 0 : Foreground(Cue.Accent) ? 2 :
                          Bus==EBus::UI || Bus==EBus::Host || Cue.Accent==EAccent::Release ? 4 : 6;
        if (Live>=MaxVoices-Reserve) return;
        if (Copies >= Info.Copies || Busy >= Policy.Limit)
        {
            const int Index = Copies >= Info.Copies ? Oldest : Cheapest;
            if (Index < 0 || (Copies < Info.Copies && Lowest>Priority)) return;
            Playing[Index].Stop(.009f);
        }
        if (!Cue.Loop) LastStart[Cue.Key] = Start;
        const int Pick = Variation(Cue.Key,Group.Count);
        LastTake[Cue.Key] = Pick;
        FVoice& V = Playing[Live++];
        V = FVoice{};
        V.Take = &Bank.Takes[Group.First+Pick];
        V.Cue = Cue;
        V.Start = Start;
        V.Priority = Priority;
        const bool Tuned=Cue.Accent==EAccent::Danger || Cue.Accent==EAccent::Bell ||
                         Cue.Accent==EAccent::Rim || Cue.Accent==EAccent::Bearing ||
                         Cue.Accent==EAccent::Shade || Cue.Accent==EAccent::Tooth ||
                         Cue.Accent==EAccent::Axis || Cue.Accent==EAccent::Hold;
        const float Spread=Tuned ? .004f : Cue.Voice==ETimbre::None ? Policy.Pitch : .011f;
        V.Jitter = 1.f + Spread*(2*Random()-1);
        // The bow closes precisely at tick 48 and the held fifth remains
        // in tune for as long as the listener keeps the latch.
        if (Cue.Accent==EAccent::Axis || Cue.Accent==EAccent::Hold || Cue.Accent==EAccent::Petal ||
            Cue.Accent==EAccent::Name || Cue.Accent==EAccent::Guide) V.Jitter=1.f;
        V.Trim = V.Take->Row.Gain*(1.f + Policy.Spread*(2*Random()-1));
        V.Refreshed = true;
        V.EndingMusic = EndingMusic;
        if (Cue.Accent==EAccent::Dawn && Ear.Watch<12)
        {
            // Fade into the held strings once, on the device clock. The
            // camera's skip and reduced-motion clocks never move a voice.
            const auto Intro=static_cast<uint32_t>(SunrisePickup*V.Take->Row.SampleRate+.5f);
            if (Intro<V.Take->Row.Length) V.Cursor=Intro;
            V.Fade=0;
            V.FadeStep=1.f/Frames(.225f);
        }
        if (Cue.Accent==EAccent::Petal)
        {
            // Bring up the bowl and air without the flint at the front.
            V.Fade = 0;
            V.FadeStep = 1.f/Frames(.138f/Cue.Pitch);
        }
        if (Cue.Loop)
        {
            V.Cursor = Bus == EBus::UI ? 0. : static_cast<double>(Random())*V.Take->Row.Length*.73;
            V.Fade = 0;
            V.FadeStep = 1.f/Frames(Cue.Accent==EAccent::Needle ? .006f : .054f);
        }
        V.Place(Ear, true);
        Accent(Cue.Accent, Delay);
    }

    void Accept(const FPacket& Data)
    {
        const bool Hub = Data.Ear.Air == EAir::Narthex;
        bool LeaveApse=false;
        if (Ear.Dawn && !Data.Ear.Dawn)
            for (int I=0; I<Live; ++I)
                if (Playing[I].Cue.Accent==EAccent::Dawn) { LeaveApse=true; break; }
        constexpr float Farewell=.42f;
        if (LeaveApse) DawnFadeUntil=Clock+Frames(Farewell)+FMaster::Delay;
        if (!Heard || Data.Reset || LeaveApse || Hub != (Ear.Air == EAir::Narthex))
        {
            Chamber.Clear(Hub);
            AirRoom.Clear(Hub);
            const bool KeepMorning=Hub && Clock-RingAt<Frames(12.6f);
            for (int I=0; I<Live; ++I)
            {
                FVoice& V = Playing[I];
                if (KeepMorning && (V.EndingMusic || V.Take->Row.Bus==EBus::Ending)) continue;
                if (V.Take->Row.Bus != EBus::UI) V.Stop(LeaveApse ? Farewell : .08f);
            }
            std::fill_n(LastStart, MaxCues, -60*Rate);
            if (!KeepMorning) RingAt = Clock-30*Rate;
            if (Data.Reset || Hub) Score.Settle();
            ExecutionAt = Clock-Rate;
            MusicDuck = HitDuck = AirDuck = WarningDuck = FDuck{};
            // Let the last chord end before admitting the hub instruments.
            // A second reset during travel must respect the remaining fade.
            if (Clock<DawnFadeUntil && !KeepMorning)
            {
                MusicDuck.Value=0;
                MusicDuck.Set(0,static_cast<float>(DawnFadeUntil-Clock)/Rate,.36f);
            }
        }
        if (!Ear.Dawn && Data.Ear.Dawn)
            for (int I=0; I<Live; ++I)
                if (Playing[I].Take->Row.Bus==EBus::Music) Playing[I].Stop(.125f);
        Ear = Data.Ear;
        if (!Heard)
        {
            MasterLevel = Ear.Master;
            Effects = Ear.Effects;
            Music = Ear.Music;
            Ambience = Ear.Ambience;
            Heard = true;
        }
        for (int I=0; I<Live; ++I) Playing[I].Refreshed = false;
        for (int I=0; I<Data.Count; ++I) Request(Data.Requests[I]);
        if (Data.BellStop!=EBellStop::None)
        {
            // Stop only this bell, even if window and reply share a packet.
            // Leave the hit, parry, footsteps and other warnings audible.
            // The score and all 24 singers advance through the rest.
            for (int I=0; I<Live; ++I)
            {
                const EAccent A=Playing[I].Cue.Accent;
                if (A==EAccent::Bell || A==EAccent::Rim) Playing[I].Stop(.014f);
            }
            // A normal death gets the bronze collapse and victory cadence.
            // Reserve the short rest exclusively for a successful reply.
            if (Data.BellStop==EBellStop::Interrupt && Ear.Effects>0)
            {
                MusicDuck.Set(1.f-.95f*Ear.Effects, .43f, .205f);
                AirDuck.Set(1.f-.85f*Ear.Effects, .34f, .21f);
            }
        }
        for (int I=0; I<Live; ++I)
        {
            FVoice& V = Playing[I];
            if ((V.Cue.Accent==EAccent::Guide && !Ear.Guiding) ||
                (V.Cue.Accent==EAccent::Wick && !Ear.LooseName)) V.Stop(.024f);
            if ((V.Cue.Loop && !V.Refreshed) || (Ear.Paused && V.Take->Row.Bus != EBus::UI))
                V.Stop(V.Cue.Accent==EAccent::Needle || V.Cue.Accent==EAccent::Hold ? .013f :
                       V.Cue.Loop ? .071f : .045f);
            else if (V.Cue.At.Spatial || V.Cue.Loop) V.Place(Ear, false);
        }
    }

    static void Smooth(float& Level, float Goal)
    {
        Level+=.0017f*(Goal-Level);
        if (std::abs(Level-Goal)<.000019f) Level=Goal;
    }

    void Render(float* Out, int FramesToWrite)
    {
        Queue.Drain([this](const FPacket& Data) { Accept(Data); });
        if (!Heard)
        {
            std::fill_n(Out, FramesToWrite*2, 0.f);
            return;
        }
        for (int Frame=0; Frame<FramesToWrite; ++Frame, ++Clock)
        {
            float L=0, R=0, Send=0, UiL=0, UiR=0;
            float StingerL=0, StingerR=0, CityL=0, CityR=0;
            float ScoreL=0, ScoreR=0, AirL=0, AirR=0;
            float BedL=0, BedR=0, AirSend=0;
            const int64_t Ring = Clock - RingAt;
            const int64_t Cut = Clock - ExecutionAt;
            const float Background = Unit(static_cast<float>(Ring-Frames(9.86f))/Frames(2.6f));
            const float Return = std::min(1.f, static_cast<float>(Ring)/Frames(.022f));
            const float RingGate = 1.f - Return + Background;
            const float ButtonGate = 1.f - Return + Unit(static_cast<float>(Ring-Frames(2.24f))/Frames(.17f));
            const float Breath = 1.f - Unit(static_cast<float>(Cut)/Frames(.008f))
                                     + Unit(static_cast<float>(Cut-Frames(.043f))/Frames(.004f));
            const float TailGate = Unit(static_cast<float>(Cut-Frames(.185f))/Frames(.146f));
            const float DuckAir = AirDuck.Sample();
            const float Warning = WarningDuck.Sample();

            for (int I=0; I<Live; )
            {
                FVoice& V = Playing[I];
                if (V.Start > Clock)
                {
                    if (V.FadeStep < 0) Playing[I] = Playing[--Live];
                    else ++I;
                    continue;
                }
                float A=0, B=0;
                const bool Continues = V.Sample(A, B);
                const EBus Bus = V.Take->Row.Bus;
                if (Bus == EBus::Ending)
                {
                    CityL += A;
                    CityR += B;
                }
                else if (Bus == EBus::Music)
                {
                    // The original wake-up bells and strings enter after
                    // the new wooden strike. Keep the gap genuinely empty.
                    const float Gain = V.EndingMusic ?
                        Unit(static_cast<float>(Ring-Frames(2.95f))/Frames(.37f))*.71f : RingGate;
                    StingerL += Gain*A;
                    StingerR += Gain*B;
                }
                else if (Bus == EBus::UI)
                {
                    const float Gate=V.Cue.Loop ? RingGate : ButtonGate;
                    UiL += Gate*A;
                    UiR += Gate*B;
                }
                else if (Bus == EBus::Ambient)
                {
                    BedL += A;
                    BedR += B;
                    AirSend += (A+B)*.5f*V.Wet;
                }
                else
                {
                    if (Bus==EBus::Blow && !Foreground(V.Cue.Accent))
                    {
                        const float Gain=.32f+.68f*Warning;
                        A*=Gain; B*=Gain;
                    }
                    L += A;
                    R += B;
                    Send += (A+B)*.5f*V.Wet;
                }
                if (!Continues) Playing[I] = Playing[--Live];
                else ++I;
            }

            // Separate returns keep tails attached to their own player
            // faders. The second convolver sleeps between ambient spots.
            float WL, WR, AL, AR;
            Chamber.Sample(Send*TailGate*RingGate, WL, WR);
            AirRoom.Sample(AirSend*TailGate*RingGate, AL, AR);
            Score.Sample(Ear, ScoreL, ScoreR, AirL, AirR, &StingerL, &StingerR);
            Smooth(MasterLevel,Ear.Master);
            Smooth(Effects,Ear.Effects);
            Smooth(Ambience,Ear.Ambience);
            Smooth(Music,Ear.Music);
            World += .00063f*((Ear.Paused ? 0.f : 1.f)-World);
            PauseMusic += .00016f*((Ear.Paused ? .29f : 1.f)-PauseMusic);
            // Overlapping tells and blows share one dip in the score. Feet,
            // controls and the parry itself stay at their original level.
            const float ScoreGain = std::min(HitDuck.Sample(),Warning)*MusicDuck.Sample()*RingGate*Breath;
            const float Orchestra = 1.34f*Music*PauseMusic;
            const float RoomGain = World*RingGate*Breath;
            const float Bed = Ambience*std::min(DuckAir,Warning);
            L = RoomGain*(Effects*(L+WL*TailGate)+Bed*(BedL+AL*TailGate+1.28f*AirL))
                + Effects*(UiL*Breath+CityL) + Orchestra*(ScoreL*ScoreGain+StingerL*Breath);
            R = RoomGain*(Effects*(R+WR*TailGate)+Bed*(BedR+AR*TailGate+1.28f*AirR))
                + Effects*(UiR*Breath+CityR) + Orchestra*(ScoreR*ScoreGain+StingerR*Breath);
            Master.Sample(L, R, MasterLevel, Out[Frame*2], Out[Frame*2+1]);
        }
    }
};
}
