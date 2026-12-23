#pragma once
#include "VigilAudio.Bank.inl"

namespace VigilSound
{
// A single 48 kHz transport. A silent singer advances on the same clock as
// the leader, so relighting one lamp can never restart or drift the music.
class FScore
{
    enum class EPart { Rest, Fight, Boss };
    static constexpr int Foundry = 40;
    static constexpr int Sounder = Foundry+1;
    static constexpr int Nave = Sounder+1;
    static constexpr int Hour = Nave+3;
    static constexpr int After = Hour+1;
    static constexpr int Keeper = After+1;
    static constexpr int LastMusic = Keeper+1;
    static constexpr int Total = LastMusic+4;
    static constexpr bool InSeven(int I) { return (I>=7 && I<13) || (I>=28 && I<LastMusic); }
    static constexpr bool Singer(int I) { return (I>=13 && I<25) || (I>=28 && I<Foundry); }
    static constexpr float Width[] = {0, .47f, -.56f, .04f, .57f, -.25f, .24f, -.48f, 0, .51f, -.37f, .38f};
    struct FTrack
    {
        const FTake* Audio = nullptr;
        int Period = 0, Age = 0, Divisor = 1;
        float L = 1, R = 1;
        float ToL = 1, ToR = 1, StepL = 0, StepR = 0;
        float Value = 0, Target = 0, Step = 0;
        int Remaining = 0;

        void Set(float Gain, float Seconds, float Left=1, float Right=1)
        {
            const float Want = Audio->Row.Gain * Gain;
            if (Target==Want && ToL==Left && ToR==Right) return;
            Target = Want;
            ToL=Left; ToR=Right;
            Remaining = std::max(1, Frames(Seconds));
            Step = (Target-Value)/Remaining;
            StepL=(ToL-L)/Remaining; StepR=(ToR-R)/Remaining;
        }

        void Sample(float& OutL, float& OutR)
        {
            const int Tick = Age;
            if (++Age >= Period) Age = 0;
            if (Remaining > 0)
            {
                Value += Step;
                L+=StepL; R+=StepR;
                if (--Remaining==0) { Value=Target; L=ToL; R=ToR; }
            }
            if (Value == 0) return;
            const int I = Tick/Divisor;
            const int Right = Audio->Row.Channels-1;
            const float A = Audio->Read(I), B = Audio->Read(I, Right);
            if (Divisor == 1)
            {
                OutL += A*Value*L; OutR += B*Value*R;
                return;
            }
            const int J = I+1 == static_cast<int>(Audio->Row.Length) ? 0 : I+1;
            const float Blend = static_cast<float>(Tick-I*Divisor)/Divisor;
            OutL += (A + (Audio->Read(J)-A)*Blend)*Value*L;
            OutR += (B + (Audio->Read(J, Right)-B)*Blend)*Value*R;
        }
    };

    FTrack Tracks[Total];
    EPart Current = EPart::Rest;
    EAir Air = EAir::Narthex;
    EBoss LastBoss = EBoss::Warden;
    int Age = 0, Cycle = 0;
    int Step = 0, SinceChange = 0, SafeFor = 0;
    float Drive = 0;
    bool First = true;
    int PreviousLamps = -1;
    int Restored = 0;

    int Beat() const { return Current == EPart::Rest ? 43200 : Current == EPart::Boss ? 16800 : 25200; }
    int Bar() const { return Beat()*(Current == EPart::Boss ? 7 : 4); }
    int Period() const { return Bar()*(Current == EPart::Rest ? 18 : Current == EPart::Boss ? 20 : 24); }

    // At first a single cantor sings for all twelve lamps. Each new singer
    // takes a group from an earlier one, until every lamp has its own voice.
    // A partial group follows the original choir curve. The image moves
    // towards its remaining lamps, on the same ramp as the breath.
    static void Voices(int Desks, int Lamps, float* Level, float* Shift)
    {
        // Each entry inherits from an earlier singer until its own entrance.
        // For example the second voice takes the five right-hand lamps.
        static constexpr int Parent[]={0,0,0,0,1,2,1,2,3,4,0,6};
        // Fixed gallery positions in the same left/right order as the nave.
        static constexpr float Side[]={-.48f,.48f,-.84f,0,.84f,-1,1,-.91f,0,.91f,-.56f,.56f};
        struct FGroup { int Total=0, Lit=0; float Centre=0, Light=0; };
        FGroup Group[12]{};
        for (int I=0; I<12; ++I)
        {
            int J=I;
            while (J>=Desks) J=Parent[J];
            auto& G=Group[J];
            ++G.Total; G.Centre+=Side[I];
            if (Lamps&(1<<I)) { ++G.Lit; G.Light+=Side[I]; }
        }
        for (int I=0; I<Desks; ++I)
        {
            const auto& G=Group[I];
            if (!G.Lit) continue;
            if (G.Lit==G.Total) { Level[I]=1; continue; }
            Level[I]=.18f+.82f*G.Lit/G.Total;
            Shift[I]=std::clamp(.87f*(G.Light/G.Lit-G.Centre/G.Total),-.64f,.64f);
        }
    }

    void Layers(const FListener& Ear, bool NewSection)
    {
        const int Tier = Ear.Safe ? 0 : Step;
        const int Lamps = Ear.Lamps & 4095;
        int Lit = 0;
        for (int I=0; I<12; ++I) Lit += (Lamps >> I) & 1;
        const float Glow = Lit*(1.f/12.f);
        float Gains[LastMusic]{};
        float Shift[LastMusic]{};
        if (Current == EPart::Rest)
        {
            Gains[0] = 1;
        }
        else if (Current == EPart::Fight)
        {
            // Alternate full circuits, never two full lead melodies at once.
            static constexpr float Bed[] = {1.f, 1.f, .94f, .84f, .8f};
            static constexpr float Drums[] = {0, .26f, .68f, .91f, 1.f};
            static constexpr float Pulse[] = {0, .48f, .74f, .84f, .94f};
            static constexpr float Theme[] = {0, .37f, .85f, 1.05f, 1.14f};
            const int State = std::clamp(static_cast<int>(Ear.Air)-1, 0, 2);
            const int Turn = Cycle + std::max(0, Ear.Watch-1);
            Gains[1] = Bed[Tier];
            Gains[2] = Drums[Tier];
            Gains[3] = Tier >= 2 ? Glow*(.38f+.12f*Tier) : 0.f;
            Gains[4] = Pulse[Tier];
            // First full variation belongs to the room. Later passes trade
            // across rooms with the original horn theme between variations.
            if (Turn % 2 == 0)
            {
                // Different rhythmic space for each response. Leave more
                // room around the bowed bass and the galloping hand drum.
                const int Movement=(State+Turn/2)%3;
                static constexpr float Percussion[] = {.67f,.43f,.53f};
                static constexpr float Ostinato[] = {.73f,.54f,.63f};
                Gains[2]*=Percussion[Movement];
                Gains[4]*=Ostinato[Movement];
                Gains[25+Movement]=Theme[Tier]*1.17f;
            }
            else Gains[5]=Theme[Tier]*1.12f;
            Gains[6] = Tier >= 4 ? (.4f+.32f*Glow) : 0.f;
            const int Desks = std::clamp(1 + (Ear.Watch-1)*2 + std::max(Tier-1, 0), 1, 12);
            Voices(Desks,Lamps,Gains+13,Shift+13);
            for (int I=0; I<Desks; ++I)
                Gains[13+I]*=(I==0 ? 1.25f : 1.12f)*(Tier>2 ? .86f : 1.f);
        }
        else
        {
            if (Ear.Boss != EBoss::None) LastBoss=Ear.Boss;
            const int Which=static_cast<int>(LastBoss)-1;
            const int BarIndex=Age/Bar();
            // Opening and closing call. Return the middle to the original
            // horns while each boss keeps a different rhythmic pattern.
            const bool Call=BarIndex<4 || BarIndex>=16;
            static constexpr float Weight[]={.79f,.56f,.67f,.45f,.58f,.42f,.39f,.37f};
            static constexpr float Answer[]={2.f,2.11f,1.95f,2.15f,2.03f,2.09f,1.98f,1.83f};
            static_assert(std::size(Weight)==static_cast<int>(EBoss::Keeper) && std::size(Answer)==std::size(Weight));
            const int Reply=LastBoss==EBoss::Bellfounder ? Foundry : LastBoss==EBoss::Sounder ? Sounder :
                            LastBoss==EBoss::Horologist ? Hour : LastBoss==EBoss::Keeper ? Keeper : 9+Which;
            Gains[7]=Ear.Safe ? .3f : Weight[Which]*(Call ? .89f : 1.09f);
            Gains[8]=Glow*(Ear.Safe ? .17f : Call ? .36f : (Cycle%2 ? .96f : .81f));
            Gains[Reply]=Ear.Safe ? .24f : Answer[Which]*(Call ? 1.f : .66f)*(Ear.Phase>1 ? 1.08f : 1.f);
            if (LastBoss==EBoss::Sounder)
            {
                // Keep one player at each shore on the same transport. A
                // room change crossfades parts without restarting a phrase.
                const int State=std::clamp(static_cast<int>(Ear.Air)-1,0,2);
                Gains[Nave+State]=Ear.Safe ? .12f : (Call ? 1.12f : .93f);
            }
            if (LastBoss==EBoss::Horologist && Ear.Phase>1)
            {
                // The other hand has been turning silently since bar one.
                // At the eclipse let it through on the next eighth note.
                Gains[Hour]*=.78f;
                Gains[After]=Ear.Safe ? .11f : (Call ? 1.58f : .91f);
            }
            Voices(std::clamp(Ear.Watch*2+2,1,12),Lamps,Gains+28,Shift+28);
            float Choir=Ear.Safe ? 0.f : Call ? .69f : 1.04f;
            if (LastBoss==EBoss::Horologist) Choir*=.81f;
            if (LastBoss==EBoss::Keeper)
            {
                // Leave an audible hole for every missing name. Twelve
                // independently panned parts continue even while unlit.
                Gains[8]*=.61f;
                Choir=Ear.KeeperDawn ? .86f : Ear.Safe ? 0.f : 1.23f;
            }
            for (int I=28; I<Foundry; ++I) Gains[I]*=Choir;
        }
        for (int I=0; I<LastMusic; ++I)
        {
            FTrack& V = Tracks[I];
            if (NewSection && Gains[I]>0) V.Age = 0;
            const bool Rising = Gains[I]*V.Audio->Row.Gain > V.Target;
            const float Ramp = Singer(I) ? .205f : NewSection ? (Current == EPart::Rest ? 1.42f : .35f)
                                                        : (Rising ? .32f : .67f);
            if (Singer(I))
            {
                const float Pan=std::clamp(Width[I-(I>=28 ? 28 : 13)]+Shift[I],-.84f,.84f);
                V.Set(Gains[I],Ramp,std::sqrt(.5f*(1-Pan)),std::sqrt(.5f*(1+Pan)));
            }
            else V.Set(Gains[I],Ramp,V.L,V.R);
        }
        PreviousLamps = Lamps;
    }

    void Downbeat(const FListener& Ear)
    {
        if (First || Air != Ear.Air)
        {
            Air = Ear.Air;
            for (int I=0; I<4; ++I)
                Tracks[LastMusic+I].Set(I == static_cast<int>(Air) ? 1.f : 0.f, 1.42f);
        }
        if (!Ear.Paused)
        {
            SafeFor = Ear.Safe ? std::min(10000, SafeFor+1) : 0;
            const float Goal = Ear.Safe ? 0.f : Ear.Intensity;
            Drive += (Goal-Drive)*(Goal>Drive ? .00198f : .000226f);
            static constexpr float Up[] = {.24f, .43f, .64f, .84f};
            static constexpr float Down[] = {.15f, .32f, .49f, .69f};
            SinceChange = std::min(10000, SinceChange+1);
            if (Step<4 && Drive > Up[Step]) { ++Step; SinceChange=0; }
            else if (Step>0 && Drive<Down[Step-1] && SinceChange>5400) { --Step; SinceChange=0; }
        }
        EPart Want = Ear.Safe ? EPart::Rest : Ear.Boss != EBoss::None ? EPart::Boss : EPart::Fight;
        if (Ear.Safe && !First && SafeFor<3600 && Ear.Air != EAir::Narthex) Want = Current;
        if (Want != Current && (First || Age % (Current == EPart::Rest ? Beat() : Bar()) == 0))
        {
            Current = Want;
            Age = Cycle = 0;
            // All layers, including muted ones, start on the same audio frame.
            for (int I=0; I<LastMusic; ++I)
            {
                const bool ForPart = Current==EPart::Rest ? I==0 : Current==EPart::Boss ?
                                     InSeven(I) : I>0 && !InSeven(I);
                if (ForPart) Tracks[I].Age = 0;
            }
            Layers(Ear, true);
        }
        else if (First || Age % Beat() == 0 || Ear.Lamps != PreviousLamps)
        {
            Layers(Ear, First);
        }
        First = false;
    }

public:
    bool Prepare(const FBank& Bank)
    {
        static constexpr const char* Names[Total] =
        {
            "safe_theme", "combat_bed", "combat_percussion", "combat_choir",
            "combat_ostinato", "combat_theme", "combat_tension",
            "boss_weight", "boss_crown", "answer_warden", "answer_empress", "answer_quadriga", "answer_echo",
            "cantor_01", "cantor_02", "cantor_03", "cantor_04", "cantor_05", "cantor_06",
            "cantor_07", "cantor_08", "cantor_09", "cantor_10", "cantor_11", "cantor_12",
            "movement_gallery", "movement_harbour", "movement_coals",
            "apse_01", "apse_02", "apse_03", "apse_04", "apse_05", "apse_06",
            "apse_07", "apse_08", "apse_09", "apse_10", "apse_11", "apse_12",
            "answer_bellfounder",
            "answer_sounder", "prow_gilded", "prow_drowned", "prow_burning",
            "answer_horologist", "hour_after",
            "answer_keeper",
            "air_narthex", "air_gilded", "air_drowned", "air_burning"
        };
        for (int I=0; I<Total; ++I)
        {
            FTrack& V = Tracks[I];
            V.Audio = Bank.First(Names[I]);
            if (!V.Audio || V.Audio->Row.Bus != (I>=LastMusic ? EBus::Air : EBus::Score)) return false;
            V.Divisor = Rate/static_cast<int>(V.Audio->Row.SampleRate);
            V.Period = V.Divisor*static_cast<int>(V.Audio->Row.Length);
            const int Expected = I>=LastMusic ? Rate*24 : I==0 ? 43200*4*18 :
                                 InSeven(I) ? 16800*7*20 : 25200*4*24;
            if (V.Period != Expected) return false;
            if (I>=Nave && I<Hour) V.L=V.R=.70710678f;
            if (I==After) { V.L=.6f; V.R=.8f; }
            if (Singer(I))
            {
                const float Pan = Width[I-(I>=28 ? 28 : 13)];
                V.L = std::sqrt(.5f*(1-Pan)); V.R = std::sqrt(.5f*(1+Pan));
            }
        }
        return true;
    }

    void Settle()
    {
        Step=SinceChange=SafeFor=Cycle=Restored=0;
        Drive=0;
        PreviousLamps=-1;
    }

    int Align(bool PreferBar) const
    {
        const int ToBar = (Bar()-Age%Bar())%Bar();
        if (PreferBar && ToBar < Frames(.67f)) return ToBar;
        const int ToBeat = (Beat()-Age%Beat())%Beat();
        return ToBeat < Frames(.34f) ? ToBeat : std::max(0, ToBeat-Beat()/2);
    }

    void Sample(const FListener& Ear, float& L, float& R, float& AirL, float& AirR,
                float* LastL=nullptr, float* LastR=nullptr)
    {
        if (Age % 48 == 0) Downbeat(Ear);
        // Carry just the existing singers over the cut. Their breath ends
        // before the lamp light spreads. The brass and reed stay on the
        // normal score fader. Each player advances exactly once per sample.
        if (Ear.KeeperDawn && LastBoss==EBoss::Keeper && Current==EPart::Boss &&
            LastL && LastR && Restored<Frames(1.67f))
        {
            float ChoirL=0, ChoirR=0;
            for (int I=0; I<LastMusic; ++I)
                if (I>=28 && I<Foundry) Tracks[I].Sample(ChoirL,ChoirR);
                else Tracks[I].Sample(L,R);
            const float Gain=.82f*Unit((Frames(1.67f)-Restored)/static_cast<float>(Frames(1.32f)));
            *LastL+=Gain*ChoirL;
            *LastR+=Gain*ChoirR;
            ++Restored;
        }
        else for (int I=0; I<LastMusic; ++I) Tracks[I].Sample(L, R);
        for (int I=LastMusic; I<Total; ++I) Tracks[I].Sample(AirL, AirR);
        if (++Age >= Period()) { Age=0; ++Cycle; }
    }
};
}
