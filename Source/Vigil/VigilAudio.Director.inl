#pragma once
#include "VigilAudio.Bank.inl"
#ifndef VIGIL_AUDIO_STANDALONE
#include "VigilDeck.h"
#include "VigilDawn.h"
#endif

namespace VigilSound
{
enum class EBody : uint8_t
{
    Spear, Bow, Staff, Axe, Sabre, Mace, Lance, Oar, Archer, Hound, Sentinel, Moth,
    Mourner, Warden, Empress, Quadriga, Echo, Bellfounder, Sounder, Horologist, Keeper, Post, Unknown
};

struct FIdentity
{
    const char* Dry;
    const char* Gear;
    const char* Tell;
    const char* Rise;
    float Top, Reach, Pitch;
};
constexpr FIdentity Identities[] =
{
    {"step_marble_boot",   "armour",    nullptr, nullptr, 5.4f, 12, .95f},
    {"step_marble_soft",   "quiver",    nullptr, nullptr, 5.8f, 11, 1.08f},
    {"step_marble_soft",   "staff_tap", nullptr, nullptr, 5.2f, 11, 1},
    {"step_marble_boot",   "armour",    nullptr, nullptr, 4.9f, 13, .97f},
    {"step_marble_soft",   "cloth",     nullptr, nullptr, 6.1f, 11, 1.02f},
    {"step_marble_boot",   "staff_tap", nullptr, nullptr, 5.1f, 12, 1.04f},
    {"step_marble_boot",   "valve",     nullptr, nullptr, 5.55f,12, .93f},
    {"step_marble_bare",   nullptr, "warn_drowned",  "rise_water",    2.3f, 12, 1},
    {"step_marble_sandal", nullptr, "warn_archer",   "rise_ash",      2.8f, 11, 1},
    {"step_marble_paw",    nullptr, "warn_hound",    "rise_gold",     5.2f, 12, 1},
    {"step_marble_bronze", nullptr, "warn_sentinel", "rise_bronze",   1.9f, 18, 1},
    {nullptr, nullptr, "warn_moth",    "rise_moth",    3.6f, 11, 1},
    {nullptr, nullptr, "warn_mourner", "rise_mourner", 3.1f, 12, 1},
    {"step_marble_giant",  "chain_drag", "warn_warden", "boss_wake",  2.4f, 26, 1},
    {nullptr, nullptr, "warn_empress", "porphyry", 2.65f, 22, 1},
    {"hoof", nullptr, "warn_quadriga", "chariot", 3.05f, 26, 1},
    {"step_marble_soft", nullptr, "warn_echo", "looking_glass", 4.8f, 20, 1},
    {"step_marble_giant", "foundry_yoke", "warn_foundry_toll", "foundry_rise", 2.4f, 26, .89f},
    {nullptr, nullptr, "warn_sounder_scull", "sounder_rise", 2.4f, 24, 1},
    {"hour_heel", nullptr, "warn_hour_sweep", "hour_rise", 2.35f, 25, 1},
    {"keeper_sole", nullptr, "warn_keeper_sweep", nullptr, 2.4f, 25, 1},
    {nullptr, nullptr, nullptr, nullptr, 1, 1, 1},
    {nullptr, nullptr, nullptr, nullptr, 1, 1, 1}
};
static_assert(std::size(Identities)==static_cast<int>(EBody::Unknown)+1);

inline EBody BodyOf(FName Kind)
{
    static const FName Kinds[] =
    {
        TEXT("martim"), TEXT("toxotes"), TEXT("kandelaptes"), TEXT("varangian"),
        TEXT("spatharios"), TEXT("melodos"), TEXT("alchemist"), TEXT("drowned_oarsman"),
        TEXT("cinder_archer"), TEXT("gilt_hound"), TEXT("bronze_sentinel"), TEXT("lamp_moth"),
        TEXT("marble_mourner"), TEXT("chain_warden"), TEXT("porphyry_empress"), TEXT("quadriga"), TEXT("echo"),
        TEXT("bellfounder"), TEXT("sounder"), TEXT("horologist"), TEXT("keeper"), TEXT("practice_post")
    };
    static_assert(std::size(Kinds)==static_cast<int>(EBody::Unknown));
    for (int I=0; I<static_cast<int>(EBody::Unknown); ++I)
        if (Kind == Kinds[I]) return static_cast<EBody>(I);
    return EBody::Unknown;
}

inline const FIdentity& Identity(EBody Kind) { return Identities[static_cast<int>(Kind)]; }
inline bool Hero(EBody Kind) { return Kind <= EBody::Lance; }
inline bool Boss(EBody Kind) { return Kind >= EBody::Warden && Kind <= EBody::Keeper; }
enum class EGrip : uint8_t { Original, Mattock, Crossbow, Codex };

inline EGrip GripOf(const FVigilBody* B)
{
    if (B)
    {
        const FName Kind=B->Kind==TEXT("echo") ? B->EchoOf : B->Kind;
        const FName Set=B->Build.WeaponSet;
        if (Kind==TEXT("martim") && Set==TEXT("mattock")) return EGrip::Mattock;
        if (Kind==TEXT("toxotes") && Set==TEXT("crossbow")) return EGrip::Crossbow;
        if (Kind==TEXT("kandelaptes") && Set==TEXT("codex")) return EGrip::Codex;
    }
    return EGrip::Original;
}
inline FPoint Point(const FVigilBody& B) { return {B.X, B.Z}; }
inline bool HandSweep(FName Move) { return Move==TEXT("hour_sweep") || Move==TEXT("hour_return"); }
inline bool SideStroke(FName Move)
{
    return Move==TEXT("sounder_port") || Move==TEXT("sounder_starboard");
}

inline FPoint FromHull(const FVigilBody& B, float Yaw, float Across, float Ahead)
{
    const float X=std::sin(Yaw), Z=std::cos(Yaw);
    return {B.X+Ahead*X+Across*Z, B.Z+Ahead*Z-Across*X};
}
inline bool LooseHorse(int Variant)
{
    const int Heads=Variant&15;
    const int Others=Heads&(Heads-1);
    return (Others&(Others-1))!=0;
}

struct FMaterial
{
    const char* Light;
    const char* Heavy;
    const char* Fleck;
    const char* Death;
    bool Water = false, Wood = false;
};

inline const FMaterial& Matter(FName Name, EBody Body = EBody::Unknown)
{
    static constexpr FMaterial Materials[] =
    {
        {"hit_flesh_light",  "hit_flesh_heavy",  "fleck_flesh",  "death_flesh"},
        {"hit_water_light",  "hit_water_heavy",  "fleck_water",  "death_water", true},
        {"hit_ash_light",    "hit_ash_heavy",    "fleck_ash",    "death_ash"},
        {"hit_gold_light",   "hit_gold_heavy",   "fleck_gold",   "death_gold"},
        {"hit_bronze_light", "hit_bronze_heavy", "fleck_bronze", "death_bronze"},
        {"hit_marble_light", "hit_marble_heavy", "fleck_marble", "death_marble"},
        {"hit_glass_light",  "hit_glass_heavy",  "fleck_glass",  "death_glass"},
        {"hit_wood_light",   "hit_wood_heavy",   "fleck_wood",   "fleck_wood", false, true},
        {"sounder_shell_light", "sounder_shell_heavy", "sounder_shiver", "sounder_sink"},
        {"hour_light", "hour_heavy", "fleck_glass", "hour_fall"},
        {"keeper_light", "keeper_heavy", "fleck_ash", "keeper_fall"}
    };
    // Water is the pilot's element. A weapon reaches the bronze skin of
    // the prow, while the oars strike wood and water at their separate tips.
    if (Body==EBody::Sounder) return Materials[8];
    if (Body==EBody::Horologist) return Materials[9];
    if (Body==EBody::Keeper) return Materials[10];
    if (Name==TEXT("wood") || Body==EBody::Post) return Materials[7];
    if (Name==TEXT("water")) return Materials[1];
    if (Name==TEXT("ash")) return Materials[2];
    if (Name==TEXT("gold")) return Materials[3];
    if (Name==TEXT("bronze")) return Materials[4];
    if (Name==TEXT("marble")) return Materials[5];
    if (Name==TEXT("glass")) return Materials[6];
    if (Name==TEXT("flesh")) return Materials[0];
    if (Body==EBody::Oar || Body==EBody::Warden) return Materials[1];
    if (Body==EBody::Archer || Body==EBody::Moth) return Materials[2];
    if (Body==EBody::Hound) return Materials[3];
    if (Body==EBody::Sentinel || Body==EBody::Quadriga || Body==EBody::Bellfounder) return Materials[4];
    if (Body==EBody::Mourner || Body==EBody::Empress) return Materials[5];
    return Materials[Body==EBody::Echo ? 6 : 0];
}

inline ETimbre VoiceFor(const FVigilBody* B, EBody Kind)
{
    if (!Hero(Kind)) return ETimbre::None;
    if (B)
    {
        if (const auto* Choice=B->Build.Look.Find(TEXT("voice")))
        {
            if (*Choice==TEXT("Low")) return ETimbre::Low;
            if (*Choice==TEXT("Clear")) return ETimbre::Clear;
            if (*Choice==TEXT("Gravel")) return ETimbre::Gravel;
        }
    }
    if (Kind==EBody::Spear) return ETimbre::Gravel;
    if (Kind==EBody::Staff || Kind==EBody::Axe || Kind==EBody::Lance) return ETimbre::Low;
    return ETimbre::Clear;
}

struct FPerformer
{
    int Id = -1, Seen = -1, Step = -100, Scuff = -100, Gear = -100, Strides = 0;
    int Hit = -100, Struck = 0, Hurt = -500, Told = -100, Volley = -100;
    int ActionTick = -1, Miss = -1, Approach = -100;
    int LastEffort = -200, Efforts = 0, Heat = -200;
    int BreakTick = -1, Breaks = 0;
    int Starfall = -100, Pane = -100, ShardHit = -100, ShardLand = -100;
    int DrawWater = -100, RingTell = -100, Pulse = -100, Cool = -200;
    int Port = -100, Starboard = -100, Planted = -1;
    int BoltHit = -100, ScriptHit = -100, ReturnFan = -100, PageHit = -100;
    int FlightHit = -100, FlightStruck = 0;
    int Crank = -1, Latch = -100, Floor = -100, PageFire = -100, Release = -100;
    int HourCall = -1, HourContact = -1, HourSwing = -1, HourJam = -1, Eclipse = -1;
    int Pump = -100, Jet = -100, Splash = -100, Thin = -100;
    static constexpr int NumDeckActions=9;
    int LastProc[NumDeckActions]{};
    int OilCount = -1, OilDue = 0, LastOil = -1;
    float X = 0, Z = 0, Height = 0, Vx = 0, Vz = 0, Distance = 0;
    FName Action;
    bool Full = false;
};

class FDirector
{
    const FBank* Bank = nullptr;
    FPacket Packet;
    FPerformer Performers[64];
    int Tick = 0, LastTick = -1, Serial = 0, LocalId = -1, FocusId = -1, CountIn = 0, Lamps = -1;
    int Anchor = 0, LastEmber = -100, LastRing = -600;
    int Soloist = -1, SoloWatch = 0;
    FPoint JamAt;
    int JamTick = -1;
    int ArmedUI[8]{}, PendingUI = 0;
    float FootBudget = 3, TellBudget = 3, RoomTime = 3;
    bool WasFlooded = false, WasRung = false, RetryReset = false, PendingRing = false;
    uint32_t Noise = 2027;
    struct FSpot { int Id = -1, Last = -1; };
    FSpot Spots[48];

    float Random()
    {
        Noise ^= Noise << 13; Noise ^= Noise >> 17; Noise ^= Noise << 5;
        return static_cast<float>(Noise >> 8)*(1.f/16777216.f);
    }

    void Play(const char* Name, FPoint At = {}, float Gain=1, float Pitch=1,
              float Delay=0, float Carry=1, EAccent Accent=EAccent::None, float Decay=0)
    {
        if (Name) Packet.Add(Bank->Find(Name), At, Gain, Pitch, Delay, Carry, 0, Accent, ETimbre::None, Decay);
    }

    void Loop(int Id, const char* Name, FPoint At, float Gain=1, float Pitch=1, float Carry=1)
    {
        Packet.Add(Bank->Find(Name), At, Gain, Pitch, 0, Carry, Id);
    }

    FPerformer& Person(int Id)
    {
        FPerformer* Spare = &Performers[0];
        for (FPerformer& P : Performers)
        {
            if (P.Id == Id) return P;
            if (P.Seen < Spare->Seen) Spare = &P;
        }
        *Spare = FPerformer{};
        Spare->Id = Id;
        Spare->Seen = Serial;
        return *Spare;
    }

    void Breath(const char* Name, const FVigilBody* B, EBody Kind, FPoint At, float Gain, float Delay=0)
    {
        const ETimbre Voice=VoiceFor(B, Kind);
        if (Voice==ETimbre::None) return;
        const float Pitch=1.f+.32f*(Identity(Kind).Pitch-1.f) +
            (Voice==ETimbre::Clear ? .024f : Voice==ETimbre::Low ? -.033f : -.012f);
        Packet.Add(Bank->Find(Name), At, Gain, Pitch, Delay, 1, 0, EAccent::None, Voice);
    }

    void Effort(const FVigilBody* B, EBody Kind, FPoint At)
    {
        if (!Hero(Kind) || !B) return;
        FPerformer& P=Person(B->Id);
        if ((P.Efforts++%3) || Tick-P.LastEffort<95) return;
        P.LastEffort=Tick;
        Breath("breath_effort", B, Kind, At, At.Spatial ? .54f : 1.05f, .032f);
    }

    static bool QuickShot(FName Move)
    {
        return Move==TEXT("shot_1") || Move==TEXT("shot_2") || Move==TEXT("shot_3");
    }

    static bool GlassVolley(FName Move)
    {
        return Move==TEXT("starfall") || Move==TEXT("clear_pane");
    }

    static bool Mattock(FName M)
    {
        return M==TEXT("mattock_1") || M==TEXT("mattock_2") || M==TEXT("mattock_3") || M==TEXT("mattock_heavy");
    }

    static bool Bolt(FName M)
    {
        return M==TEXT("bolt_1") || M==TEXT("bolt_2") || M==TEXT("bolt_3") ||
               M==TEXT("quarrel") || M==TEXT("pinning_roll");
    }

    static bool Script(FName M)
    {
        return M==TEXT("glyph_1") || M==TEXT("glyph_2") || M==TEXT("glyph_3") || M==TEXT("palimpsest");
    }

    static const char* GripVoice(EGrip Grip)
    {
        return Grip==EGrip::Mattock ? "mattock_haft" :
               Grip==EGrip::Crossbow ? "bolt_stock" : "codex_clasp";
    }

    // Colour the real contact independently of the victim's material.
    // Shared E/R attacks retain their original voices. Only executions
    // inherit the actual weapon when the move itself is generic.
    bool WeaponContact(FName M, EGrip Grip, FPoint At, float Gain, float Delay, float Carry)
    {
        const bool Execute=M==TEXT("execute");
        if (Mattock(M) || (Execute && Grip==EGrip::Mattock))
            Play("mattock_toe", At, Gain*(M==TEXT("mattock_heavy") ? .64f : .91f),
                 M==TEXT("mattock_2") ? 1.09f : M==TEXT("mattock_1") ? .98f : .87f, Delay, Carry);
        else if (Bolt(M) || (Execute && Grip==EGrip::Crossbow))
        {
            Play("bolt_socket", At, Gain, M==TEXT("quarrel") ? .82f : M==TEXT("bolt_2") ? 1.12f : 1, Delay, Carry);
            if (M==TEXT("pinning_roll")) Play("wire", At, Gain*2.04f, .92f, Delay+.056f, Carry);
            if (M==TEXT("quarrel")) Play("fleck_glass", At, Gain*.84f, .89f, Delay+.012f, Carry);
        }
        else if (Script(M) || (Execute && Grip==EGrip::Codex))
        {
            const bool Large=Execute || M==TEXT("palimpsest");
            Play("codex_shatter", At, Gain*(Large ? .91f : .73f), Large ? .86f : 1.11f, Delay, Carry,
                 EAccent::None, Large ? .12f : .049f);
            if (M==TEXT("glyph_3")) Play("ember", At, Gain*.92f, 1.17f, Delay+.025f, Carry);
        }
        else if (M==TEXT("shoulder_break"))
        {
            Play("mattock_haft", At, Gain*.85f, .75f, Delay, Carry);
            Play("armour", At, Gain, .81f, Delay+.026f, Carry);
        }
        else if (M==TEXT("mattock_check") || M==TEXT("stock_strike") || M==TEXT("folio_check"))
            Play(M==TEXT("mattock_check") ? "mattock_haft" : M==TEXT("stock_strike") ? "bolt_stock" : "codex_clasp",
                 At, Gain, 1.05f, Delay, Carry);
        else return false;
        return true;
    }

    void Strike(const FVigilEvent& E, EBody Actor, EBody Victim, const FVigilBody* Target, EGrip Grip, bool Cut)
    {
        const bool Mine = E.By == FocusId, Taken = E.Target == FocusId;
        const FPoint At = Taken ? FPoint{} : FPoint(E.X, E.Z);
        const bool Close = Mine || Taken;
        FPerformer& Source = Person(E.By);
        const bool Shard=GlassVolley(E.Move) || (Grip==EGrip::Codex && E.Move==TEXT("glass_shard"));
        const bool Page=E.Move==TEXT("illuminate");
        const bool Extra=Shard || Page || E.Move==TEXT("water_echo") || E.Move==TEXT("undertow_echo");
        if (Bolt(E.Move)) Source.BoltHit=E.Tick;
        if (Script(E.Move)) Source.ScriptHit=E.Tick;
        // A delayed ring or projectile may connect during the next swing.
        // Leave that swing's contact count and miss confirmation intact.
        int Index=0;
        if (Bolt(E.Move) || Script(E.Move))
        {
            // A piercing projectile can still be in flight when its owner
            // starts the next close check. It cannot confirm that swing.
            if (E.Tick-Source.FlightHit>3 || E.Tick<Source.FlightHit) Source.FlightStruck=0;
            Source.FlightHit=E.Tick;
            Index=Source.FlightStruck++;
        }
        else if (!Extra)
        {
            Source.Miss = -1;
            if (E.Tick-Source.Hit>3 || E.Tick<Source.Hit) Source.Struck=0;
            Source.Hit=E.Tick;
            Index=Source.Struck++;
        }
        const bool Execution = E.Weight==TEXT("execution");
        if (Index > 2 && !Taken && !Execution) return;
        const bool Heavy = E.Weight==TEXT("heavy") || Execution;
        const float Gain = (Close ? 1.f : .57f)*(E.Crit ? 1.075f : 1.f);
        const float Carry = Mine ? 1.7f : 1.f;
        const FMaterial& Surface = Matter(E.Material, Victim);
        if (E.Weight==TEXT("perfect") || E.Weight==TEXT("guarded"))
        {
            const bool Perfect = E.Weight==TEXT("perfect");
            const char* Guard = Perfect ? "perfect_guard" : Victim==EBody::Staff ? "hit_glass_heavy" : "guard";
            const EGrip Guarding=GripOf(Target);
            const bool NewGrip=Guarding!=EGrip::Original;
            Play(Guard, At, Gain*(NewGrip && !Perfect ? .54f : 1.f), 1, 0, Carry,
                 Taken && Perfect ? EAccent::Perfect : EAccent::None);
            if (NewGrip)
                Play(GripVoice(Guarding), At, Gain*(Perfect ? .5f : .98f), .91f, Perfect ? .028f : .002f, Carry);
            if (Victim==EBody::Sabre) Play("mirror_guard", At, Gain*.62f, 1, .012f);
            if (Victim==EBody::Staff && Perfect && !NewGrip) Play("fleck_glass", At, Gain, 1, .016f);
            if (Victim==EBody::Mace) Play("mace_edge", At, Gain*.58f, 1, .007f);
            if (Perfect) Play("thump", At, Gain*.47f, .94f, .009f);
            return;
        }
        if (Extra)
        {
            // A ring has one wet impact, even when four targets are caught.
            // Real guards above and damage to the listener stay foregrounded.
            if (Taken)
                Play("contact_light", At, .69f, Shard ? 1.19f : .88f, 0, 1,
                     Packet.Ear.Effects>0 ? EAccent::Hit : EAccent::None);
            if (Shard && E.Tick-Source.ShardHit>=6)
            {
                Source.ShardHit=E.Tick;
                Play(Surface.Wood ? "hit_wood_glint" : Surface.Fleck, At,
                     Gain*(Surface.Wood ? .63f : 1.07f), 1.14f, .003f, Carry, EAccent::None, .094f);
            }
            if (Page && Source.PageHit!=E.Tick)
            {
                Source.PageHit=E.Tick;
                Play(Surface.Wood ? "hit_wood_fire" : Surface.Fleck, At, Gain*.83f, .96f, .007f, Carry);
            }
            return;
        }
        const bool Fire = E.Element==TEXT("fire");
        if (E.Move==TEXT("wildfire") && !Taken && !E.Killed)
        {
            // Continuous pressure already has a sustained flame. Twelve
            // material cracks per target would turn the jet into a volley.
            if (!Index && Tick-Source.Heat>=31)
            {
                Source.Heat=Tick;
                Play(Surface.Wood ? "hit_wood_fire" : Surface.Fleck, At, Gain*.52f, .81f, .012f, Carry);
            }
            return;
        }
        const bool Pulse = E.Move==TEXT("wildfire") || E.Move==TEXT("rain") || E.Move==TEXT("great_bell");
        const bool Shaft = Bolt(E.Move) || (Actor==EBody::Bow && (QuickShot(E.Move) || E.Move==TEXT("loose") ||
                           E.Move==TEXT("roll_shot") || E.Move==TEXT("arrow")));
        const bool Second = E.Move==TEXT("shot_2");
        const float Accent = Gain*(Pulse ? .62f : 1.f);
        const float Weight = Index == 0 ? 1.f : Index == 1 ? .57f : .38f;
        const float Delay = Execution && Close ? .049f : 0.f;
        if (Index == 0 || Execution || Taken)
        {
            if (Execution)
            {
                Play("execution", At, Gain*.9f, 1, Delay, Carry, Close ? EAccent::Execution : EAccent::None);
                Play("thump", At, Gain*.89f, .83f, Delay+.006f, Carry);
                Play("critical", At, Gain*.83f, .89f, Delay+.022f, Carry);
            }
            else if (!Pulse)
            {
                const float Contact = Surface.Wood ? (Shaft ? .27f : .44f) :
                                      Taken ? .77f : Fire ? .44f : Shaft ? (Heavy ? .57f : .51f) :
                                      Actor==EBody::Sabre ? .53f : Actor==EBody::Mace ? .66f : .77f;
                Play(Heavy ? "contact_heavy" : "contact_light", At, Accent*Contact,
                     E.Crit ? 1.055f : Shaft ? .92f : 1.f, 0, Carry,
                     !Close ? EAccent::None : Heavy ? EAccent::Heavy : Shaft && Mine ? EAccent::Shaft : EAccent::Hit);
                if (Heavy || Taken)
                    Play("thump", At, Accent*(Surface.Wood ? .42f : Heavy ? (Shaft && Mine ? .56f : .92f) : .29f),
                         Heavy ? .92f : 1.08f, .006f, Carry);
                if (E.Crit) Play("critical", At, Accent*.82f, Cut ? 1.125f : 1.f, .021f, Carry);
            }
            if (Hero(Actor) && !Pulse &&
                !WeaponContact(E.Move, Grip, At, Accent*(Surface.Wood ? .9f : 1.f), Delay+.002f, Carry))
            {
                static constexpr const char* Edges[] =
                    {"spear_edge","arrow_wood","staff_wick","axe_edge","sabre_edge","mace_edge","fleck_ash"};
                static constexpr float Colour[] = {1.07f,1.28f,1.17f,.99f,1.31f,1.14f,1.03f};
                const int Kit=static_cast<int>(Actor);
                const float Pitch=Shaft ? (Heavy ? .88f : Second ? 1.11f : .97f) : Heavy ? .93f : 1.03f;
                Play(Edges[Kit], At, Accent*Colour[Kit]*(Surface.Wood ? .51f : Heavy ? 1.06f : .85f), Pitch,
                     Delay+(Shaft ? .001f : .0035f), Carry);
            }
        }
        const float Body = Accent*Weight*(E.Killed ? .57f : .92f);
        const float Offset = Delay+.003f + std::min(2, Index)*.024f;
        if (Surface.Wood)
        {
            // A charged glass arrow still buries a shaft. The second point
            // of a fan only tears the winding, without a second deep knock.
            const bool Arrow=Shaft || E.Move==TEXT("rain");
            const bool Bright=E.Element==TEXT("bronze") || E.Element==TEXT("glass") || E.Element==TEXT("light");
            const char* Note=Index ? Surface.Fleck : Arrow ? "hit_wood_arrow" : Fire ? "hit_wood_fire" :
                E.Element==TEXT("water") ? "hit_wood_brine" : Bright ? "hit_wood_glint" :
                Heavy ? Surface.Heavy : Surface.Light;
            const float Pitch=Heavy ? .91f : Second ? 1.09f : 1.f;
            Play(Note, At, Body*(Heavy && (Arrow || Fire || Bright) ? 1.24f : 1.1f), Pitch, Offset, Carry);
            if (!Index && (Heavy || E.Crit))
                Play(Surface.Fleck, At, Accent*.89f, 1, Offset+.024f+.017f*Random(), Carry);
        }
        else if (Surface.Water && Shaft)
        {
            // Wood arrives first. The return shot skims instead of playing
            // the same bubble bed. One deep displacement per fan, with only
            // small splashes from the other arrows. Leave room for the kill.
            const bool Deep=Heavy && !Index;
            const bool Skim=!Deep && (Second || Index || E.Move==TEXT("roll_shot"));
            const float Pitch=(Deep ? .87f : Skim ? 1.13f : .97f)+.15f*Random();
            const float Decay=Deep ? .18f : .047f+.042f*Random();
            Play(Deep ? Surface.Heavy : Skim ? Surface.Fleck : Surface.Light, At,
                 Body*(Deep ? .81f : Skim ? 1.23f : .74f), Pitch, Offset+.006f+.009f*Random(),
                 Carry, EAccent::None, E.Killed ? .063f : Decay);
            if (Deep && !E.Killed) Play(Surface.Fleck, At, Accent*.64f, 1.11f, Offset+.041f, Carry);
        }
        else
        {
            Play(Heavy ? Surface.Heavy : Surface.Light, At, Body, 1, Offset, Carry);
            if (!Index && (Heavy || E.Crit || E.Killed))
                Play(Surface.Fleck, At, Accent*(Heavy ? .98f : .69f), 1, Offset+.009f, Carry);
        }
        if (Hero(Victim) && Tick-Person(E.Target).Hurt>107)
        {
            Person(E.Target).Hurt = Tick;
            Breath("breath_hurt", Target, Victim, At, (Heavy ? 1.f : .73f)*(Taken ? 1.f : .43f), Delay+.01f);
        }
    }

    static const char* Wind(FName Move, EBody Kit, bool Heavy)
    {
        if (Move==TEXT("sweep_3") || Move==TEXT("staff_sweep")) return "sweep";
        if (Kit==EBody::Axe) return "axe_arc";
        if (Kit==EBody::Sabre) return "sabre_arc";
        if (Kit==EBody::Mace) return "mace_arc";
        return Heavy ? "whoosh_heavy" : "whoosh_light";
    }

    static bool Melee(FName M)
    {
        return M==TEXT("thrust_1") || M==TEXT("thrust_2") || M==TEXT("guard_thrust") ||
            M==TEXT("heavy") || M==TEXT("sweep_3") || M==TEXT("shove") || M==TEXT("staff_sweep") ||
            M==TEXT("axe_1") || M==TEXT("axe_2") || M==TEXT("axe_3") || M==TEXT("axe_heavy") ||
            M==TEXT("haft_check") || M==TEXT("sabre_1") || M==TEXT("sabre_2") || M==TEXT("sabre_3") ||
            M==TEXT("sabre_heavy") || M==TEXT("buckler_check") || M==TEXT("mace_1") ||
            M==TEXT("mace_2") || M==TEXT("mace_3") || M==TEXT("mace_heavy") ||
            M==TEXT("bell_check") || M==TEXT("stock_check");
    }

    void Swing(const FVigilEvent& E, const FVigilBody* A, EBody Actor, EBody Kit, FPoint At)
    {
        FPerformer& P = Person(E.By);
        P.Struck = 0;
        const FName M = E.Move;
        const bool Heavy = E.Weight==TEXT("heavy");
        const bool Copy = Actor==EBody::Echo;
        const float Gain = Copy ? .8f : 1.f;
        if (E.Element==TEXT("water") && (M==TEXT("jet_1") || M==TEXT("jet_2") || M==TEXT("jet_3")))
        {
            if (E.Tick>P.Pump)
                Play("valve", At, At.Spatial ? .46f : .71f, M==TEXT("jet_3") ? .87f : 1.23f, 0, 1.25f,
                     EAccent::None, .082f);
            P.Pump=std::max(P.Pump,E.Tick);
            return;
        }
        if (Actor==EBody::Horologist)
        {
            // Sight and noon have coincident swing and impact events. Only
            // the impact carries the final position and audible release.
            if (HandSweep(M) && P.HourSwing!=E.Tick)
            {
                P.HourSwing=E.Tick;
                Play("hour_throw", {E.X,E.Z}, .94f, M==TEXT("hour_return") ? 1.08f : .97f, 0, 2.f);
            }
            return;
        }
        if (Actor==EBody::Sounder)
        {
            // Tension at the hull. The tips and the moving water have their
            // own authoritative positions, independent of this short stroke.
            const char* Stroke=SideStroke(M) ? "sounder_drive" :
                M==TEXT("sounder_scull") ? "sounder_scull" :
                M==TEXT("sounder_breaker") ? "sounder_breaker" : nullptr;
            Play(Stroke, {E.X,E.Z}, .9f, 1, 0, 2.f);
            return;
        }
        if (Actor==EBody::Bellfounder)
        {
            // The actual swing releases a note. A warning can be cancelled
            // or held by hit stop, so never schedule the reply on a timer.
            if (M==TEXT("foundry_toll") || M==TEXT("foundry_echo"))
                Play(M==TEXT("foundry_toll") ? "foundry_toll" : "foundry_echo", At, 1, 1, 0, 2.4f, EAccent::Bell);
            else if (M==TEXT("foundry_sweep"))
            {
                const float Yaw=E.Yaw-TwoPi*.125f;
                Play("foundry_sweep", {E.X+2.1f*std::sin(Yaw), E.Z+2.1f*std::cos(Yaw)}, 1, 1, 0, 1.9f);
            }
            else if (M==TEXT("foundry_crush")) Play("foundry_crush", At, 1, 1, 0, 2.1f);
            return;
        }
        if (Bolt(M) || Script(M) || M==TEXT("illuminate")) return; // loose and field own these sounds
        if (Copy) Play("fleck_glass", At, .62f, .83f, .02f, 1.6f);
        if (Mattock(M) || M==TEXT("mattock_check") || M==TEXT("stock_strike") ||
            M==TEXT("folio_check") || M==TEXT("shoulder_break"))
        {
            if (Heavy && M!=TEXT("shoulder_break")) Effort(A, Actor, At);
            if (M==TEXT("shoulder_break")) Play("shoulder_drive", At, Gain*1.13f);
            else if (Mattock(M))
            {
                if (P.Action!=M || E.Tick-P.Approach>21)
                    Play("mattock_arc", At, Gain*.82f, 1.15f, 0, 1, EAccent::None, .13f);
            }
            else
            {
                // Keep the three short checks distinct even on a miss.
                Play("whoosh_light", At, Gain*.79f, 1.42f, 0, 1, EAccent::None, .095f);
                if (M==TEXT("folio_check")) Play("codex_turn", At, Gain*.85f, 1.37f);
                else Play(M==TEXT("stock_strike") ? "bolt_stock" : "mattock_haft", At, Gain*.43f, 1.26f);
            }
            if (E.By==FocusId && A && M!=TEXT("mattock_heavy")) P.Miss=E.Tick+std::max(A->Active, 4)+1;
            return;
        }
        if (M==TEXT("arrow") || QuickShot(M) ||
            M==TEXT("roll_shot") || M==TEXT("loose") || M==TEXT("execute") || M==TEXT("great_fire") ||
            M==TEXT("ember_1") || M==TEXT("ember_2") || M==TEXT("ember_3") || M==TEXT("jet_1") ||
            M==TEXT("jet_2") || M==TEXT("jet_3") || M==TEXT("fire_pot") || M==TEXT("anchor")) return;
        if (Heavy) Effort(A, Actor, At);
        if      (M==TEXT("slam")) Play("chain_slam", At, .94f, 1, 0, 1.8f);
        else if (M==TEXT("sweep_high") || M==TEXT("sweep_low") || M==TEXT("hook"))
            Play("chain_sweep", At, 1, M==TEXT("sweep_high") ? 1.07f : .92f, 0, 1.8f);
        else if (M==TEXT("singe")) Play("staff_wick", At, .91f, 1.17f);
        else if (M==TEXT("lament")) Play("lament", At);
        else if (M==TEXT("column") || M==TEXT("sunder")) Play("fleck_marble", At, 1, .81f, 0, 1.65f);
        else if (M==TEXT("vein") || M==TEXT("diadem")) Play("vein", At, .98f, 1, 0, 1.8f);
        else if (M==TEXT("chariot_charge")) Play("chariot", At, 1, A && LooseHorse(A->Variant) ? 1.17f : .95f, 0, 2.4f);
        else if (M==TEXT("scream")) Play("axle", At, .94f, 1, 0, 1.92f);
        else if (M==TEXT("furnace")) { Play("ignite", At, 1, .76f, 0, 1.83f); Play("siphon", At, .72f, .74f, .05f); }
        else if (M==TEXT("bite") || M==TEXT("kick"))
            Play(M==TEXT("bite") ? "chain_sweep" : "hoof", At, M==TEXT("bite") ? .72f : 1.68f, .86f, 0, 1.7f);
        else if (M==TEXT("shield_rush")) Play("shield_rush", At, Gain);
        else if (M==TEXT("harvest")) Play("harvest", At, Gain);
        else if (M==TEXT("plant_standard") || M==TEXT("mark") || M==TEXT("gold_leaf") ||
                 M==TEXT("spill_oil") || M==TEXT("raise_dome") || M==TEXT("great_bell")) return;
        else if (M==TEXT("rain")) Play("bow_horn", At, Gain, .9f);
        else if (M==TEXT("keel_splitter")) { Play("axe_arc", At, 1, .81f); Play("shield_rush", At, .65f, .82f); }
        else if (M==TEXT("iron_oath")) Play("oath_brace", At);
        else if (M==TEXT("shipbreaker")) Play("shipbreaker", At, Gain);
        else if (M==TEXT("needle_step")) { Play("sabre_arc", At, 1, 1.13f); Play("cloth", At, .88f); }
        else if (M==TEXT("mirror_guard")) Play("mirror_guard", At, Gain);
        else if (M==TEXT("silk_cut")) Play("sabre_arc", At, 1.19f, .96f+.12f*Random());
        else if (M==TEXT("peal")) Play("peal", At, Gain);
        else if (M==TEXT("vespers")) Play("vespers", At, Gain);
        else if (M==TEXT("brine")) Play("brine", At, Gain);
        else if (M==TEXT("flashpoint")) Play("ignite", At, .9f, 1.12f);
        else if (M==TEXT("wildfire"))
        {
            if (Copy || !A || Tick-A->ActionTick-A->Windup<10) Play("siphon", At, .85f, .93f);
        }
        else
        {
            // Zero wind-up, an unseen remote startup or an enemy attack.
            if (P.Action!=M || E.Tick-P.Approach>21)
            {
                const float Pitch = Actor==EBody::Sentinel ? .77f : Heavy ? .9f : 1;
                Play(Wind(M,Kit,Heavy), At, Hero(Kit) ? Gain : .64f, Pitch);
            }
            if (E.By==FocusId && A) P.Miss=E.Tick+std::max(A->Active, 4)+1;
        }
    }

    void Shot(const FVigilEvent& E, const FVigilBody* A, EBody Actor, EBody Kit, FPoint At)
    {
        FPerformer& P = Person(E.By);
        if (E.Kind==TEXT("brine_jet"))
        {
            if (E.Tick>P.Jet) Spray(E,At);
            P.Jet=std::max(P.Jet,E.Tick);
            return;
        }
        if (E.Kind==TEXT("bolt") || E.Kind==TEXT("glass_script"))
        {
            if (P.Release==E.Tick) return;
            P.Release=E.Tick;
            const bool Steel=E.Kind==TEXT("bolt");
            const bool Copy=Actor==EBody::Echo;
            const float Level=Copy ? .83f : E.By==FocusId ? 1.f : .68f;
            const float Power=Unit(E.Power);
            // Local hands remain close. Position remote weapons at their
            // actual muzzle, even when the owner has since rolled away.
            if (At.Spatial) At={E.X,E.Z};
            if (Steel)
            {
                const float Pitch=E.Move==TEXT("bolt_2") ? 1.09f : E.Move==TEXT("bolt_3") ? .91f :
                                  E.Move==TEXT("pinning_roll") ? 1.14f : 1.f-.16f*Power;
                Play("bolt_throw", At, Level*(1.f+.16f*Power), Pitch, 0, 1.25f, EAccent::Release);
                if (E.Move==TEXT("quarrel"))
                    Play("fleck_glass", At, Level*(.54f+.41f*Power), 1.17f, .026f);
                if (Copy)
                {
                    const float X=Packet.Ear.X-E.X, Z=Packet.Ear.Z-E.Z;
                    const float Along=X*E.Dx+Z*E.Dz;
                    if (Along>1.8f && std::abs(X*E.Dz-Z*E.Dx)<1.8f)
                        Play("arrow_pass", {E.X+Along*E.Dx,E.Z+Along*E.Dz}, .84f, 1.24f,
                             std::max(0.f, Along/27.f-.063f));
                }
            }
            else
            {
                // D, E-flat, A above a D pedal, then the lower A for
                // a charged inscription. The third flick carries a spark.
                const float Pitch=E.Move==TEXT("glyph_2") ? 16.f/15 : E.Move==TEXT("glyph_3") ? 1.5f :
                                  E.Move==TEXT("palimpsest") ? .75f : 1;
                Play("codex_cast", At, Level*(1.02f+.18f*Power), Pitch, 0, 1.25f, EAccent::Release);
                if (E.Move==TEXT("glyph_3")) Play("ember", At, Level*.91f, 1.16f, .021f);
                if (E.Move==TEXT("palimpsest"))
                    Play("codex_clasp", At, Level*(.51f+.46f*Power), 1, .012f);
            }
            if (Power>=.99f) Effort(A, Actor, At);
            return;
        }
        if (E.Kind==TEXT("glass_shard") && E.Move==TEXT("glass_shard") && GripOf(A)==EGrip::Codex)
        {
            // Five or eight shards form one reply. No shared onset gate
            // with Clear Pane or an inscription released in the same tick.
            if (P.ReturnFan==E.Tick) return;
            P.ReturnFan=E.Tick;
            Play("codex_shatter", {E.X,E.Z}, E.By==FocusId ? 1.05f : .71f, .98f, .076f, 1.62f);
            return;
        }
        if (E.Kind==TEXT("glass_shard") && GlassVolley(E.Move))
        {
            // The two falling cuts start at the struck foe. Three rising
            // panes fan out of the guard. Leave the parry attack exposed.
            const bool Pane=E.Move==TEXT("clear_pane");
            int& Last=Pane ? P.Pane : P.Starfall;
            if (E.Tick-Last<10) return;
            Last=E.Tick;
            const FPoint Origin(E.X,E.Z);
            const float Carry=E.By==FocusId || E.Target==FocusId ? 1.9f : 1.12f;
            const float Gain=(Hero(Actor) && E.By!=FocusId ? .55f : 1.f)*(Pane ? 1.f : 1.25f);
            const float Lead=Pane ? .091f : .041f;
            Play("hit_glass_light", Origin, Gain*.65f, Pane ? .86f : 1.32f, Lead, Carry, EAccent::None, .074f);
            Play("fleck_glass", Origin, Gain*1.18f, Pane ? 1.075f : .88f, Lead+.064f, Carry, EAccent::None, .126f);
            if (Pane) Play("hit_glass_light", Origin, Gain*.51f, 1.29f, Lead+.128f, Carry, EAccent::None, .058f);
            // Only an actual lock adds the plucked travelling filament.
            // The launch direction is authoritative even if the target dies.
            if (E.Target>0)
                Play("wire", {E.X+1.45f*E.Dx,E.Z+1.45f*E.Dz}, Gain*1.92f, 1.26f,
                     Lead+.039f, Carry, EAccent::None, .166f);
            return;
        }
        const bool First = P.Volley != E.Tick;
        P.Volley = E.Tick;
        if (!First) return; // One string, regardless of the number of arrows.
        const FName ShotKind = E.Kind;
        if (ShotKind==TEXT("arrow") || ShotKind==TEXT("glass_arrow") || ShotKind==TEXT("cinder_arrow"))
        {
            if (Kit==EBody::Bow)
            {
                // A short return draw, then the lower double-arrow release.
                // Charge changes the string tension independently of the horn.
                const bool Fast=E.Move==TEXT("shot_2") || E.Move==TEXT("roll_shot");
                const bool Pair=E.Move==TEXT("shot_3");
                const float Power=Unit(E.Power);
                const float Pitch=(Fast ? 1.15f : Pair ? .95f : 1.045f)-.115f*Power;
                const float Level=Hero(Actor) ? 1.f : .73f;
                Play("bow_horn", At, Level*(Fast ? 1.04f : 1.16f), Pitch+.021f, 0, 1,
                     EAccent::Release, Fast ? .071f : Pair ? .16f : .109f);
                Play("bow_release", At, Level*(Fast ? .72f : .85f), Pitch, .001f+.002f*Random(), 1,
                     EAccent::Release, .077f);
                if (Pair || Power>.12f)
                    Play("string_snap", At, Level*(Pair ? .47f : .42f+.43f*Power),
                         Pair ? 1.14f : 1.05f-.13f*Power, .004f, 1, EAccent::Release);
                if (Power>=.99f) Effort(A, Actor, At);
            }
            else Play("bow_release", At, .73f, 1.04f-.095f*E.Power);
            if (!Hero(Actor))
            {
                const float X=Packet.Ear.X-E.X, Z=Packet.Ear.Z-E.Z;
                const float Along=X*E.Dx+Z*E.Dz;
                if (Along>1.8f && std::abs(X*E.Dz-Z*E.Dx)<1.8f)
                    Play("arrow_pass", {E.X+E.Dx*Along,E.Z+E.Dz*Along}, .89f, 1,
                         std::max(0.f, Along/(ShotKind==TEXT("cinder_arrow") ? 19.f : 44.f)-.084f));
            }
        }
        else if (ShotKind==TEXT("ember")) { Play("whoosh_light", At, .78f, 1.09f); Play("staff_wick", At); }
        else if (ShotKind==TEXT("great_fire")) { Play("whoosh_heavy", At, 1, .83f); Play("ignite", At, .74f); Effort(A, Actor, At); }
        else if (ShotKind==TEXT("glass_shard")) Play("hit_glass_light", At, .64f, 1.16f);
        else if (ShotKind==TEXT("light_furrow")) Play("sweep", At, .75f, 1.09f);
        else if (ShotKind==TEXT("fire_jet") || ShotKind==TEXT("fire_pot"))
            Play("siphon", At, 1, ShotKind==TEXT("fire_pot") ? .79f : 1);
        else if (ShotKind==TEXT("bronze_wave")) Play("fleck_bronze", At, .7f, .84f, .028f);
    }

    void Landing(const FVigilEvent& E, const FVigilBody* A, FPoint At)
    {
        if (E.Kind==TEXT("brine_jet"))
        {
            FPerformer& P=Person(E.By);
            if (E.Tick-P.Splash<5) return;
            P.Splash=E.Tick;
            const bool Deep=E.Power>.5f || E.Move==TEXT("jet_3");
            Play(Deep ? "hit_water_light" : "fleck_water", At, Deep ? .72f : 1.22f,
                 Deep ? 1.06f : 1.29f, .011f, 1.42f, EAccent::None, .115f);
            return;
        }
        if (E.Kind==TEXT("bolt") || E.Kind==TEXT("glass_script"))
        {
            // A land event also follows body contact. A mourner has the
            // same material as the paving, so check the hit tick as well.
            const bool Steel=E.Kind==TEXT("bolt");
            const FPerformer& P=Person(E.By);
            if (E.Tick==(Steel ? P.BoltHit : P.ScriptHit)) return;
            if (E.Material!=TEXT("marble") && E.Material!=TEXT("glass")) return;
            Play(Steel ? "bolt_socket" : "codex_shatter", At, .84f, Steel ? 1.16f : 1.22f, 0, 1.49f,
                 EAccent::None, Steel ? .162f : .078f);
            Play(Matter(E.Material).Fleck, At, .84f, .93f, .014f, 1.49f);
            return;
        }
        if (E.Kind==TEXT("glass_shard") && (GlassVolley(E.Move) ||
            (E.Move==TEXT("glass_shard") && GripOf(A)==EGrip::Codex)))
        {
            // A land record also follows a body hit. Reserve one brittle
            // skitter for a volley that actually reaches the paving.
            if (E.Material!=TEXT("marble")) return;
            FPerformer& P=Person(E.By);
            if (E.Tick==P.ShardHit || E.Tick-P.ShardLand<9) return;
            P.ShardLand=E.Tick;
            Play("fleck_marble", At, .62f, 1.33f, 0, 1.3f, EAccent::None, .094f);
            return;
        }
        if (E.Kind==TEXT("great_fire") || E.Kind==TEXT("fire_pot"))
        {
            Play(E.Kind==TEXT("great_fire") ? "ignite" : "flame_pot", At, 1, .95f, 0, 1.53f);
            Play("thump", At, .85f, .81f, .006f, 1.53f);
        }
        else if (E.Kind==TEXT("ember") || E.Kind==TEXT("fire_jet")) Play("ember", At, .81f);
        else if (E.Material==TEXT("marble"))
            Play("hit_marble_light", At, E.Kind==TEXT("light_furrow") ? .82f : .54f,
                 E.Kind==TEXT("glass_shard") ? 1.17f : 1.f, 0, 1.43f);
    }

    void Impact(const FVigilEvent& E, const FVigilBody* A, EBody Actor, EBody Victim, FPoint At)
    {
        if (DeckImpact(E,At)) return;
        if (Actor==EBody::Horologist)
        {
            FPerformer& P=Person(E.By);
            if (P.HourContact>=E.Tick || P.HourJam>=E.Tick) return;
            P.HourContact=E.Tick;
            const FName M=E.Move;
            if (HandSweep(M)) Play("hour_stop",At,1.08f,1,0,2.f);
            else if (M==TEXT("hour_sight")) Play("hour_thrust",At,1.05f,1,0,2.25f,EAccent::Axis);
            else if (M==TEXT("hour_eclipse")) Play("hour_reverse",At,1.14f,1,0,2.65f,EAccent::Axis);
            else if (M==TEXT("hour_noon"))
            {
                if (E.Material==TEXT("glass") && E.Amount==0)
                    Play("hour_flash",At,1.02f,1,0,2.85f,EAccent::Axis);
                else if (E.Material==TEXT("bronze") && E.Amount==3)
                    Play("hour_notch",At,1.13f,1,0,2.85f,EAccent::Axis);
                else if (E.Material==TEXT("bronze") && (E.Amount==2 || E.Amount==1))
                {
                    // After occultation the opposite pallet catches first.
                    // Only the two timbres trade places, never the clock.
                    const bool Upper=(E.Amount==1)!=(A && A->Phase>1);
                    Play(Upper ? "hour_second" : "hour_first",At,1.17f,1,0,2.85f,EAccent::Tooth);
                }
            }
        }
        else if (E.Move==TEXT("mattock_heavy"))
        {
            // Only this event knows where a column arrested the head.
            FPerformer& P=Person(E.By);
            if (P.Floor==E.Tick) return;
            P.Floor=E.Tick;
            const float Power=Unit(E.Power);
            Play("mattock_bed", At, (E.By==FocusId ? 1.09f : .74f)+.11f*Power,
                 1.03f-.14f*Power, 0, 1.45f, E.By==FocusId ? EAccent::Heavy : EAccent::None);
        }
        else if (E.Move==TEXT("windlass"))
        {
            FPerformer& P=Person(E.By);
            if (P.Latch==E.Tick) return;
            P.Latch=E.Tick;
            // The seat follows the catch by one sixth of recovery.
            const float RateScale=A && A->Recovery>0 ? 34.f/A->Recovery : 1.f;
            Play("bolt_latch", At, E.By==FocusId ? 1.1f : .82f, std::clamp(RateScale,.72f,1.29f), 0, 1.65f);
        }
        else if (E.Move==TEXT("illuminate"))
        {
            FPerformer& P=Person(E.By);
            if (P.PageFire==E.Tick) return;
            P.PageFire=E.Tick;
            Play("codex_ignite", At, E.By==FocusId || Actor==EBody::Echo ? 1.09f : .76f, 1, 0, 1.88f);
        }
        else if (Actor==EBody::Sounder && E.Material==TEXT("water") &&
            (SideStroke(E.Move) || E.Move==TEXT("sounder_breaker") || E.Move==TEXT("sounder_scull")))
        {
            const bool Single=SideStroke(E.Move);
            Play("sounder_bite", At, Single ? 1.09f : .71f, E.Move==TEXT("sounder_breaker") ? .86f :
                 E.Move==TEXT("sounder_scull") ? 1.13f : 1.f, 0, 2.05f);
        }
        else if (E.Move==TEXT("cool_blood"))
        {
            if (E.By!=LocalId || E.Target!=LocalId || E.Amount<=0) return;
            FPerformer& P=Person(E.By);
            if (E.Tick-P.Cool<120) return;
            P.Cool=E.Tick;
            const float Gain=.42f+.58f*Unit(E.Amount/8.f);
            Play("step_water_light", {}, .98f*Gain, 1.28f, .076f, 1, EAccent::None, .116f);
            Play("charge_full", {}, 1.08f*Gain, 1.33f, .142f);
        }
        else if (E.Move==TEXT("undertow"))
        {
            FPerformer& P=Person(E.By);
            if (E.Tick-P.DrawWater<8) return;
            P.DrawWater=E.Tick;
            const float Gain=E.By==FocusId ? 1.f : .64f;
            const float DX=A ? A->X-E.X : 0.f, DZ=A ? A->Z-E.Z : 0.f;
            const float Pull=Boss(Victim) || Victim==EBody::Post ? 0.f :
                1.2f/std::max(1.2f,std::sqrt(DX*DX+DZ*DZ));
            Play("brine", At, Gain*.82f, .825f, .018f, 1.81f, EAccent::None, .29f);
            Play("fleck_water", {E.X+Pull*DX,E.Z+Pull*DZ}, Gain*1.2f, 1.18f, .128f, 1.81f);
        }
        else if (E.Move==TEXT("water_echo") || E.Move==TEXT("undertow_echo"))
        {
            // The sim owns both delays. A cancelled field has no impact
            // event and the listener never hears a predicted landing.
            FPerformer& P=Person(E.By);
            if (E.Tick-P.Pulse<8) return;
            P.Pulse=E.Tick;
            if (E.Move==TEXT("undertow_echo"))
                Play("eruption", At, .74f, .88f, 0, 1.73f, EAccent::None, .32f);
            else
            {
                const float Gain=E.By==FocusId ? 1.f : .59f;
                Play("hit_water_heavy", At, Gain*.72f, 1.16f, 0, 1.74f, EAccent::None, .22f);
                Play("land_water", At, Gain*1.15f, .89f, .057f, 1.74f);
            }
        }
        else if (E.Move==TEXT("steam")) Play("steam", At);
        else if (Actor==EBody::Empress && E.Material==TEXT("marble") && E.Radius>2)
            Play("column_fall", At, 1, E.Radius>3 ? .84f : 1.f, 0, 1.8f);
        else if (Actor==EBody::Quadriga && E.Radius>2.3f && E.Material==TEXT("bronze"))
            Play("wreck", At, E.Radius>3 ? 1 : .74f, E.Radius>3 ? .88f : 1.06f, 0, 2.f);
        else if (Actor==EBody::Warden && E.Material==TEXT("water") && E.Radius>1)
            Play(E.Radius>=6 ? "tide" : "eruption", At, E.Radius>=6 ? 1.62f : .93f, 1, 0, 1.67f);
        else if (Actor==EBody::Moth && E.Material==TEXT("glass")) Play("lamp_drink", At);
        else if (Actor==EBody::Mace && E.Material==TEXT("bronze") && E.Radius>=7)
            Play("great_bell", At, .97f, 1, 0, 1.84f);
        else if (Actor==EBody::Sabre && E.Material==TEXT("gold")) Play("fleck_gold", At, .77f);
        else if (E.Radius>1.32f)
        {
            Play(Matter(E.Material).Heavy, At, .63f, .93f);
            Play("thump", At, .67f, .84f, .007f);
        }
    }

#include "VigilAudio.Dawn.inl"
#include "VigilAudio.Keeper.inl"

    void Ring()
    {
        if (Tick-LastRing<180 || WasRung) return;
        LastRing=Tick;
        WasRung=PendingRing=true;
    }

#include "VigilAudio.Deck.inl"

    void Boon(const FVigilBody* A, FName Move)
    {
        Play("boon", {}, .59f);
        Play("sting_boon", {}, 1, 1, 0, 1, EAccent::Boon);
        // The local choice borrows the articulation of its combat action.
        // Only a completed trio answers the ordinary, beat-aligned sting.
        if (Move==TEXT("undertow")) Play("brine", {}, .72f, .825f, .013f);
        else if (Move==TEXT("river_step"))
        {
            Play("scuff_water", {}, 1.65f, .89f, .021f);
            Play("fleck_water", {}, 1.02f, 1.24f, .142f);
        }
        else if (Move==TEXT("cool_blood"))
        {
            Play("step_water_light", {}, 1.42f, 1.28f, .023f);
            Play("charge_full", {}, 1.24f, 1.33f, .142f);
        }
        else if (Move==TEXT("cut_glass"))
        {
            Play("wire", {}, 1.18f, 1.125f, .009f);
            Play("fleck_glass", {}, 1.06f, 1.125f, .071f);
        }
        else if (Move==TEXT("starfall"))
        {
            Play("hit_glass_light", {}, .64f, 1.32f, .016f);
            Play("fleck_glass", {}, 1.24f, .88f, .146f);
        }
        else if (Move==TEXT("clear_pane"))
        {
            Play("hit_glass_light", {}, .51f, .86f, .016f);
            Play("fleck_glass", {}, 1.11f, 1.075f, .116f);
            Play("hit_glass_light", {}, .47f, 1.29f, .216f);
        }
        else CardSound(Move);
        if (A && A->Boons.Contains(Move)) Chord(*A,Move);
    }

    void Event(const FVigilFrame& F, const FVigilEvent& E)
    {
        const FName Type = E.Type;
        const FVigilBody* A = F.Find(E.By);
        const FVigilBody* B = F.Find(E.Target);
        const bool Mine = E.By==LocalId;
        const EBody Actor = BodyOf(A ? A->Kind : E.Kind);
        const EBody Victim = BodyOf(B ? B->Kind : E.Kind);
        const EBody Kit = Actor==EBody::Echo && A ? BodyOf(A->EchoOf) : Actor;
        const FPoint Here(E.X,E.Z);
        const FPoint At = E.By==FocusId ? FPoint{} : A ? Point(*A) : Here;
        if (Actor==EBody::Keeper && KeeperEvent(E,Here)) return;
        if (Actor==EBody::Post && Type==TEXT("telegraphEnd")) Person(E.By).Told=-100;
        else if (Actor==EBody::Post && (Type==TEXT("telegraph") || Type==TEXT("swing")) &&
                 (E.Move==TEXT("post_sweep") || E.Move==TEXT("post_overhead")))
        {
            const bool Red=E.Move==TEXT("post_overhead");
            const bool Tell=Type==TEXT("telegraph");
            Person(E.By).Told=Tell ? E.Tick : -100;
            if (Tell) Play(Red ? "danger" : "nock", At, Red ? 1.31f : 3.2f, Red ? 1.f : .76f,
                           0, 2, Red ? EAccent::Danger : EAccent::Tell);
            else Play(Red ? "whoosh_heavy" : "whoosh_light", At, Red ? .99f : 1.4f, Red ? 1.36f : 1.22f);
        }
        else if (Type==TEXT("hit"))
        {
            Strike(E, Kit, Victim, B, GripOf(A), E.Crit && A && A->Boons.Contains(TEXT("cut_glass")));
            if (E.On && E.Damage>0 && E.Tick-Person(E.By).Thin>=9)
            {
                Person(E.By).Thin=E.Tick;
                Play("fleck_glass",Here,Mine ? 1.19f : .82f,1.47f,.056f,1.58f,EAccent::None,.094f);
            }
        }
        else if (Type==TEXT("swing")) Swing(E, A, Actor, Kit, At);
        else if (Type==TEXT("loose")) Shot(E, A, Actor, Kit, At);
        else if (Type==TEXT("land")) Landing(E, A, Here);
        else if (Type==TEXT("impact")) Impact(E, A, Actor, Victim, Here);
        else if (Type==TEXT("hourBroken") && E.Move==TEXT("hour_noon"))
        {
            FPerformer& P=Person(E.By);
            if (P.HourJam>=E.Tick) return;
            P.HourJam=E.Tick;
            JamAt=Here; JamTick=Tick;
        }
        else if (Type==TEXT("bellSilenced"))
        {
            Person(E.By).Told=Tick;
            Packet.BellStop=EBellStop::Interrupt;
            Play("foundry_choke", Here, 1, 1, .011f, 2.4f, EAccent::Choke);
        }
        else if (Type==TEXT("skill"))
        {
            // This event is the cast, swing is actual contact. Interruptible
            // casts must not announce a field or impact that never materialises.
            const FName M = E.Move;
            if (M==TEXT("plant_standard")) Play("standard", At);
            else if (M==TEXT("spill_oil") && A && A->Boons.Contains(TEXT("spare_oil")))
                Play("flask", At, Mine ? 1.14f : .72f, A->Combat.OilCharges ? 1.32f : .89f,
                     .013f, 1.18f, EAccent::None, .19f);
            else if (M==TEXT("shoulder_break")) Play("mattock_haft", At, .64f, .84f);
            else if (M==TEXT("pinning_roll"))
            {
                Play("dodge", At, 1, .92f);
                Play("bolt_stock", At, .74f, .86f, .069f);
            }
            else if (M==TEXT("illuminate") && Actor!=EBody::Echo)
                Play("codex_turn", At, 1.16f, .87f);
            else if (M==TEXT("roll_shot")) { Play("dodge", At, 1, 1.07f); Play("quiver", At, 1, 1, .064f); }
            else if (M==TEXT("mark")) Play("wire", B ? Point(*B) : FPoint(E.Tx, E.Tz), 1, 1.08f, 0, 2);
            else if (M==TEXT("rain")) Play("draw_creak", At, .76f);
            else if (M==TEXT("shipbreaker") || M==TEXT("iron_oath")) Play("armour", At);
            else if (M==TEXT("silk_cut") || M==TEXT("mirror_guard")) Play("cloth", At);
            else if (M==TEXT("great_bell") || M==TEXT("vespers")) Play("staff_tap", At, .83f, 1.19f);
            else if (M==TEXT("brine") || M==TEXT("flashpoint") || M==TEXT("wildfire")) Play("valve", At);
            Effort(A, Actor, At);
        }
        else if (Type==TEXT("guardBreak"))
        {
            Play(Victim==EBody::Staff ? "death_glass" : "guard_break", Here, 1, .94f, 0, 1.4f,
                 E.Target==FocusId ? EAccent::Heavy : EAccent::None);
        }
        else if (Type==TEXT("dodge"))
        {
            Play("dodge", At, 1, Actor==EBody::Bow ? 1.09f : 1);
            if (E.Move==TEXT("river_step"))
            {
                Play("scuff_water", Here, 1.62f, .89f, .007f, 1.38f);
                Play("fleck_water", {E.X+1.7f*E.Dx,E.Z+1.7f*E.Dz}, 1.14f, 1.24f, .132f, 1.38f);
            }
        }
        else if (Type==TEXT("perfectDodge"))
        {
            Play("perfect_guard", At, .51f, 1.19f, 0, 1, Mine ? EAccent::Perfect : EAccent::None);
            Play("arrow_pass", At, .57f, .89f, .013f);
        }
        else if (Type==TEXT("heal") && E.Amount>16) Play("flask", At);
        else if (Type==TEXT("leaf"))
        {
            if (E.Broken) Play("death_gold", Here, .88f, 1.07f);
            else if (E.On) Play("hit_gold_light", Here, .79f, 1.12f);
        }
        else if (Type==TEXT("tickDamage") && E.Target==FocusId && E.Element==TEXT("fire") && Tick-LastEmber>42)
        {
            Play("ember", {}, .56f); LastEmber=Tick;
        }
        else if (Type==TEXT("stagger"))
        {
            // KnockDown follows the stolen tooth in the same tick.
            if (Victim!=EBody::Horologist || Person(E.Target).HourJam!=E.Tick)
                Play("thump", Here, .76f, .85f, .021f);
        }
        else if (Type==TEXT("ignite")) Play("ignite", Here);
        else if (Type==TEXT("shatter"))
        {
            if (E.Kind==TEXT("quadriga") && E.Material==TEXT("bronze"))
            {
                // Head IDs are not actor IDs. Break at the old bridle position
                // before the surviving horse moves. Leave the larger chariot
                // crash to the separate ground impact when the third lets go.
                FPerformer& Team=Person(E.By);
                if (Team.BreakTick!=E.Tick) { Team.BreakTick=E.Tick; Team.Breaks=0; }
                const int Index=Team.Breaks++;
                const float Delay=.091f*std::min(Index,2);
                const float Pitch=E.Id<2 ? .96f : 1.12f;
                if (!Index) Play("chain_break", Here, .82f, Pitch*1.1f, .011f, 2.25f, EAccent::Heavy);
                Play("fleck_bronze", Here, 1.19f, Pitch, Delay+.033f, 2.2f);
                Play("hit_bronze_light", Here, .64f, Pitch*1.06f, Delay+.119f, 1.94f);
                Play("wire", Here, .75f, Pitch*.9f, Delay+.052f, 2.14f);
            }
            else Play(E.Element==TEXT("light") ? "death_gold" : "death_glass", Here);
        }
        else if (Type==TEXT("revived")) Play("revive", At);
        else if (Type==TEXT("down")) Breath("breath_death", A, Actor, At, 1);
        else if (Type==TEXT("death"))
        {
            if (Hero(Actor)) Breath("breath_death", A, Actor, At, .88f);
            const FMaterial& Surface=Matter(E.Material,Actor);
            if (Surface.Water && Actor==EBody::Oar)
            {
                const float Pitch=.89f+.23f*Random();
                Play(Surface.Death, Here, .76f, Pitch, .065f, 1, EAccent::None, .58f+.27f*Random());
            }
            else if (Actor==EBody::Echo && Packet.Ear.Dawn)
                Play(Surface.Death, Here, .75f, 1, .049f, 1, EAccent::None, .22f);
            else Play(Surface.Death, Here, Hero(Actor) ? .62f : .86f, 1, .049f);
            if (Actor==EBody::Warden) { Anchor=0; Play("chain_break", Here, .84f, 1, .108f, 2); }
            else if (Actor==EBody::Quadriga) Play("wreck", Here, .93f, .83f, .11f, 2);
            else if (Actor==EBody::Moth) Play("fleck_glass", Here, .86f);
            else if (Actor==EBody::Echo)
                Play("looking_glass", Here, .67f, .81f, .097f, 1.8f, EAccent::None, Packet.Ear.Dawn ? .29f : 0.f);
            else if (Actor==EBody::Bellfounder)
            {
                Packet.BellStop=EBellStop::Death;
                Play("foundry_crush", Here, .93f, .78f, .115f, 2.f);
            }
        }
        else if (Type==TEXT("anchor"))
        {
            Anchor=E.On ? E.By : 0;
            if (E.Broken) Play("chain_break", Here, 1, 1, 0, 2);
        }
        else if (Type==TEXT("bossPhase"))
        {
            if (Actor==EBody::Horologist)
            {
                FPerformer& P=Person(E.By);
                if (P.Eclipse!=E.Tick) Play("hour_close",Here,1.04f,1,0,2.55f,EAccent::Axis);
                P.Eclipse=E.Tick;
                return;
            }
            const char* Call = Actor==EBody::Quadriga ? "axle" :
                Actor==EBody::Sounder ? "sounder_phase" : Identity(Actor).Rise;
            Play(Call, Here, .95f, Actor==EBody::Bellfounder ? 1.f : .91f, 0, 2.3f);
        }
        else if (Type==TEXT("watchStart"))
        {
            Play("bell", {}, .94f);
            Play("sting_watch", {}, .89f, 1, 0, 1, EAccent::Watch);
        }
        else if (Type==TEXT("waveStart"))
        {
            Play("count_go", {}, .93f);
            if (E.Boss) Play("sting_boss", {}, .89f, 1, 0, 1, EAccent::Boss);
            else if (E.Wave>1) Play("sting_wave", {}, 1, 1, 0, 1, EAccent::Wave);
        }
        else if (Type==TEXT("watchClear") && F.Phase!=TEXT("over"))
            Play("sting_clear", {}, 1, 1, 0, 1, EAccent::Clear);
        else if (Type==TEXT("loot") && Mine && !Packet.Ear.Dawn) Play("coins", {}, .79f, 1, .24f);
        else if (Type==TEXT("boon") && Mine && E.Tick>LastBoon)
        {
            LastBoon=E.Tick;
            Boon(A,E.Move);
        }
        else if (Type==TEXT("oath") && E.Tick>LastOath)
        {
            LastOath=E.Tick;
            Oath(E.Move);
        }
        else if (Type==TEXT("ringOut"))
        {
            if (Mine) Ring();
            else if (!WasRung) Play("semantron", {}, .47f);
        }
        else if (Type==TEXT("over") && !WasRung && F.Phase==TEXT("over") && E.Result==F.Result)
        {
            // Dawn belongs to the surviving local participant. An over
            // event alone can also reach the fallen and former spectators.
            if (E.Result==TEXT("fell"))
            {
                Play("sting_fell", {}, 1, 1, 0, 1, EAccent::Fell);
                if (Packet.Ear.Music<.18f) Play("bell", {}, .86f, .76f);
            }
            else if (E.Result==TEXT("rang_out")) Ring();
        }
        else if (Type==TEXT("ui")) UI(E.Move);
    }

    struct FRecess
    {
        FPoint At;
        bool Held = false;
    };

    FRecess Recess(const FVigilFrame& F, const FVigilBody& B) const
    {
        // Replication can reorder four simultaneous dials. The progress
        // nibbles always count from the lowest warning id, even in overlap.
        const FVigilWarning* Dials[4]{};
        int Count=0;
        for (const auto& W : F.Warnings)
        {
            if (W.By!=B.Id || W.Move!=TEXT("hour_noon") || W.Tick!=B.ActionTick ||
                Tick>=W.Lands || Count>=4) continue;
            int J=Count++;
            while (J && Dials[J-1]->Id>W.Id) { Dials[J]=Dials[J-1]; --J; }
            Dials[J]=&W;
        }
        FRecess Out;
        float Best=1.e9f;
        for (int I=0; I<Count; ++I)
        {
            const auto& W=*Dials[I];
            const float X=std::sin(W.Yaw), Z=std::cos(W.Yaw);
            const float Dx=Packet.Ear.X-W.X, Dz=Packet.Ear.Z-W.Z;
            // Use the final bearing to guide the first step. The held sound
            // needs both the actual shadow and a fully latched dial.
            const FPoint Stand(W.X+1.70f*X,W.Z+1.70f*Z);
            const bool Inside=Tick>=W.AimLockTick && Square(Dx)+Square(Dz)<=Square(W.Radius) &&
                       Square(Dx+1.60f*X)+Square(Dz+1.60f*Z)>=Square(2.35f);
            const bool Held=Inside && ((B.Variant>>(4*I))&15)==15;
            const float Cost=Packet.Ear.Distance(Stand)-(Inside ? 5.f : 0.f)-(Held ? 5.f : 0.f);
            if (Cost<Best) { Best=Cost; Out={Stand,Held}; }
        }
        return Out;
    }

    void HourTell(const FVigilFrame& F, const FVigilBody& B, const FVigilEvent& E)
    {
        FPerformer& P=Person(B.Id);
        if (P.HourCall>=E.Tick || E.Move!=B.Action) return;
        P.HourCall=E.Tick;
        if (E.Move==TEXT("hour_noon"))
        {
            const FRecess Shade=Recess(F,B);
            if (!Shade.At.Spatial) return;
            Play("warn_hour_noon",Shade.At,1.12f,1,0,2.7f,EAccent::Shade);
            Play("danger",Point(B),1.29f,1,.008f,2.9f,EAccent::Danger);
        }
        else if (HandSweep(E.Move))
        {
            const bool Back=E.Move==TEXT("hour_return");
            const float End=B.Yaw+(Back ? 78.f : -78.f)*(TwoPi/360.f);
            Play(Back ? "warn_hour_return" : "warn_hour_sweep",FromHull(B,End,0,2.40f),
                 1.13f,1,0,2.6f,EAccent::Tell);
        }
        else if (E.Move==TEXT("hour_sight"))
            Play("warn_hour_sight",FromHull(B,B.Yaw,0,1.f),1.16f,1,0,2.6f,EAccent::Tell);
    }

    void Clockwork(const FVigilFrame& F, const FVigilBody& B)
    {
        if (HandSweep(B.Action))
        {
            const int Age=std::max(Tick,B.FrozenUntil)-B.ActionTick-B.Windup;
            if (Age<0 || Age>=B.Active || B.Active<2) return;
            // Match all 28 sampled poses of the brass point, endpoints
            // included. Losing the action releases this voice immediately.
            const bool Back=B.Action==TEXT("hour_return");
            const float T=static_cast<float>(Age)/(B.Active-1);
            const float Angle=B.Yaw+(Back ? .5f-T : T-.5f)*(156.f*TwoPi/360.f);
            const float Speed=std::sin(T*TwoPi*.5f);
            Packet.Add(Bank->Find("hour_needle"),FromHull(B,Angle,0,3.50f),.82f+.38f*Speed,
                       (Back ? 1.13f : .92f)+.09f*Speed-.08f*T,0,1.93f,B.Id,EAccent::Needle);
        }
        else if (B.Action==TEXT("hour_noon") && B.Variant)
        {
            const auto* Focus=F.Find(FocusId);
            if (Focus && Focus->Live() && Recess(F,B).Held)
                Packet.Add(Bank->Find("hour_hold"),{},1.f,1,0,1,B.Id,EAccent::Hold);
        }
    }

    // Reserve places for the nearest different arrivals and the most urgent
    // threats. A fan of rays or a crowd spawning together gets a single onset.
    void Host(const FVigilFrame& F)
    {
        struct FCall
        {
            int Id = -1;
            EBody Kind = EBody::Unknown;
            FPoint At;
            float Score = -1000, Carry = 1;
            bool Red = false, Aimed = false;
            float Pitch = 1;
            FName Move{};
        };
        FCall Arrivals[2], Tells[2];
        auto Rank = [](FCall* Best, const FCall& Call, bool ByType)
        {
            const auto Same = [&](const FCall& A)
            {
                return ByType ? Call.Kind==A.Kind : Call.Id==A.Id;
            };
            if (Same(Best[0]))
            {
                if (Call.Score > Best[0].Score) Best[0] = Call;
                return;
            }
            if (Call.Score > Best[1].Score) Best[1] = Call;
            if (Best[1].Score > Best[0].Score) std::swap(Best[1], Best[0]);
        };
        for (const FVigilEvent& E : F.Events)
        {
            const bool Spawn = E.Type==TEXT("spawn");
            const bool Open = E.Type==TEXT("bellOpen");
            if (!Spawn && !Open && E.Type!=TEXT("telegraph")) continue;
            if (Tick-E.Tick > (Spawn ? 60 : 23)) continue;
            if (!Spawn && E.Move==TEXT("burning_river"))
            {
                if (std::abs(E.Z-Packet.Ear.Z)<4.f)
                    Play("danger", {Packet.Ear.X,E.Z}, 1.1f, 1, 0, 1, EAccent::Danger);
                continue;
            }
            const FVigilBody* B = F.Find(E.By);
            if (!B || !B->Live()) continue;
            const EBody Kind = BodyOf(B->Kind);
            if (Hero(Kind) || Kind==EBody::Unknown || Kind==EBody::Post) continue;
            const bool Large = Boss(Kind);
            FPoint At = Point(*B);
            const float Distance = Packet.Ear.Distance(At);
            if (Spawn)
            {
                if (Kind==EBody::Empress && B->Variant!=0) continue;
                Rank(Arrivals, {E.By, Kind, At, (Large ? 100.f : 0.f)-Distance, Large ? 2.55f : 1.34f}, true);
                continue;
            }
            if (Kind==EBody::Keeper)
            {
                KeeperTell(F,*B,E);
                continue;
            }
            if (Kind==EBody::Horologist)
            {
                HourTell(F,*B,E);
                continue;
            }
            if (Kind==EBody::Sounder && SideStroke(E.Move))
            {
                // Both warnings are dangerous strips. Their order can vary.
                // The one dry lift belongs to the break between them.
                const bool Port=E.Move==TEXT("sounder_port");
                FPerformer& P=Person(E.By);
                int& Heard=Port ? P.Port : P.Starboard;
                if (Heard==E.Tick) continue;
                Heard=E.Tick;
                const FPoint Gap=FromHull(*B,E.Yaw,Port ? 1.4f : -1.4f,.85f);
                Packet.Add(Bank->Find(Port ? "warn_sounder_port" : "warn_sounder_starboard"),
                           Gap,1.14f,1,0,2.6f,0,EAccent::Bearing,ETimbre::None,0,E.Yaw);
                continue;
            }
            if (Kind==EBody::Echo && E.Move==TEXT("undertow_echo"))
            {
                // A guarded ring is independent of the copy's next weapon
                // tell. Leave its red pair, voice and cooldown available.
                FPerformer& P=Person(E.By);
                if (E.Tick-P.RingTell<12) continue;
                P.RingTell=E.Tick;
                const FPoint RingAt(E.X,E.Z);
                const float Range=Packet.Ear.Distance(RingAt);
                if (Range>10.f) continue;
                const bool Inside=Range<E.Radius+1.2f;
                Play("rise_water", RingAt, Inside ? 1.37f : .74f, 1.27f, 0, 1.65f,
                     Inside ? EAccent::Tell : EAccent::None);
                Play("warn_drowned", RingAt, Inside ? 1.24f : .69f, .83f, .011f, 1.65f);
                continue;
            }
            if (Tick-Person(E.By).Told<12) continue;
            bool Red=Kind==EBody::Sounder && E.Move==TEXT("sounder_breaker"), Crosses=false;
            for (const FVigilWarning& W : F.Warnings)
            {
                if (Open || W.Id!=E.Id || W.Lands<=Tick) continue;
                Red=W.Red;
                const float X=Packet.Ear.X-W.X, Z=Packet.Ear.Z-W.Z;
                const float S=std::sin(W.Yaw), C=std::cos(W.Yaw);
                if (Kind==EBody::Bellfounder && E.Move==TEXT("foundry_sweep"))
                    At={W.X+2.1f*S, W.Z+2.1f*C};
                const float Along=X*S+Z*C;
                Crosses=W.Shape==TEXT("line") ?
                    Along>-.9f && Along<W.Length+1 && std::abs(X*C-Z*S)<W.Width*.5f+1 :
                    X*X+Z*Z<Square(W.Radius+1.2f);
                break;
            }
            const bool Aimed=Open || E.Target==FocusId || Crosses;
            const float RelativeX=At.X-Packet.Ear.EyeX, RelativeZ=At.Z-Packet.Ear.EyeZ;
            const bool Behind=RelativeX*Packet.Ear.ForwardX+RelativeZ*Packet.Ear.ForwardZ<0;
            if (!Large && !Aimed && Distance>7) continue;
            const float Priority=(Aimed ? 29.f : 0)+(Red && Aimed ? 19.f : 0)+(Large ? 9.f : 0)+(Behind ? 4.f : 0);
            // Vary the material call, never the two-stroke red code. The
            // loose horse accelerates and the Echo keeps a higher glass edge.
            const float Pitch=Kind==EBody::Warden ? (E.Move==TEXT("sweep_high") ? 1.08f : .92f) :
                Kind==EBody::Empress ? (B->Phase>1 ? 1.09f : 1.f) :
                Kind==EBody::Quadriga ? (LooseHorse(B->Variant) ? 1.16f : .97f) :
                Kind==EBody::Echo ? 1.11f : E.Move==TEXT("lunge") ? 1.09f : 1.f;
            Rank(Tells, {E.By, Kind, At, Priority-Distance*.46f, Aimed || Large ? 2.35f : 1.12f,
                         Red && Aimed, Aimed, Pitch, Open ? TEXT("foundry_echo") : E.Move}, false);
        }
        for (int I=0; I<2; ++I)
        {
            const FCall& Rise=Arrivals[I];
            if (Rise.Id>=0)
                Play(Identity(Rise.Kind).Rise, Rise.At, Boss(Rise.Kind) ? 1 : .83f, 1, .053f+.19f*I, Rise.Carry);
            const FCall& Call=Tells[I];
            if (Call.Id<0 || (TellBudget<1 && !Call.Red && !Boss(Call.Kind) && !(Call.Aimed && I==0))) continue;
            TellBudget=std::max(0.f, TellBudget-1);
            Person(Call.Id).Told=Tick;
            float Level=Call.Aimed ? (Boss(Call.Kind) ? 1.06f : 1.21f) : .86f;
            const char* Tell=Identity(Call.Kind).Tell;
            EAccent Accent=Call.Aimed ? EAccent::Tell : EAccent::None;
            if (Call.Kind==EBody::Sounder)
            {
                if (Call.Move==TEXT("sounder_breaker")) Tell="warn_sounder_breaker";
                else if (Call.Aimed) Level*=1.77f; // Buys space over the preceding bronze contact.
            }
            if (Call.Kind==EBody::Bellfounder)
            {
                // Rank combines bellOpen and any number of lane events into
                // one attack, including when the presentation batches ticks.
                if (Call.Move==TEXT("foundry_echo")) { Tell="warn_foundry_rim"; Accent=EAccent::Rim; }
                else if (Call.Move==TEXT("foundry_sweep")) Tell="warn_foundry_sweep";
                else if (Call.Move==TEXT("foundry_crush")) Tell="warn_foundry_crush";
            }
            Play(Tell, Call.At, Level*(I ? .74f : 1.f), Call.Pitch, .039f*I, Call.Carry, Accent);
            if (Call.Red) Play("danger", Call.At, 1.31f, 1, .008f, 2.9f, EAccent::Danger);
        }
    }

    void Oars(const FVigilBody& B, FPerformer& P, int Age)
    {
        const int ActiveAge=Age-B.Windup;
        if (B.Action==TEXT("sounder_scull") && ActiveAge>=0 && ActiveAge<B.Active)
        {
            // Midpoint of the same angular interval swept by the two blades
            // this tick. Each tip carries a separate moving trail.
            const float Angle=(15.f+135.f*(ActiveAge+.5f)/B.Active)*(TwoPi/360.f);
            const float Across=.825f+2.266738f*std::sin(Angle);
            const float Ahead=.18f+2.266738f*std::cos(Angle);
            Loop(B.Id,"sounder_foam",FromHull(B,B.Yaw,Across,Ahead),.84f,1.07f,1.38f);
            Loop(-B.Id,"sounder_foam",FromHull(B,B.Yaw,-Across,Ahead),.84f,.96f,1.38f);
        }
        else if (SideStroke(B.Action) && B.Recovery>6 && ActiveAge>=B.Active &&
                 ActiveAge<B.Active+9 && P.Planted!=B.ActionTick)
        {
            P.Planted=B.ActionTick;
            Play("sounder_plant",Point(B),1.63f,1.15f,0,2.1f);
        }
        else if (B.Action==TEXT("locomotion"))
        {
            const float Speed=std::sqrt(Square(B.Vx)+Square(B.Vz));
            if (Speed>.27f) Loop(B.Id,"sounder_keel",Point(B),.37f+.56f*Unit(Speed/2.4f),.9f+.055f*Speed);
        }
    }

    // Set-specific hand sounds follow the replicated action clock. The
    // release, latch, floor strike and page ignition come only from events.
    bool ArmedHands(const FVigilBody& B, FPoint At, FPerformer& P, int Age, float Rise)
    {
        const EGrip Grip=GripOf(&B);
        if (Grip==EGrip::Original) return false;
        const FName M=B.Action;
        const bool Enter=P.Action!=M && Age>=0 && Age<12;
        const bool Charging=M==TEXT("charge");
        const bool Full=Charging && B.Charge>=.999f;
        const float Gain=At.Spatial ? .71f : 1.f;
        if (M==TEXT("guard"))
        {
            if (Enter && P.Action!=TEXT("guard_hit") && P.Action!=TEXT("perfect_guard"))
            {
                if (Grip==EGrip::Codex) Play("codex_turn", At, Gain*1.07f, .83f);
                Play(GripVoice(Grip), At, Gain*(Grip==EGrip::Codex ? .43f : .69f),
                     Grip==EGrip::Crossbow ? .78f : .88f, Grip==EGrip::Codex ? .065f : 0.f);
            }
            return true;
        }
        if (Grip==EGrip::Mattock)
        {
            if (Charging)
            {
                if (Enter) Play("mattock_haft", At, Gain*.51f, .74f);
                if (!Full) Loop(B.Id, "charge", At, Gain*(.36f+.59f*Rise), .78f+.14f*Rise);
                return true;
            }
            if (!Mattock(M)) return false;
            const bool Heavy=M==TEXT("mattock_heavy"), Finish=M==TEXT("mattock_3");
            const int Lead=Heavy ? 10 : Finish ? 9 : M==TEXT("mattock_2") ? 7 : 8;
            if (Age>=0 && Tick>=B.FrozenUntil && B.Windup>Age && B.Windup-Age<=Lead &&
                (P.Action!=M || Tick-P.Approach>21))
            {
                const float Pitch=Heavy ? .79f : Finish ? .87f : M==TEXT("mattock_2") ? 1.13f : 1;
                // A charged heavy can have just seven ticks remaining.
                Play("mattock_arc", At, Gain*(Heavy || Finish ? 1.23f : 1.08f),
                     std::max(Pitch,std::min(1.3f,6.7f/(B.Windup-Age))));
                P.Approach=Tick;
            }
            return true;
        }
        if (Grip==EGrip::Crossbow && (Bolt(M) || Charging))
        {
            if (Enter && P.Action!=TEXT("charge") && M!=TEXT("pinning_roll"))
                Play("bolt_stock", At, Gain*(Charging ? .58f : .38f), Charging ? .79f : 1.08f);
            if (Charging && !Full) Loop(B.Id, "charge", At, Gain*(.31f+.47f*Rise), 1.05f+.15f*Rise);
            const int RecoveryAge=Age-B.Windup-B.Active;
            const int Left=B.Recovery/2-RecoveryAge;
            if (!Charging && RecoveryAge>=2 && Left>=6 && P.Release>P.Latch && P.Crank!=P.Release &&
                P.Release>=B.ActionTick && Tick>=B.FrozenUntil)
            {
                P.Crank=P.Release;
                Play("bolt_crank", At, Gain*1.47f, std::clamp(16.f/Left,.72f,1.46f), 0, 1.48f);
            }
            return true;
        }
        if (Grip==EGrip::Codex && (Script(M) || Charging || M==TEXT("illuminate") || M==TEXT("folio_check")))
        {
            const bool Page=M==TEXT("illuminate"), Close=M==TEXT("folio_check");
            if (Enter && !Page && P.Action!=TEXT("charge"))
                Play("codex_turn", At, Gain*(Close ? .74f : 1.11f),
                     Charging ? .76f : M==TEXT("glyph_2") ? 1.19f : M==TEXT("glyph_3") ? .91f : 1.03f);
            if (Charging || (!Close && Age<B.Windup))
                Loop(B.Id, "codex_trace", At, Gain*(.24f+.59f*Rise), .88f+.13f*Rise, 1.19f);
            if (Full && !P.Full)
            {
                Play("codex_turn", At, Gain*.83f, 1.37f);
                Play("codex_turn", At, Gain*.67f, 1.12f, .062f);
                Play("codex_turn", At, Gain*.61f, .92f, .137f);
            }
            return true;
        }
        return false;
    }

    void Hands(const FVigilBody& B, EBody Kind, FPoint At, FPerformer& P)
    {
        const FName M=B.Action;
        const bool Changed=P.Action!=M || P.ActionTick!=B.ActionTick;
        const bool Charging=M==TEXT("charge");
        const bool Full=Charging && B.Charge>=.999f;
        const int Age=Tick-B.ActionTick;
        if (Kind==EBody::Sounder) Oars(B,P,Age);
        const bool Drawing=Age<B.Windup;
        const float Rise=Charging ? Unit(B.Charge) : Unit(static_cast<float>(Age)/std::max(1, B.Windup));
        if (Kind==EBody::Post && P.Told>=0 && Drawing && (M==TEXT("post_sweep") || M==TEXT("post_overhead")))
        {
            const bool Red=M==TEXT("post_overhead");
            Loop(B.Id, Red ? "chain_taut" : "draw_creak", At, Red ? .38f+.61f*Rise : 1.46f+1.6f*Rise,
                 Red ? .73f+.39f*Rise : .77f+.55f*Rise, 1.5f);
        }
        if (P.Miss>=0 && Tick>=P.Miss)
        {
            if (P.Hit<P.ActionTick && !Changed && Age<B.Windup+B.Active+B.Recovery)
                Play("miss", At, .68f, Identity(Kind).Pitch);
            P.Miss=-1;
        }
        if (Drawing && Age>=0 && Tick>=B.FrozenUntil && (P.Action!=M || Tick-P.Approach>21) &&
            (Hero(Kind) || Kind==EBody::Echo) && Melee(M))
        {
            const EBody Kit=Kind==EBody::Echo ? BodyOf(B.EchoOf) : Kind;
            const bool Big=M==TEXT("heavy") || M==TEXT("axe_heavy") || M==TEXT("sabre_heavy") ||
                M==TEXT("mace_heavy") || M==TEXT("axe_3") || M==TEXT("sabre_3") || M==TEXT("mace_3");
            // Measured dry maxima are at 50 ms for the sabre, 80-100 ms
            // for axe and mace, 150 ms for the heavy and 210 ms for sweeps.
            const int Lead=M==TEXT("sweep_3") || M==TEXT("staff_sweep") ? 14 :
                Kit==EBody::Sabre ? 5 : Kit==EBody::Axe ? 8 : Kit==EBody::Mace ? 6 : Big ? 11 : 7;
            if (B.Windup-Age<=Lead)
            {
                Play(Wind(M, Kit, Big), At, At.Spatial ? .84f : 1.14f, Big ? .92f : 1);
                P.Approach=Tick;
            }
        }
        const bool Armed=(Kind<=EBody::Staff || Kind==EBody::Echo) && ArmedHands(B,At,P,Age,Rise);
        if (!Armed && Kind==EBody::Bow && (Charging || QuickShot(M) || M==TEXT("roll_shot") || M==TEXT("arrow")))
        {
            if (Changed && Age<12) Play("nock", At, M==TEXT("shot_2") ? .72f : .93f,
                                       M==TEXT("shot_3") ? .91f : 1.06f);
            if ((Charging && !Full) || Drawing)
                Loop(B.Id, "draw_creak", At, .28f+.47f*Rise, .86f+.27f*Rise);
        }
        else if (!Armed && Kind==EBody::Staff)
        {
            if (Changed && M==TEXT("guard")) Play("hit_glass_light", At, .44f, .83f);
            if (Charging || (Drawing && (M==TEXT("great_fire") || M==TEXT("ember_1") ||
                M==TEXT("ember_2") || M==TEXT("ember_3"))))
                Loop(B.Id, "fire_gather", At, .3f+.58f*Rise, .9f+.24f*Rise);
        }
        else if (Kind==EBody::Lance && (M==TEXT("wildfire") || Charging))
        {
            if (Changed) Play("valve", At, .86f);
            if (Charging || Drawing) Loop(B.Id, "fire_gather", At, .33f+.4f*Rise, .75f+.2f*Rise);
            else if (Age<B.Windup+B.Active) Loop(B.Id, "wildfire", At, 1.25f, .95f, 1.3f);
        }
        else if (!Armed && Charging && !Full) Loop(B.Id, "charge", At, .3f+.7f*Rise, .93f+.13f*Rise);
        else if (Changed && Kind==EBody::Moth && M==TEXT("drink")) Play("warn_moth", At, .92f, .82f, 0, 1.6f);
        if (Full && !P.Full) Play("charge_full", At, .91f);
        if (B.Id==Anchor) Loop(B.Id, "chain_taut", At, .93f, 1, 1.75f);
        P.Full=Full;
        P.Action=M;
        P.ActionTick=B.ActionTick;
    }

    void Motion(const FVigilFrame& F)
    {
        int Near[4]={-1,-1,-1,-1};
        float Ranks[4]={1,1,1,1};
        for (const FVigilBody& B : F.Bodies)
        {
            if (!B.Live() || B.Id==FocusId) continue;
            const EBody Kind=BodyOf(B.Kind);
            const FIdentity& Sound=Identity(Kind);
            if (!Sound.Dry) continue;
            float Cost=Packet.Ear.Distance(Point(B))/Sound.Reach;
            int Id=B.Id;
            for (int I=0; I<4; ++I)
                if (Cost<Ranks[I]) { std::swap(Near[I], Id); std::swap(Ranks[I], Cost); }
        }
        for (const FVigilBody& B : F.Bodies)
        {
            if (!B.Live()) continue;
            const bool Local=B.Id==FocusId;
            const EBody Kind=BodyOf(B.Kind);
            const FIdentity& Sound=Identity(Kind);
            const bool Big=Boss(Kind) || Kind==EBody::Sentinel;
            const FPoint At=Local ? FPoint{} : Point(B);
            FPerformer& P=Person(B.Id);
            const bool Tracking=P.Seen==Serial-1 && LastTick>=0 && Tick-LastTick<=15;
            P.Seen=Serial;
            Hands(B, Kind, At, P);
            if (B.Id==LocalId && B.Kind==TEXT("kandelaptes")) OilGauge(B,P,Tracking);
            if (Kind==EBody::Horologist) Clockwork(F,B);
            if (Kind==EBody::Keeper) Retreat(B,P,Tracking);
            // At high presentation rates retain the previous tick's position.
            // Otherwise interpolated subframes would steal stride distance.
            if (Tracking && LastTick==Tick) continue;
            const bool NearBy=Local || B.Id==Near[0] || B.Id==Near[1] || B.Id==Near[2] || B.Id==Near[3];
            const bool Move=B.Action==TEXT("locomotion") || B.Action==TEXT("guard") ||
                            (Kind==EBody::Bow && (QuickShot(B.Action) || Bolt(B.Action))) ||
                            B.Action==TEXT("charge") || B.Action==TEXT("chariot_charge");
            if (Tracking && Sound.Dry && NearBy && Tick>B.FrozenUntil && Tick>LastTick)
            {
                const bool Wet=F.Flood>.025f;
                const float Speed=std::sqrt(Square(B.Vx)+Square(B.Vz));
                const float SpeedWas=std::sqrt(Square(P.Vx)+Square(P.Vz));
                const float Pace=Unit(Speed/Sound.Top);
                const float Walked=std::sqrt(Square(B.X-P.X)+Square(B.Z-P.Z));
                const bool Reversed=(B.Vx*P.Vx+B.Vz*P.Vz)<-.47f*Speed*SpeedWas && Speed>1.25f;
                const bool Stop=SpeedWas>Sound.Top*.6f && Speed<Sound.Top*.19f;
                const bool Land=P.Height>.093f && B.Y<=.093f && P.Height<3;
                const bool Audible=Local || FootBudget>=1;
                const float Gain=Local ? 1.f : Big ? .95f : .69f;
                if (Land && Tick-P.Step>7)
                {
                    P.Distance=0;
                    P.Step=Tick;
                    if (Audible)
                    {
                        Play(Wet ? "land_water" : "land_marble", At, Gain, Sound.Pitch);
                        if (!Local) FootBudget-=1;
                    }
                }
                else if (Move && B.Y<=.12f && (Stop || Reversed) && Tick-P.Scuff>27)
                {
                    P.Scuff=P.Step=Tick;
                    P.Distance=0;
                    if (Audible)
                    {
                        Play(Wet ? "scuff_water" : "scuff_marble", At, Gain*(Reversed ? .83f : .62f));
                        if (!Local) FootBudget-=1;
                    }
                }
                else if (Move && B.Y<=.12f && Speed>.3f && Walked<2.4f)
                {
                    // Integrate travelled metres, including strafes. A hitch,
                    // teleport, dodge or correction must not queue a sprint.
                    const float Step=Kind==EBody::Hound ? .97f : Kind==EBody::Quadriga ? .73f :
                        Kind==EBody::Horologist ? 1.12f : Kind==EBody::Keeper ? 1.15f :
                        Big ? 1.23f : Hero(Kind) ? .73f+.62f*Pace : .6f+.31f*Pace;
                    P.Distance+=std::min(Walked, Speed*(Tick-LastTick)/45.f+.015f);
                    if (P.Distance>=Step && Tick-P.Step>=(Kind==EBody::Quadriga ? 7 : 10))
                    {
                        P.Distance=std::min(P.Distance-Step, Step*.4f);
                        P.Step=Tick;
                        ++P.Strides;
                        if (Audible || Kind==EBody::Horologist)
                        {
                            const float Pitch=Sound.Pitch*((P.Strides&1) ? .98f : 1.02f);
                            const float Force=Gain*(.65f+.39f*Pace);
                            const bool Toe=Kind==EBody::Horologist && ((P.Strides&1)==(B.Phase>1 ? 1 : 0));
                            const char* Sole=Toe ? "hour_toe" : Sound.Dry;
                            if (!Wet) Play(Sole, At, Force, Pitch);
                            else
                            {
                                // Feet still find stone under shallow water.
                                // Give the lead foot more weight and the toe a shorter spray.
                                const bool Heel=P.Strides&1;
                                if (Local || Big) Play(Sole, At, Force*(Big ? .53f : Heel ? .42f : .29f), Pitch);
                                Play(Big ? "step_water_heavy" : "step_water_light", At, Force*(Heel ? 1.12f : .91f),
                                     Pitch*(Heel ? .94f : 1.06f), .003f+.009f*Random(), 1, EAccent::None,
                                     Big ? .38f : Heel ? .205f : .117f);
                            }
                            if (Sound.Gear && (P.Strides%4==1 || Kind==EBody::Warden) && Tick-P.Gear>44)
                            {
                                P.Gear=Tick;
                                const ETimbre Tone=VoiceFor(&B,Kind);
                                const float GearPitch=Tone==ETimbre::Low ? .978f : Tone==ETimbre::Clear ? 1.018f :
                                                      Tone==ETimbre::Gravel ? .992f : 1.f;
                                const EGrip Grip=GripOf(&B);
                                if (Grip==EGrip::Codex) Play("cloth", At, Gain*.78f, GearPitch*1.18f, .022f);
                                else if (Grip==EGrip::Crossbow) Play("bolt_stock", At, Gain*.22f, GearPitch*.89f, .022f);
                                else Play(Sound.Gear, At, Gain*(Big ? .91f : .59f), GearPitch, .022f);
                            }
                            if (!Local && Audible) FootBudget-=1;
                        }
                    }
                }
                else if (!Move || Speed<.3f) P.Distance=0;
            }
            else if (!Tracking || !NearBy) P.Distance=0;
            P.X=B.X; P.Z=B.Z; P.Height=B.Y; P.Vx=B.Vx; P.Vz=B.Vz;
        }
    }

    void Wake(const FVigilField& Zone, const FVigilBody* Focus)
    {
        // The field keeps its original heading while the pilot prepares
        // the other side. Interpolate the complete 14 m over 84 ticks.
        const float DX=Zone.Tx-Zone.X, DZ=Zone.Tz-Zone.Z;
        const float Span=std::sqrt(DX*DX+DZ*DZ);
        if (Span<.01f || Zone.Until<=Zone.Start) return;
        const float Alpha=(Tick-Zone.Start+.5f)/(Zone.Until-Zone.Start);
        const float X=Zone.X+DX*Alpha, Z=Zone.Z+DZ*Alpha;
        // Make room for the listener's own defence. The next raised oar,
        // the red pair and the water heard by another player remain intact.
        const float Wash=Focus && (Focus->Action==TEXT("dodge") ||
            Focus->Action==TEXT("perfect_guard")) ? .36f : 1.f;
        if (Zone.Kind==TEXT("sounder_breaker"))
        {
            Loop(Zone.Id,"sounder_wake",{X,Z},1.03f*Wash,.81f,1.45f);
            return;
        }
        const float Port=Zone.Kind==TEXT("sounder_port") ? 1.f : -1.f;
        const float SideX=Port*DZ/Span, SideZ=-Port*DX/Span;
        const float Lateral=(Packet.Ear.X-X)*SideX+(Packet.Ear.Z-Z)*SideZ;
        // Leave a hollow in the wash inside (.3,2.5). Close the last
        // forty centimetres gradually, without a click at either edge.
        const float Weight=Wash*(.27f+.73f*Unit((std::abs(Lateral-1.4f)-.7f)/.4f));
        Loop(Zone.Id,"sounder_wake",{X-1.95f*SideX,Z-1.95f*SideZ},Weight*.86f,.96f,1.3f);
        Loop(Zone.Id,"sounder_foam",{X+3.35f*SideX,Z+3.35f*SideZ},Weight*.71f,1.11f,1.3f);
    }

    void Fields(const FVigilFrame& F)
    {
        for (const FVigilField& Zone : F.Fields)
        {
            if (Zone.Kind==TEXT("lost_name") || Zone.Kind==TEXT("carried_name")) { Wick(Zone); continue; }
            if (Tick<Zone.Start || Tick>=Zone.Until) continue;
            const FName Kind=Zone.Kind;
            if (SideStroke(Kind) || Kind==TEXT("sounder_breaker")) { Wake(Zone,F.Find(FocusId)); continue; }
            const bool River=Kind==TEXT("burning_river");
            const FPoint At(River || Kind==TEXT("tide") ? Packet.Ear.X : Zone.X, Zone.Z);
            FSpot* Slot=&Spots[0];
            for (FSpot& S : Spots)
            {
                if (S.Id==Zone.Id) { Slot=&S; break; }
                if (S.Last<Slot->Last) Slot=&S;
            }
            const bool Fresh=Slot->Id!=Zone.Id;
            const int Age=Tick-Zone.Start;
            if (Fresh && Age<15)
            {
                if (Kind==TEXT("illuminate"))
                {
                    // A real page, never the cast alone. Shorten the phrase
                    // on late snapshots. The burst still needs its own event.
                    const float Pitch=std::min(1.54f, 30.f/(30-Age));
                    Play("codex_mark", At, 1.02f, Pitch, 0, 1.91f);
                }
                else if (Kind==TEXT("wire") || Kind==TEXT("caltrops")) Play("wire", At, .79f);
                else if (Kind==TEXT("dome")) Play("hit_glass_heavy", At, .71f, .86f);
                else if (Kind==TEXT("oil")) Play("oil", At, .93f);
                else if (Kind==TEXT("standard") && Zone.By>0 && Zone.R>3.95f && Zone.R<4.05f)
                {
                    const FVigilBody* Owner=F.Find(Zone.By);
                    if (Owner && Owner->Live() && Owner->Boons.Contains(TEXT("carry_standard")))
                    {
                        Play("cloth", At, 1.61f, .81f, .038f, 1.46f);
                        Play("fleck_gold", At, 1.23f, 1.19f, .19f, 1.46f);
                    }
                }
                else if (Kind==TEXT("tide")) Play("tide", At, .86f);
                else if (River) Play("ignite", At, .86f);
            }
            if (Kind==TEXT("dome")) Loop(Zone.Id, "dome_hold", At, .83f);
            // Crossings instead of exact-tick equality also cover 20 Hz clients.
            const int Previous=Fresh ? -1 : Slot->Last-Zone.Start;
            const auto Pulse = [&](int Period)
            {
                return Previous<0 ? Age<Period : Age/Period>Previous/Period;
            };
            if (Kind==TEXT("rain") && Pulse(12))
                Play((Age/12)%2 ? "hit_glass_light" : "arrow_pass", At, .57f);
            else if ((River || (Kind==TEXT("oil") && Zone.Lit) || Kind==TEXT("fire")) && Pulse(34))
                Play("ember", At, River ? .62f : .47f, .96f);
            *Slot={Zone.Id, Tick};
        }
    }

    void Place(const FVigilFrame& F, float Seconds)
    {
        if (Lamps>=0 && F.Lamps!=Lamps)
        {
            // Same coordinates and bit order as VigilEnemies. Keep the closest
            // change when an extinction attack affects several at once.
            static constexpr float Sites[12][2]={
                {-7.5f,15},{7.5f,15},{-10.5f,5},{0,9},{10.5f,5},{-5,0},
                {5,0},{-10.5f,-5},{0,-9},{10.5f,-5},{-7.5f,-15},{7.5f,-15}};
            float Best=1000;
            int Index=-1;
            for (int I=0; I<12; ++I)
            {
                if (!((F.Lamps^Lamps)&(1<<I)) || (QuietLamps&(1<<I))) continue;
                const float D=Packet.Ear.Distance({Sites[I][0], Sites[I][1]});
                if (D<Best) { Best=D; Index=I; }
            }
            if (Index>=0 && F.Phase==TEXT("wave"))
                Play(F.Lamps&(1<<Index) ? "lamp_lit" : "lamp_out", {Sites[Index][0],Sites[Index][1]}, 1, 1, 0, 2);
        }
        Lamps=F.Lamps;
        if (F.Flood>.025f && !WasFlooded) Play("tide", {Packet.Ear.X,Packet.Ear.Z-3}, 1.07f);
        WasFlooded=F.Flood>.025f;
        RoomTime-=Seconds;
        if (RoomTime<=0)
        {
            RoomTime=6.5f+Random()*7.8f;
            const EAir Air=Packet.Ear.Air;
            const char* Spot=Air==EAir::Narthex ? "narthex_work" :
                Air==EAir::Drowned && Random()<.69f ? "tide" :
                Air==EAir::Burning && Random()<.67f ? "embers_high" : "vault";
            const float Angle=Random()*TwoPi;
            Play(Spot, {Packet.Ear.X+std::sin(Angle)*6, Packet.Ear.Z+std::cos(Angle)*7},
                 Packet.Ear.LooseName && Air==EAir::Burning ? .26f : .88f, 1);
        }
    }

public:
    void UI(FName Action)
    {
        static const FName Short[] = {TEXT("move"), TEXT("select"), TEXT("confirm"), TEXT("back"),
            TEXT("buy"), TEXT("equip"), TEXT("tile")};
        static const FName Long[] = {TEXT("ui_move"), TEXT("ui_select"), TEXT("ui_confirm"), TEXT("ui_back"),
            TEXT("ui_buy"), TEXT("ui_equip"), TEXT("ui_tile")};
        for (int I=0; I<7; ++I)
        {
            if (Action!=Short[I] && Action!=Long[I]) continue;
            if (PendingUI<8 && (!PendingUI || ArmedUI[PendingUI-1]!=I)) ArmedUI[PendingUI++]=I;
            break;
        }
    }

    void Update(const FBank& InBank, const FVigilFrame& F, float DeltaSeconds, bool NewNight, FQueue& Queue)
    {
        Bank=&InBank;
        Packet.Count=0;
        const bool Changed=NewNight || F.Tick+30<LastTick;
        Packet.Reset=Changed || RetryReset;
        if (Changed)
        {
            for (FPerformer& P : Performers) P=FPerformer{};
            for (FSpot& S : Spots) S=FSpot{};
            Packet.BellStop=EBellStop::None;
            Lamps=LastTick=-1;
            LastEmber=-200;
            LastRing=-600;
            Anchor=CountIn=0;
            LastBoon=LastOath=-1;
            Chords=0;
            FootBudget=TellBudget=RoomTime=3;
            WasRung=WasFlooded=PendingRing=false;
            PlayedDawn=false;
            Keeper=FKeeper{};
            JamTick=-1;
        }
        ++Serial;
        Tick=F.Tick;
        LocalId=F.LocalId;
        const FVigilBody* Player=F.Local();
        // Follow the same spectator as the camera. Keep personal rewards
        // and the decision to ring out bound to the actual local fighter.
        const FVigilBody* Focus=Player;
        if (!Focus || Focus->Out || Focus->RungOut)
            for (const FVigilBody& B : F.Bodies)
                if (Hero(BodyOf(B.Kind)) && B.Live()) { Focus=&B; break; }
        FocusId=Focus ? Focus->Id : LocalId;
        const float Health=Focus ? Unit(Focus->Hp/std::max(1.f, Focus->MaxHp)) : 1;
        const bool Hub=F.Phase==TEXT("hub") || F.Phase==TEXT("waiting");
        FListener& Ear=Packet.Ear;
        Ear=FListener{};
        Ear.Master=Unit(F.Volume); Ear.Effects=Unit(F.Effects);
        Ear.Music=Unit(F.Music); Ear.Ambience=Unit(F.Ambience);
        Ear.EyeX=static_cast<float>(-.01*F.Camera.Y);
        Ear.EyeZ=static_cast<float>(.01*F.Camera.X);
        Ear.X=Focus ? Focus->X : Ear.EyeX;
        Ear.Z=Focus ? Focus->Z : Ear.EyeZ;
        const float Turn=static_cast<float>(F.View.Yaw)*(TwoPi/360.f);
        Ear.ForwardX=-std::sin(Turn); Ear.ForwardZ=std::cos(Turn);
        Ear.Air=Hub ? EAir::Narthex : F.State==TEXT("drowned") ? EAir::Drowned :
            F.State==TEXT("burning") ? EAir::Burning : EAir::Gilded;
        Ear.Watch=F.Watch; Ear.Lamps=F.Lamps&4095;
        Ear.Paused=F.Paused && !F.Online;
        Ear.Safe=!F.Fighting();
        Ear.Dawn=F.DawnSeconds>=0 && VigilDawn::Eligible(F);
        Ear.KeeperDawn=Ear.Dawn && F.Watch==12 && F.Keeper;
        QuietLamps=Keeper.Locked;
        Keeper.Locked=0;
        int Hostiles=0;
        float Close=0;
        const int Coda=!Changed && F.Boss && F.Phase==TEXT("wave") && SoloWatch==F.Watch ? Soloist : -1;
        Soloist=-1;
        SoloWatch=F.Watch;
        for (const FVigilBody& B : F.Bodies)
        {
            // Let a visible defeated boss finish its own cadence. This is
            // scoped to that same body and wave, never the next count-in.
            const bool Live=B.Live();
            if (!Live && (B.Id!=Coda || Ear.Boss!=EBoss::None)) continue;
            const EBody Kind=BodyOf(B.Kind);
            if (Hero(Kind) || Kind==EBody::Unknown || Kind==EBody::Post) continue;
            if (Live)
            {
                ++Hostiles;
                Close+=Unit(1.f-Ear.Distance(Point(B))*.1f);
            }
            if (Boss(Kind) && !(Kind==EBody::Empress && B.Variant!=0))
            {
                Soloist=B.Id;
                Ear.Boss=Kind==EBody::Warden ? EBoss::Warden : Kind==EBody::Empress ? EBoss::Empress :
                         Kind==EBody::Quadriga ? EBoss::Quadriga :
                         Kind==EBody::Bellfounder ? EBoss::Bellfounder :
                         Kind==EBody::Sounder ? EBoss::Sounder :
                         Kind==EBody::Horologist ? EBoss::Horologist :
                         Kind==EBody::Keeper ? EBoss::Keeper : EBoss::Echo;
                if (Live && Kind==EBody::Keeper) FindName(F,B);
                Ear.Phase=Live ? std::max(1, B.Phase) : 1;
                if (Kind==EBody::Horologist && B.Action==TEXT("hour_eclipse") &&
                    std::max(Tick,B.FrozenUntil)-B.ActionTick<60) Ear.Phase=1;
            }
        }
        // Optional selections persist for a whole night. Use them only on
        // their own Watch during an empty boss wave or its count-in.
        if (F.Boss && Ear.Boss==EBoss::None && F.Fighting())
            Ear.Boss=F.Original ? EBoss::Warden :
                     F.Watch==3 && F.Bellfounder ? EBoss::Bellfounder :
                     F.Watch==6 && F.Sounding ? EBoss::Sounder :
                     F.Watch==9 && F.Hour ? EBoss::Horologist :
                     F.Watch==12 && F.Keeper ? EBoss::Keeper :
                     F.Watch<6 ? EBoss::Warden : F.Watch<9 ? EBoss::Empress :
                     F.Watch<12 ? EBoss::Quadriga : EBoss::Echo;
        Ear.Intensity=F.Phase==TEXT("wave") ?
            Unit(.235f+.045f*std::min(8, F.Watch)+.075f*(F.Wave-1)
                +.032f*std::min(9, Hostiles)+.052f*Close+.185f*(1-Health)) : .106f;

        if (!Ear.Paused)
        {
            const float Seconds=std::clamp(DeltaSeconds, 0.f, .25f);
            FootBudget=std::min(3.f, FootBudget+Seconds*7.5f);
            TellBudget=std::min(3.f, TellBudget+Seconds*3.7f);
            // Reserve the opening before a full last frame of impacts.
            if (Ear.Dawn && !PlayedDawn) FirstLight();
            const bool HoldRing=Hub || ReserveEnding(F,Player);
            for (const FVigilEvent& E : F.Events)
            {
                if (HoldRing && E.Type==TEXT("ringOut")) continue;
                if (Tick-E.Tick<=60 || E.Type==TEXT("over") || E.Type==TEXT("ringOut")) Event(F,E);
            }
            // A short queue stall at the winning tick must not turn a
            // confirmed opening into silence. Never replay across a pause,
            // mute, new wave or a long device sleep.
            if (JamTick>=0 && Tick-JamTick<=12 && Ear.Effects>0 && F.Phase==TEXT("wave"))
                Play("hour_broken",JamAt,1.13f,1,0,2.85f,EAccent::Axis);
            else JamTick=-1;
            if (!HoldRing && Player && Player->RungOut) Ring();
            if (!WasRung || (F.Online && F.Fighting() && Focus!=Player))
            {
                const int Due=F.Phase==TEXT("breath") ? F.Until : F.NextWave;
                const int SecondsLeft=Due>Tick ? (Due-Tick+59)/60 : 0;
                if (SecondsLeft!=CountIn && SecondsLeft>0 && SecondsLeft<=3 && F.Fighting())
                    Play("count_tick", {}, .75f, 1.f+.03f*(3-SecondsLeft));
                CountIn=SecondsLeft;
                if (F.Fighting())
                {
                    Host(F);
                    Motion(F);
                    Fields(F);
                    if (Focus && Focus->Live() && Health<.285f)
                        Loop(-1, "heartbeat", {}, .32f+(.285f-Health)*2, 1.f+(.285f-Health)*.84f);
                }
                if (!Ear.Dawn) Place(F, Seconds);
            }
            LastTick=Tick;
        }
        static constexpr const char* Names[]={"ui_move", "ui_select", "ui_confirm", "ui_back",
                                               "ui_buy", "ui_equip", "ui_tile"};
        if (PendingRing && !Ear.Paused)
        {
            // This is the local player's ending. Even a saturated attack
            // frame must have room for the strike and the responding music.
            Packet.Count=0;
            Ear.Dawn=false;
            Play("ring_city", {}, 1, 1, 0, 1, EAccent::Ring);
            Play("sting_ring");
        }
        else for (int I=0; I<PendingUI; ++I) Play(Names[ArmedUI[I]]);
        PendingUI=0;
        const bool Sent=Queue.Push(Packet);
        // Like a ring-out, a choke must survive a temporarily full device queue.
        if (Sent) Packet.BellStop=EBellStop::None;
        if (Sent || Ear.Paused) JamTick=-1;
        if (Sent && !Ear.Paused) PendingRing=false;
        if (Sent && !Ear.Paused) PlayedDawn=Ear.Dawn;
        RetryReset=!Sent && Packet.Reset;
    }
};
}
