// Standalone listening tests. This is an ordinary C++ program, outside UBT.
// The small fixtures below act as the read-only parts of a presentation frame.
// The director, allocator, timing, music, room, cues and mix are production code.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>
#include "../../Source/Vigil/VigilAudio.Mixer.inl"

using FName = std::string_view;
#define TEXT(x) x
struct FVigilBody
{
    int Id=1;
    FName Kind="martim";
    float X=0, Y=0, Z=0, Vx=0, Vz=0, Hp=100, MaxHp=100, Yaw=0;
    FName Action="locomotion";
    int ActionTick=0, Windup=0, Active=0, Recovery=0, FrozenUntil=0, Phase=1, Variant=0;
    FName EchoOf;
    struct FBoonList : std::vector<FName>
    {
        using std::vector<FName>::operator=;
        bool Contains(FName Id) const { return std::find(begin(),end(),Id)!=end(); }
    } Boons;
    struct
    {
        struct
        {
            FName Choice;
            const FName* Find(FName Key) const { return Key=="voice" && !Choice.empty() ? &Choice : nullptr; }
        } Look;
        FName WeaponSet;
    } Build;
    float Charge=0;
    struct { int OilCharges=2, OilRecharge=0; bool bBrine=false; } Combat;
    bool RungOut=false, Out=false;
    int DownUntil=0, RungWatch=0;
    bool Live() const { return Hp>0 && !DownUntil && !RungOut && !Out; }
};
struct FVigilField
{
    int Id=0;
    FName Kind;
    float X=0, Z=0;
    int Start=0, Until=0, Lit=0;
    float Tx=0, Tz=0;
    int By=0;
    float R=0;
    int Warn=0, End=0;
};
struct FVigilWarning
{
    int Id=0, Lands=0;
    FName Shape;
    float X=0, Z=0, Yaw=0, Length=0, Width=0, Radius=0;
    bool Red=false;
    int By=0, Tick=0, AimLockTick=0;
    FName Move{};
};
struct FVigilEvent
{
    FName Type, Kind, Move, Weight, Element, Material, Result;
    int Tick=0, By=0, Target=0, Id=0, Wave=0;
    float X=0, Z=0, Dx=0, Dz=0, Tx=0, Tz=0, Amount=0, Power=0, Radius=0, Yaw=0;
    bool Killed=false, Crit=false, On=false, Broken=false, Boss=false;
    float Damage=0;
};
struct FVigilFrame
{
    int Tick=0, LocalId=1, Watch=1, Wave=1, Until=0, NextWave=0, Lamps=4095;
    FName Phase="wave", State="gilded";
    bool Boss=false, Online=false, Paused=false, Bellfounder=false, Sounding=false, Hour=false;
    FName Practice;
    float Flood=0, Volume=1, Music=.65f, Effects=1, Ambience=.7f;
    std::vector<FVigilBody> Bodies;
    std::vector<FVigilField> Fields;
    std::vector<FVigilWarning> Warnings;
    std::vector<FVigilEvent> Events;
    struct { double X=430, Y=0; } Camera;
    struct { double Yaw=180; } View;
    FName Result;
    float DawnSeconds=-1;
    bool Keeper=false, Original=false;

    const FVigilBody* Find(int Id) const
    {
        for (const auto& B : Bodies) if (B.Id==Id) return &B;
        return nullptr;
    }
    const FVigilBody* Local() const { return Find(LocalId); }
    bool Fighting() const { return Phase=="wave" || Phase=="breath"; }
};

// The game uses VigilDawn.h. Mirror the presentation contract in the
// standalone frame without linking the renderer or engine.
namespace VigilDawn
{
bool Survivor(const FVigilFrame& F,const FVigilBody& B)
{
    const bool Hero=B.Kind=="martim" || B.Kind=="toxotes" || B.Kind=="kandelaptes" ||
        B.Kind=="varangian" || B.Kind=="spatharios" || B.Kind=="melodos" || B.Kind=="alchemist";
    return Hero && !B.Out && B.Hp>0 && !B.DownUntil && (!B.RungOut || B.RungWatch==F.Watch);
}
bool Eligible(const FVigilFrame& F)
{
    return F.Phase=="over" && F.Result=="dawn" && F.Watch>=9 && F.Watch<=(F.Original ? 9 : 12) &&
           F.Practice.empty() && F.Local() && Survivor(F,*F.Local());
}
}

#define VIGIL_AUDIO_STANDALONE 1
#include "Deck/catalogue.inl"
#include "../../Source/Vigil/VigilAudio.Director.inl"
#undef VIGIL_AUDIO_STANDALONE
#undef TEXT

namespace
{
using namespace VigilSound;
void Require(bool Pass, const char* What)
{
    if (!Pass) throw std::runtime_error(What);
}

std::vector<uint8_t> Bytes;
std::unique_ptr<FMixer> NewMixer()
{
    auto Mix=std::make_unique<FMixer>();
    Require(Mix->Prepare(Bytes.data(), Bytes.size()), "PCM directory, loops or rooms failed validation");
    return Mix;
}

void Load()
{
    std::ifstream File("../../Content/Audio/Vigil.pcm", std::ios::binary | std::ios::ate);
    Require(File.good(), "Run from Tools/Audio with Content/Audio/Vigil.pcm present");
    Bytes.resize(static_cast<size_t>(File.tellg()));
    File.seekg(0);
    File.read(reinterpret_cast<char*>(Bytes.data()), Bytes.size());
    Require(File.good(), "short bank read");
}

void Check()
{
    const auto M=NewMixer();
    std::cout << M->Bank.NumCues << " cues, " << M->Bank.NumTakes << " takes, " << Bytes.size() << " bytes\n";
    Require(M->Bank.NumCues>=318 && M->Bank.NumTakes>=1150 && Bytes.size()<252*1024*1024,
            "incomplete or oversized library");
    FBank Bad;
    Require(!Bad.Open(Bytes.data(), Bytes.size()-1), "short bank accepted");
    FPacket Q;
    for (unsigned I=0; I<FQueue::Count; ++I)
    {
        Q.Ear.Watch=I;
        Require(M->Queue.Push(Q), "short queue");
    }
    Require(!M->Queue.Push(Q), "unbounded queue");
    int Seen=0;
    M->Queue.Drain([&](const FPacket& P) { Require(Seen++==P.Ear.Watch, "queue reordered"); });
    Require(Seen==FQueue::Count, "lost frame");
    for (int I=0; I<M->Bank.NumCues; ++I)
    {
        const auto& C=M->Bank.Cues[I];
        const auto& Row=M->Bank.Takes[C.First].Row;
        Require(M->Bank.Find(Row.Name)==I, "lookup failed");
        if (C.Count<=1) continue;
        int Last=-1;
        uint32_t Drawn=0;
        for (int J=0; J<3*C.Count; ++J)
        {
            M->Live=0;
            M->Clock+=Rate*3;
            FRequest R; R.Key=I;
            M->Request(R);
            Require(M->Live && M->LastTake[I]!=Last, "repeat or missing take");
            Last=M->LastTake[I];
            if (C.Count<=32)
            {
                if (J%C.Count==0) Drawn=0;
                Require(Last>=0 && Last<C.Count && !(Drawn&(1u<<Last)), "early repeat in variation cycle");
                Drawn|=1u<<Last;
            }
        }
    }
    std::cout << "Bank, room, queue, timing and three complete variation cycles passed\n";
}
}

namespace
{
constexpr int Quantum=Rate/60;

struct FScene
{
    std::unique_ptr<FMixer> M=NewMixer();
    FDirector Director;
    FVigilFrame F;
    float Stereo[Quantum*2]{};
    int MaxLive=0;
    float Peak=0;

    FScene()
    {
        F.Bodies.reserve(64);
        Add("martim", 0, 0);
    }

    FVigilBody& Add(FName Kind, float X, float Z)
    {
        FVigilBody& B=F.Bodies.emplace_back();
        B.Id=static_cast<int>(F.Bodies.size());
        B.Kind=Kind;
        B.X=X; B.Z=Z;
        return B;
    }

    FVigilEvent& Emit(FName Type, int By=0, int Target=0)
    {
        FVigilEvent& E=F.Events.emplace_back();
        E.Type=Type; E.Tick=F.Tick; E.By=By; E.Target=Target;
        E.Boss=F.Boss; E.Wave=F.Wave;
        if (const FVigilBody* B=F.Find(Target ? Target : By))
        {
            E.X=B->X; E.Z=B->Z; E.Kind=B->Kind; E.Id=B->Id;
        }
        return E;
    }

    void Move(int Who, FName Action, int Windup=0, int Active=9, int Recovery=24)
    {
        auto& B=F.Bodies.at(Who-1);
        B.Action=Action; B.Windup=Windup; B.Active=Active; B.Recovery=Recovery;
        B.ActionTick=F.Tick;
    }

    void Hit(FName Move, FName Material, FName Weight="light", int By=1, int Target=2,
             bool Crit=false, bool Killed=false, FName Element="")
    {
        if (Killed) Emit("death", Target, Target).Material=Material;
        auto& E=Emit("hit", By, Target);
        E.Move=Move; E.Material=Material; E.Weight=Weight; E.Crit=Crit; E.Killed=Killed;
        E.Element=Element;
    }

    void Swing(FName Move, FName Weight="light", int By=1)
    {
        auto& E=Emit("swing", By); E.Move=Move; E.Weight=Weight;
    }

    void Tell(int By, FName Move, bool Red=false)
    {
        auto& E=Emit("telegraph", By, 1);
        E.Id=F.Tick*10+By; E.Move=Move;
        FVigilWarning& W=F.Warnings.emplace_back();
        W.Id=E.Id; W.Lands=F.Tick+45; W.Shape="line"; W.Red=Red;
        W.X=F.Find(By)->X; W.Z=F.Find(By)->Z; W.Length=12; W.Width=3;
    }

    void Impact(int By, FName Material, float Radius)
    {
        auto& E=Emit("impact", By);
        E.Material=Material; E.Radius=Radius;
    }

    void Loose(FName Kind, float Power, int By=1)
    {
        auto& E=Emit("loose", By);
        E.Kind=Kind; E.Power=Power;
        E.Dz=By==1 ? -1.f : 1.f;
    }

    void BreakBridle(int Head)
    {
        auto& B=F.Bodies.at(1);
        B.Variant|=1<<Head;
        auto& E=Emit("shatter", B.Id);
        E.Id=Head; E.Material=E.Element="bronze";
        E.X=B.X+((Head&1) ? 1.f : -1.f)*(Head<2 ? 1.12f : .28f);
        E.Z=B.Z+1.94f; E.Radius=1.4f;
    }

    void Advance()
    {
        Director.Update(M->Bank, F, 1.f/60, F.Tick==0, M->Queue);
        M->Render(Stereo, Quantum);
        MaxLive=std::max(MaxLive, M->Live);
        for (float A : Stereo)
        {
            Require(std::isfinite(A) && std::abs(A)<.79001f, "invalid output");
            Peak=std::max(Peak, std::abs(A));
        }
        ++F.Tick;
        F.Events.clear();
        F.Warnings.clear();
    }
};

bool MeterOnly=false;

template<class Callback>
void Take(const std::string& Name, int Ticks, Callback&& Events)
{
    FScene S;
    std::ofstream Out;
    if (!MeterOnly) Out.open(Name+".f32", std::ios::binary);
    Require(MeterOnly || Out.good(), "could not create audition");
    const auto Start=std::chrono::steady_clock::now();
    for (int T=0; T<Ticks; ++T)
    {
        Events(S,T);
        S.Advance();
        if (!MeterOnly) Out.write(reinterpret_cast<char*>(S.Stereo), sizeof(S.Stereo));
    }
    Require(MeterOnly || Out.good(), "could not save audition");
    const double Wall=std::chrono::duration<double>(std::chrono::steady_clock::now()-Start).count();
    std::cout << Name << " " << Ticks/60. << " s, " << S.MaxLive << " voices, pk " << S.Peak
              << ", " << Ticks/(60*Wall) << "x real-time" << std::endl;
}

void Weapons(FScene& S, int T)
{
    FVigilFrame& F=S.F;
    F.Music=0;
    if (T==0) S.Add("drowned_oarsman", .6f, -1.7f);
    constexpr FName Heroes[]={"martim","toxotes","kandelaptes","varangian","spatharios","melodos","alchemist"};
    constexpr FName Host[]={"drowned_oarsman","cinder_archer","lamp_moth","bronze_sentinel","gilt_hound",
                            "marble_mourner","drowned_oarsman"};
    int I=std::min(T/270,6), A=T-I*270;
    auto& P=F.Bodies[0];
    P.Kind=Heroes[I]; F.Bodies[1].Kind=Host[I];
    if (!A)
    {
        S.Move(1,"locomotion"); P.Charge=0;
        F.Bodies[1].X=(I%2 ? -1.f : 1.f)*.69f;
    }
    if (!I)
    {
        if (A==9) S.Move(1,"thrust_1",11);
        if (A==48) S.Move(1,"thrust_2",10);
        if (A==95) S.Move(1,"sweep_3",16);
        if (A==20 || A==58 || A==111)
        {
            const FName Move=A==20 ? "thrust_1" : A==58 ? "thrust_2" : "sweep_3";
            const FName W=A==111 ? "heavy" : "light";
            S.Swing(Move,W); S.Hit(Move,"water",W);
        }
        if (A==157) S.Tell(2,"oar");
        if (A==199) S.Hit("oar","bronze","perfect",2,1);
    }
    if (I==1)
    {
        if (A==13) S.Move(1,"shot_1",15);
        if (A==28) S.Loose("glass_arrow", .22f);
        if (A==38) S.Hit("shot_1","ash");
        if (A==96) S.Move(1,"charge");
        if (A>=96 && A<=153) P.Charge=Unit((A-96)/54.f);
        if (A==154) S.Move(1,"loose",8);
        if (A==162) S.Loose("glass_arrow", 1);
        if (A==179) S.Hit("loose","ash","heavy",1,2,true,true);
    }
    if (I==2)
    {
        if (A==15) S.Move(1,"ember_1",16);
        if (A==31) S.Loose("ember", .43f);
        if (A==42) S.Hit("ember_1","ash","light",1,2,false,false,"fire");
        if (A==78) S.Emit("skill",1).Move="raise_dome";
        if (A==92) F.Fields.push_back({71,"dome",.2f,0,T,T+183,0});
        if (A==108) S.Move(1,"charge");
        if (A>=108 && A<=164) P.Charge=Unit((A-108)/54.f);
        if (A==165) S.Move(1,"great_fire",9);
        if (A==174) S.Loose("great_fire", 1);
        if (A==191)
        {
            S.Hit("great_fire","ash","heavy",1,2,false,true,"fire");
            S.Emit("land",1).Kind="great_fire";
        }
    }
    if (I==3)
    {
        if (A==4) S.Move(1,"axe_1",18);
        if (A==60) S.Move(1,"axe_2",16);
        if (A==100) S.Move(1,"axe_3",22);
        if (A==22 || A==76 || A==122)
        {
            const FName Move=A==22 ? "axe_1" : A==76 ? "axe_2" : "axe_3";
            const FName W=A==122 ? "heavy" : "light";
            S.Swing(Move,W); S.Hit(Move, "bronze", W);
        }
        if (A==157) S.Emit("skill",1).Move="shipbreaker";
        if (A==201) { S.Swing("shipbreaker","heavy"); S.Hit("shipbreaker","bronze","heavy",1,2,true); }
    }
    if (I==4)
    {
        if (A==10) S.Tell(2,"pounce");
        if (A==35) S.Hit("pounce","bronze","perfect",2,1);
        if (A==57) S.Move(1,"sabre_1",8);
        if (A==80) S.Move(1,"sabre_2",9);
        if (A==107) S.Move(1,"sabre_3",12);
        if (A==65 || A==89 || A==119)
        {
            FName M=A==65 ? "sabre_1" : A==89 ? "sabre_2" : "sabre_3";
            S.Swing(M); S.Hit(M,"gold",A==119 ? "heavy" : "light",1,2,A==65);
        }
        if (A==157) S.Emit("skill",1).Move="silk_cut";
        if (A==173 || A==193 || A==213)
        {
            S.Swing("silk_cut","heavy"); S.Hit("silk_cut","gold","heavy",1,2,false,A==213);
        }
    }
    if (I==5)
    {
        if (A==3) S.Move(1,"mace_1",13);
        if (A==16) { S.Swing("mace_1"); S.Hit("mace_1","marble"); }
        if (A==50) { S.Swing("peal"); S.Hit("peal","marble","heavy"); }
        if (A==69) S.Emit("skill",1).Move="great_bell";
        if (A==107 || A==167 || A==227) S.Impact(1,"bronze",7.5f);
    }
    if (I==6)
    {
        if (A==30) S.Swing("brine");
        if (A==69 || A==102)
        {
            S.Loose("fire_jet",.67f);
            if (A==69) S.Emit("impact",1).Move="steam";
            S.Hit("jet_1","water","light",1,2,false,false,"fire");
        }
        if (A==124) { S.Move(1,"wildfire",28,144); S.Emit("skill",1).Move="wildfire"; }
        if (A>=152 && A<296 && (A-152)%12==0)
        {
            S.Swing("wildfire"); S.Hit("wildfire","water","light",1,2,false,A==284,"fire");
        }
    }
}

void Bosses(FScene& S, int T, int Which)
{
    constexpr FName Kinds[]={"chain_warden","porphyry_empress","quadriga","echo"};
    constexpr FName Moves[]={"slam","column","chariot_charge","axe_heavy"};
    constexpr FName Other[]={"sweep_low","vein","scream","shipbreaker"};
    constexpr FName Surfaces[]={"water","marble","bronze","glass"};
    const FName Attack=Moves[Which];
    auto& F=S.F;
    if (!T)
    {
        F.Watch=3+Which*3; F.Wave=2; F.Boss=true;
        auto& B=S.Add(Kinds[Which], -2.3f, -6.1f);
        if (Which==3) B.EchoOf="varangian";
        S.Emit("spawn",2);
    }
    if (T==226) S.Tell(2,Attack,true);
    if (T==284)
    {
        S.Swing(Attack,"heavy",2);
        if (Which==0) { S.Impact(2, "water", 10); F.Lamps=3767; }
        if (Which==1) S.Impact(2, "marble", 3.2f);
        if (Which==2) S.Impact(2, "bronze", 2.9f);
        if (Which==3) S.Hit("axe_heavy","bronze","perfect",2,1);
    }
    if (T==414)
    {
        F.Bodies[1].Phase=2;
        S.Emit("bossPhase",2);
    }
    if (T==496 && Which==2) S.BreakBridle(0);
    if (T==587) S.Tell(2,Other[Which]);
    if (T==635) S.Swing(Other[Which],"heavy",2);
    if (T==695) S.Hit("thrust_1",Surfaces[Which],"heavy");
}

void MusicPass(FScene& S, int T, int Which)
{
    constexpr FName Rooms[]={"gilded","drowned","burning"};
    if (T==0)
    {
        S.F.State=Rooms[Which];
        for (int I=0; I<7; ++I) S.Add("bronze_sentinel", -4.f+I*1.4f, -3.f);
        S.F.Ambience=0; S.F.Effects=0;
    }
    if (T==504) S.F.Wave=2;
    if (T==1008) { S.F.Wave=3; S.F.Bodies[0].Hp=37; }
    if (T==1720)
    {
        S.F.Wave=1; S.F.Bodies[0].Hp=90;
        S.F.Bodies.resize(2);
    }
    if (T==2050)
    {
        for (int I=0; I<8; ++I) S.Add("gilt_hound", -3.5f+I, -2.3f);
        S.F.Wave=3;
    }
}

void Lamps(FScene& S, int T)
{
    S.F.Watch=7;
    S.F.Wave=1;
    if (!T)
    {
        S.Add("lamp_moth",1,-7);
        S.Add("drowned_oarsman",-5,-5);
    }
    if (T==4*60) S.Move(2,"drink",60);
    if (T>=5*60 && T<11*60 && T%30==0)
    {
        S.F.Lamps&=~(1<<((T-300)/30));
        if (T==300) S.Impact(2,"glass",1);
    }
    if (T==14*60)
    {
        S.F.Lamps=1;
        S.Emit("death",2,2).Material="ash";
    }
    if (T==17*60) S.F.Lamps=19;
    if (T==20*60) S.F.Lamps=4095;
}

void Ring(FScene& S, int T)
{
    auto& F=S.F;
    if (!T) { F.Phase="choice"; F.State="drowned"; F.Watch=3; }
    if (T==49) S.Director.UI("tile");
    if (T==86) S.Director.UI("select");
    if (T==170) S.Director.UI("confirm");
    if (T==180)
    {
        F.Phase="over"; F.Result="rang_out"; F.Bodies[0].RungOut=true;
        S.Emit("ringOut",1);
        S.Emit("over").Result="rang_out";
    }
}

void Watch(FScene& S, int T)
{
    auto& F=S.F;
    auto& P=F.Bodies[0];
    if (!T)
    {
        F.Watch=2; F.State="burning"; F.Phase="breath"; F.Until=180;
        S.Emit("watchStart");
    }
    if (T==180)
    {
        F.Phase="wave"; F.Until=0; S.Emit("waveStart");
        S.Add("drowned_oarsman",-2,-7);
        S.Add("cinder_archer",2.5f,-9);
        S.Add("bronze_sentinel",3,-5);
        S.Add("gilt_hound",4,-4);
        S.Add("lamp_moth",-6,-6);
        S.Add("marble_mourner",0,-9);
        S.Add("drowned_oarsman",5,-5);
        for (int I=2; I<=8; ++I) S.Emit("spawn",I);
    }
    P.Vx=0; P.Vz=0;
    if (T>=117 && T<=262) P.Vz=-2.4f;
    if (T>=455 && T<515) P.Vx=3.8f;
    if (T>=570 && T<631) P.Vx=-2.8f;
    if (T>=1190 && T<1300) P.Vz=2.1f;
    P.X+=P.Vx/60; P.Z+=P.Vz/60;
    F.Camera.X=P.Z*100+430; F.Camera.Y=-P.X*100;
    if (T==260) S.Tell(2,"oar");
    if (T==300) S.Hit("oar","bronze","perfect",2,1);
    if (T==331) S.Move(1,"thrust_1",11);
    if (T==367) S.Move(1,"thrust_2",10);
    if (T==407) S.Move(1,"sweep_3",16);
    if (T==444) S.Move(1,"locomotion");
    if (T==342 || T==377 || T==423)
    {
        S.Swing(T==423 ? "sweep_3" : T==377 ? "thrust_2" : "thrust_1",T==423 ? "heavy" : "light");
        P.ActionTick+=T==423 ? 6 : 3;
        P.FrozenUntil=T+(T==423 ? 6 : 3);
        S.Hit("thrust_1","water",T==423 ? "heavy" : "light",1,2,T==342,T==423);
    }
    if (T==404) S.Tell(3,"arrow");
    if (T==444) S.Loose("cinder_arrow",.68f,3);
    if (T==492) S.Tell(5,"pounce");
    if (T==516) S.Emit("dodge",1);
    if (T==524) S.Swing("pounce","light",5);
    if (T==534) S.Emit("perfectDodge",1);
    if (T==590) S.Emit("skill",1).Move="shield_rush";
    if (T==611)
    {
        S.Swing("shield_rush","heavy"); S.Hit("shield_rush","gold","heavy",1,5);
        S.Hit("shield_rush","bronze","heavy",1,4); S.Hit("shield_rush","ash","heavy",1,3);
    }
    if (T==642) S.Move(6,"drink",60);
    if (T==693) S.Tell(7,"lament",true);
    if (T==702) { F.Lamps-=8; S.Impact(6,"glass",1); }
    if (T==738) { S.Swing("lament","heavy",7); S.Hit("lament","flesh","heavy",7,1); P.Hp=26; }
    if (T==797) S.Tell(4,"stomp",true);
    if (T==845) S.Swing("stomp","heavy",4);
    if (T==847) { P.Hp=15; S.Hit("stomp","flesh","heavy",4,1); }
    if (T==895) { S.Emit("heal",1,1).Amount=45; P.Hp=60; }
    if (T==942) S.Move(1,"charge");
    if (T>=942 && T<=999) P.Charge=Unit((T-942)/54.f);
    if (T==1000) S.Move(1,"heavy",9);
    if (T==1009) { S.Swing("heavy","heavy"); S.Hit("heavy","bronze","heavy",1,4); }
    if (T==1043) S.Emit("stagger",0,4);
    if (T==1100) S.Hit("execute","bronze","execution",1,4,false,true);
    if (T==1170) S.Move(1,"locomotion");
    if (T==1190) { S.Hit("thrust_1","ash","light",1,6,false,true); F.Lamps=4095; }
    if (T==1240) { F.Phase="breath"; F.Until=T+180; F.Wave=2; F.Bodies.resize(1); }
    if (T==1420)
    {
        F.Phase="wave"; F.Until=0; S.Emit("waveStart");
        for (int I=0; I<14; ++I)
        {
            S.Add(I%2 ? "gilt_hound" : "drowned_oarsman", -5.f+.8f*I, -3.f);
            S.Emit("spawn",I+2);
        }
    }
    if (T>=1530 && T<1885)
    {
        if ((T-1530)%78==0)
        {
            S.Tell(2,"oar"); S.Tell(3,"pounce"); S.Tell(4,"oar"); S.Tell(5,"pounce");
        }
        if ((T-1568)%78==0) S.Hit("oar","bronze","guarded",2,1);
        if ((T-1564)%78==0) S.Move(1,"sweep_3",16);
        if ((T-1580)%78==0)
        {
            S.Swing("sweep_3","heavy");
            for (int I=0; I<8; ++I) S.Hit("sweep_3",I%2 ? "gold" : "water","heavy",1,I+2,false,I<3);
        }
    }
    if (T==1913) { F.Phase="boon"; S.Emit("watchClear"); }
    if (T==1990) S.Emit("loot",1);
}

void Portrait(FScene& S, int T, int Which)
{
    static constexpr FName Names[]={"Gravel","Clear","Low"};
    auto& F=S.F;
    auto& B=F.Bodies[0];
    if (!T)
    {
        B.Build.Look.Choice=Names[Which];
        F.Music=F.Ambience=0;
        S.Add("gilt_hound", 1, -1);
    }
    if (T==15) S.Emit("skill",1).Move="peal";
    if (T>=38 && T<88) { B.Vz=-3.5f; B.Z+=B.Vz/60; }
    if (T==88) B.Vz=0;
    if (T==108) S.Hit("pounce","flesh","light",2,1);
    if (T==169) S.Emit("down",1,1);
}

void Chambers(FScene& S, int T, int Which)
{
    static constexpr FName Places[]={"gilded","gilded","drowned","burning"};
    auto& F=S.F;
    auto& P=F.Bodies[0];
    if (!T)
    {
        F.Music=0;
        F.Phase=Which==0 ? "hub" : "wave";
        F.State=Places[Which];
        S.Add("bronze_sentinel", .5f,-2.f);
    }
    if (T==120) S.Hit("thrust_1","bronze","light");
    if (T==310 && Which==2) F.Flood=.13f;
    if (T==360 && Which==3) F.Fields.push_back({55,"burning_river",0,-2,360,540,1});
    if (T>=345 && T<450 && Which)
    {
        P.Vz=-2.7f; P.Z+=P.Vz/60;
        F.Camera.X=P.Z*100+430;
    }
    if (T==450) P.Vz=0;
}

void Bridles(FScene& S, int T)
{
    auto& F=S.F;
    if (!T)
    {
        F.Watch=9; F.Wave=2; F.Boss=true; F.Music=0;
        S.Add("quadriga",0,-2.5f).Phase=2;
    }
    if (T==40 || T==174 || T==314)
    {
        S.Hit("thrust_1","bronze","light");
        S.BreakBridle(T==40 ? 0 : T==174 ? 1 : 3);
        if (T==314) S.Impact(2,"bronze",2.6f);
    }
    if (T==405) S.Tell(2,"chariot_charge",true);
    if (T==455) S.Swing("chariot_charge","heavy",2);
}

// Scripted counterpart to Drowned02. Twenty releases, including five paired
// impacts, seven kills and the flood receding. Timing follows the recorded
// cadence, not a replay of its simulation. The last two tells are a mix test.
void DrownedRange(FScene& S, int T)
{
    auto& F=S.F;
    if (!T)
    {
        F.State="drowned"; F.Flood=.14f; F.Volume=.85f;
        F.Bodies[0].Kind="toxotes";
        for (int I=0; I<7; ++I) S.Add("drowned_oarsman", I%2 ? -2.f : 2.f, -8.f-I*.55f);
    }
    auto& Archer=F.Bodies[0];
    Archer.Vx=2.7f*std::cos(.013f*T);
    Archer.X+=Archer.Vx/60;
    F.Camera.Y=-100*Archer.X;
    if (T==600) F.Flood=0;
    static constexpr int Releases[]={81,119,156,206,237,274,313,343,392,432,463,500,539,581,631,676,736,787,833,877};
    static constexpr FName Actions[]={"shot_1","shot_2","shot_3"};
    for (int I=0; I<20; ++I)
    {
        const int Age=T-Releases[I], Part=I%3, Draw=Part==2 ? 19 : 14-Part;
        if (Age==-Draw) S.Move(1,Actions[Part],Draw,3,Part==2 ? 22 : 15);
        const int Id=2+I/3;
        if (!Age)
            for (int N=0; N<1+(Part==2); ++N)
            {
                S.Loose("arrow",0);
                F.Events.back().Move=Actions[Part];
            }
        if (Age==9+I%3)
        {
            const bool Pair=Part==2 && I!=14;
            const bool Kill=Part==2 || I==19;
            if (Pair) S.Hit(Actions[Part],"water","heavy",1,Id);
            S.Hit(Actions[Part],"water",Part==2 ? "heavy" : "light",1,Id,false,Kill);
            if (Kill) F.Bodies[Id-1].Hp=0;
        }
        if (Age==20 && Archer.Action==Actions[Part]) S.Move(1,"locomotion");
    }
    if (T==905)
    {
        S.Add("bronze_sentinel",Archer.X+3,-3);
        S.Add("drowned_oarsman",Archer.X-2,-2);
    }
    if (T==930) S.Tell(10,"overhead");
    if (T==975) S.Hit("overhead","bronze","perfect",10,1);
    if (T==1020) { S.Tell(9,"stomp",true); S.Hit("shot_2","water","light",1,10); }
}

#include "checks.inl"
#include "Foundry/scenes.inl"
#include "Foundry/checks.inl"
#include "Foundry/chords.inl"
#include "Sounder/scenes.inl"
#include "Sounder/checks.inl"
#include "Armaments/scenes.inl"
#include "Armaments/checks.inl"
#include "Hour/scenes.inl"
#include "Hour/checks.inl"
#include "Deck/scenes.inl"
#include "Deck/checks.inl"
#include "Dawn/scenes.inl"
#include "Dawn/checks.inl"
#include "Keeper/scenes.inl"
#include "Keeper/checks.inl"

void Print()
{
    Take("Weapons",2020,Weapons);
    Take("RingOut",996,Ring);
    Take("Bridles",582,Bridles);
    Take("TheWatch",2270,Watch);
    Take("TwelveLamps",1512,Lamps);
    Take("Cantors",1512,[](FScene& S,int T)
    {
        Lamps(S,T);
        S.F.Phase="breath";
        S.F.Effects=S.F.Ambience=0;
    });
    for (int I=0; I<3; ++I)
        Take("Voice"+std::to_string(I),270,[I](FScene& S,int T) { Portrait(S,T,I); });
    for (int I=0; I<4; ++I)
        Take("Room"+std::to_string(I),600,[I](FScene& S,int T) { Chambers(S,T,I); });
    for (int I=0; I<4; ++I)
        Take("Boss"+std::to_string(I),882,[I](FScene& S,int T) { Bosses(S,T,I); });
    for (int I=0; I<3; ++I)
        Take("Music"+std::to_string(I),3024,[I](FScene& S,int T) { MusicPass(S,T,I); });
}
}

int main(int Count, char** Arguments)
{
    try
    {
        Load();
        Check();
        Verify();
        VerifyFoundry();
        VerifyChords();
        VerifySounder();
        VerifyArmaments();
        VerifyHour();
        VerifyDeck();
        VerifyDawn();
        VerifyKeeper();
        const std::string_view Mode=Count>1 ? Arguments[1] : "";
        MeterOnly=Mode=="--meter";
        if (Count==1 || MeterOnly) Print();
        if (Mode=="--range" || MeterOnly) Take("DrownedRange",1110,DrownedRange);
        if (Mode=="--foundry" || MeterOnly) FoundryAuditions();
        if (Mode=="--chords" || MeterOnly) ChordAuditions();
        if (Mode=="--sounder" || MeterOnly) SounderAuditions();
        if (Mode=="--armaments" || MeterOnly) ArmamentAuditions();
        if (Mode=="--hour" || MeterOnly) HourAuditions();
        if (Mode=="--deck" || MeterOnly) DeckAuditions();
        if (Mode=="--dawn" || MeterOnly) DawnAuditions();
        if (Mode=="--keeper" || MeterOnly) KeeperAuditions();
        return 0;
    }
    catch (const std::exception& Error) { std::cerr << Error.what() << '\n'; return 1; }
}
