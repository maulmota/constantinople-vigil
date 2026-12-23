#include "VigilDrill.h"
#include "VigilCombat.h"
#include "VigilSim.h"

namespace VigilDrill
{
namespace
{
    struct FRole
    {
        const TCHAR* Kind;
        const TCHAR* Name;
    };
    constexpr FRole Roles[] =
    {
        {TEXT("martim"), TEXT("Martim Anes")},
        {TEXT("toxotes"), TEXT("Eudokia")},
        {TEXT("kandelaptes"), TEXT("Thekla")},
        {TEXT("varangian"), TEXT("Ragna")},
        {TEXT("spatharios"), TEXT("Niketas")},
        {TEXT("melodos"), TEXT("Irene")},
        {TEXT("alchemist"), TEXT("Yusuf")}
    };

    constexpr int32 Count = UE_ARRAY_COUNT(Roles) * 3;
    constexpr int32 Armaments = Count + 2;
    constexpr const TCHAR* Sets[] = {TEXT("mattock"), TEXT("crossbow"), TEXT("codex")};
    constexpr int32 Keys[] = {VigilButton::SkillQ, VigilButton::SkillE, VigilButton::SkillR};
    FName Ability(int32 Index)
    {
        if (Index == Count) return TEXT("water");
        if (Index == Count + 1) return TEXT("glass");
        if (Index >= Armaments)
        {
            const int32 Set = Index - Armaments;
            return VigilCombat::Kit(Roles[Set].Kind, Sets[Set]).Skills[0].Id;
        }
        return VigilCombat::Kit(Roles[Index / 3].Kind).Skills[Index % 3].Id;
    }

    int32 Select(FName Drill, int32 Number)
    {
        if (Drill == TEXT("all")) return Number % Count;
        if (Drill == TEXT("chords")) return Count + Number % 2;
        if (Drill == TEXT("water")) return Count;
        if (Drill == TEXT("glass")) return Count + 1;
        if (Drill == TEXT("armaments")) return Armaments + Number % int32(UE_ARRAY_COUNT(Sets));
        for (int32 J = 0; J < int32(UE_ARRAY_COUNT(Sets)); ++J)
            if (Drill == Sets[J] || Drill == Ability(Armaments + J)) return Armaments + J;
        for (int32 J = 0; J < Count / 3; ++J)
        {
            if (Drill == Roles[J].Kind) return J * 3 + Number % 3;
            for (int32 K = J * 3; K < J * 3 + 3; ++K)
                if (Drill == Ability(K)) return K;
        }
        return INDEX_NONE;
    }

    FName Setting(FName Hero, FName Move)
    {
        if (Hero == TEXT("toxotes") || Move == TEXT("vespers") || Move == TEXT("brine") ||
            Move == TEXT("flashpoint") || Move == TEXT("water")) return TEXT("drowned");
        if (Move == TEXT("spill_oil") || Move == TEXT("wildfire") || Move == TEXT("shipbreaker"))
            return TEXT("burning");
        return TEXT("gilded");
    }

    // Only initial conditions are assigned here. All hits, telegraphs, shots,
    // field lifetimes, counters and follow-ups come from the normal simulation.
    void Begin(FVigilSim& S, int32 Id, int32 Index)
    {
        const auto& Who = Roles[Index < Count ? Index / 3 : Index >= Armaments ? Index - Armaments : 0];
        const FName Move = Ability(Index);
        const int32 Clock = S.Tick;
        // This Glass seed puts the first thrust inside Cut Glass's extra
        // eight percentage points at ordinary equipment and a 6% base crit.
        const int32 Seed = Move == TEXT("glass") ? 1157 : 1150 + Index;
        S.Reset(Seed, Setting(Who.Kind, Move), TEXT("dusk"));
        S.NightId.Reset();
        S.Tick = S.WaveStart = Clock;
        S.Next = Id;
        FVigilBuild Build;
        Build.Hero = Who.Kind;
        if (Index >= Armaments) Build.WeaponSet = Sets[Index - Armaments];
        auto& P = S.AddHero(Build, Who.Name);
        P.SpawnTick = Clock;
        P.Fervour = P.MaxFervour;
        P.PrevZ = P.Z = 9;
        P.Act(Clock, TEXT("locomotion"));
        if (Move == TEXT("harvest") || Move == TEXT("vespers") || Move == TEXT("raise_dome") || Move == TEXT("iron_oath"))
            P.Hp -= 35;

        if (Move == TEXT("vespers"))
        {
            FVigilBuild Friend;
            auto& Ally = S.AddHero(Friend, Roles[0].Name);
            Ally.PrevX = Ally.X = -1.76f;
            Ally.PrevZ = Ally.Z = P.Z - 1.19f;
            Ally.SpawnTick = Ally.DeathTick = Clock;
            Ally.Hp = 0; Ally.SecondWind = false; Ally.DownUntil = Clock + SceneTicks;
            Ally.Act(Clock, TEXT("down"));
        }
        S.Phase = TEXT("wave");
        S.Wave = 1;
        S.Waves = 2; // A single encounter without the ordinary timed reinforcements.
        if (Move == TEXT("wildfire"))
            S.HazardTicks = 1079; // The normal river scheduler warns on step one and lights on step 91.

        const FName Rower = TEXT("drowned_oarsman"), Archer = TEXT("cinder_archer"), Bronze = TEXT("bronze_sentinel");
        const FName Mourner = TEXT("marble_mourner");
        const auto Place = [&](FName Kind, float X, float Ahead, int32 Ready = 90)
        {
            auto& Enemy = S.Spawn(Kind, X, P.Z - Ahead);
            Enemy.Act(Clock, TEXT("locomotion"));
            Enemy.Enemy.Ready = Clock + Ready;
        };
        if (Move == TEXT("shoulder_break"))
        {
            Place(Rower, 0, 2.9f, 200);
            Place(Mourner, -.62f, 5.32f, 199);
            Place(Bronze, 1.7f, 7.2f, 221);
        }
        else if (Move == TEXT("pinning_roll"))
        {
            Place(Rower, 0, 4.5f, 189);
            Place(Bronze, -.63f, 9.5f, 196);
            Place(Mourner, 1.9f, 8.f, 168);
        }
        else if (Move == TEXT("illuminate"))
        {
            Place(Mourner, 0, 7.f, 181);
            Place(Rower, -1.63f, 7.37f, 192);
            Place(Bronze, 1.58f, 7.75f, 197);
        }
        else if (Move == TEXT("water"))
        {
            P.Boons.Add(TEXT("undertow")); P.Boons.Add(TEXT("cool_blood")); P.Boons.Add(TEXT("river_step"));
            P.Stamina = P.MaxStamina - 42;
            Place(Mourner, 0, 2.53f);
            VigilCombat::Apply(S, P, TEXT("soaked"), P.Id);
            VigilCombat::Apply(S, S.Bodies.Last(), TEXT("soaked"), P.Id);
            Place(Bronze, 2.32f, 6.64f, 211);
        }
        else if (Move == TEXT("glass"))
        {
            P.Boons.Add(TEXT("cut_glass")); P.Boons.Add(TEXT("clear_pane")); P.Boons.Add(TEXT("starfall"));
            Place(Rower, 0, 1.48f, 33);
            // Stagger the two enemies laterally so the reflected volley
            // clears the attacker and curves into its wounded neighbour.
            Place(Mourner, -3.84f, 4.38f, 173);
            auto& Wounded = S.Bodies.Last();
            Wounded.Hp = .29f * Wounded.MaxHp;
        }
        else if (Move == TEXT("mirror_guard"))
        {
            Place(Rower, 0, 1.48f, 33); Place(Bronze, -1.9f, 8.3f, 136);
        }
        else if (Move == TEXT("shield_rush") || Move == TEXT("needle_step") || Move == TEXT("keel_splitter"))
        {
            // A watched Mourner holds the line without a scripted movement override.
            Place(Mourner, 0, 3.5f); Place(Rower, -.38f, 7.1f); Place(Bronze, .2f, 9.2f, 130);
        }
        else if (Move == TEXT("silk_cut") || Move == TEXT("plant_standard") || Move == TEXT("iron_oath"))
        {
            Place(Mourner, .16f, 1.88f); Place(Rower, -1.35f, 5.7f); Place(Bronze, 2.15f, 6.32f, 128);
        }
        else if (Move == TEXT("roll_shot") || Move == TEXT("rain") || Move == TEXT("mark"))
        {
            Place(Bronze, 0, 10.3f); Place(Rower, -1.4f, 9.6f); Place(Rower, 1.4f, 9.6f);
        }
        else if (Move == TEXT("raise_dome") || Move == TEXT("gold_leaf"))
        {
            Place(Archer, -2.95f, 12, 84); Place(Bronze, .9f, 7.1f); Place(Rower, -1.18f, 7.7f);
        }
        else if (Move == TEXT("wildfire") || Move == TEXT("shipbreaker"))
        {
            Place(Bronze, 0, 10.1f); Place(Rower, -2.4f, 10.8f); Place(Rower, 2.4f, 10.8f);
        }
        else if (Move == TEXT("brine") || Move == TEXT("spill_oil") || Move == TEXT("flashpoint") || Move == TEXT("peal"))
        {
            Place(Bronze, 0, 6.75f); Place(Rower, -1.7f, 7.65f); Place(Rower, 1.7f, 7.65f);
        }
        else
        {
            Place(Rower, 0, 4.9f); Place(Rower, -1.75f, 5.64f); Place(Bronze, 1.85f, 6.32f, 128);
        }
        S.EnemiesLeft = S.Bodies.Num() - S.Party();
        // The actors are already in the nave when the camera cuts in.
        S.Events.Reset();
    }

    FVigilInput Command(const FVigilSim& S, const FVigilBody& P, int32 Index, int32 Tick)
    {
        FVigilInput I;
        I.Seq = S.Tick + 1;
        const FName Move = Ability(Index);
        if (Index >= Armaments)
        {
            // Q, a short ordinary attack, then a full heavy. Keep the sight
            // on the front rank while preserving both hands' reload poses.
            if (Tick == CastTick)
            {
                I.Buttons = VigilButton::SkillQ;
                if (Move == TEXT("pinning_roll")) I.Mz = 1;
            }
            if (Tick == 131) I.Buttons = VigilButton::Light;
            if (Tick >= 190 && Tick < 248) I.Buttons = VigilButton::HeavyHold;
            if (S.Bodies.Num() > 1 && S.Bodies[1].Live()) I.LockId = S.Bodies[1].Id;
            return I;
        }
        if (Index >= Count)
        {
            const bool Water = Index == Count;
            if (Water && Tick == 200)
            {
                I.Buttons = VigilButton::Dodge;
                I.Mx = 1;
            }
            else if (!Water && Tick < 120)
            {
                for (const auto& W : S.Warnings)
                    if (!W.Red && W.Lands >= S.Tick && W.Lands - S.Tick <= 4) I.Buttons = VigilButton::Guard;
            }
            else if (Water ? Tick == CastTick || Tick == 91 || Tick == 122 : Tick == 143)
            {
                I.Buttons = VigilButton::Light;
                if (S.Bodies.Num() > 1 && S.Bodies[1].Live()) I.LockId = S.Bodies[1].Id;
            }
            return I;
        }
        if (Tick == CastTick) I.Buttons = Keys[Index % 3];
        if (Move == TEXT("wildfire"))
            I.Aim = UE_PI + .21f * FMath::Sin(.049f * FMath::Max(0, Tick - 88));
        // Use Brine to prepare wet targets for Flashpoint.
        if (Move == TEXT("flashpoint") && Tick == 4) I.Buttons = VigilButton::SkillQ;
        // Make the staff's full charge and release visible through the glass.
        // The dome and subsequent shatter still use their normal timers.
        if (Move == TEXT("raise_dome") && Tick >= 122 && Tick < 188)
            I.Buttons = VigilButton::HeavyHold;
        if (Move == TEXT("roll_shot")) I.Mz = Tick == CastTick ? 1.f : 0.f;
        const bool Follow = Move == TEXT("mark") || Move == TEXT("spill_oil") || Move == TEXT("iron_oath") ||
                            Move == TEXT("brine") || Move == TEXT("plant_standard") || Move == TEXT("mirror_guard");
        if (Follow && (Tick == 111 || Tick == 153 || Tick == 195))
        {
            I.Buttons = VigilButton::Light;
            float Best = 400;
            for (const auto& B : S.Bodies)
            {
                if (B.IsHero() || !B.Live()) continue;
                const float D = B.Conditions & VigilCondition::Marked ? 0 :
                    FMath::Square(P.X - B.X) + FMath::Square(P.Z - B.Z);
                if (D >= Best || B.Z > P.Z) continue;
                I.Aim = FMath::Atan2(B.X - P.X, B.Z - P.Z);
                I.LockId = B.Id;
                Best = D;
            }
        }
        return I;
    }
}

bool Input(FVigilSim& S, int32 FighterId, FName Drill)
{
    if (S.Online || FighterId < 1 || S.Tick < 0) return false;
    const int32 Index = Select(Drill, S.Tick / SceneTicks);
    if (Index == INDEX_NONE) return false;
    const int32 Offset = S.Tick % SceneTicks;
    if (!Offset) Begin(S, FighterId, Index);
    if (const auto* Hero = S.Find(FighterId))
        S.Input(FighterId, Command(S, *Hero, Index, Offset + 1));
    return !Offset;
}

// Make the audio review clock reproducible. The short names loop one scene,
// while "chords" plays Water and then Glass with the same local cue times.
static bool CheckChords(FString& Error)
{
    struct FCue
    {
        const TCHAR* Type;
        const TCHAR* Move;
        int32 Tick, Count;
        int32 Heard = 0;
    };
    for (bool Combined : {false, true})
    {
        FVigilSim S;
        for (int32 Scene = 0; Scene < 2; ++Scene)
        {
            if (!Combined) S.Tick = 0;
            const int32 Start = S.Tick;
            const FName Group = Ability(Count + Scene);
            const FName Drill = Combined ? FName(TEXT("chords")) : Group;
            FCue Water[] =
            {
                {TEXT("impact"), TEXT("cool_blood"), 71, 1},
                {TEXT("impact"), TEXT("undertow"), 148, 1},
                {TEXT("impact"), TEXT("water_echo"), 178, 1},
                {TEXT("hit"), TEXT("water_echo"), 178, 1},
                {TEXT("dodge"), TEXT("river_step"), 200, 1}
            };
            FCue Glass[] =
            {
                {TEXT("hit"), TEXT("overhead"), 79, 1},
                {TEXT("loose"), TEXT("clear_pane"), 79, 3},
                {TEXT("hit"), TEXT("clear_pane"), 96, 3},
                {TEXT("land"), TEXT("clear_pane"), 96, 3},
                {TEXT("hit"), TEXT("thrust_1"), 154, 1},
                {TEXT("loose"), TEXT("starfall"), 154, 2},
                {TEXT("hit"), TEXT("starfall"), 166, 2},
                {TEXT("land"), TEXT("starfall"), 166, 2}
            };
            FCue* Cues = Scene ? Glass : Water;
            const int32 Num = Scene ? UE_ARRAY_COUNT(Glass) : UE_ARRAY_COUNT(Water);
            for (int32 Tick = 1; Tick <= SceneTicks; ++Tick)
            {
                S.Events.Reset();
                const bool Reset = Input(S, 1, Drill);
                if (Reset != (Tick == 1) || S.Online || !S.NightId.IsEmpty() || !S.Local() ||
                    S.Local()->SpawnTick != Start || S.Local()->Boons.Num() != 3 ||
                    (Reset && (S.Shots.Num() || S.Fields.Num() || S.Warnings.Num())))
                {
                    Error = FString::Printf(TEXT("Unclean chord drill boundary on %s"), *Group.ToString());
                    return false;
                }
                S.Step();
                for (const auto& E : S.Events)
                {
                    for (int32 I = 0; I < Num; ++I)
                    {
                        FCue& Cue = Cues[I];
                        if (E.Type != Cue.Type || E.Move != Cue.Move) continue;
                        const bool Parry = E.Move == TEXT("overhead");
                        const bool Shard = E.Move == TEXT("clear_pane") || E.Move == TEXT("starfall");
                        if (Tick != Cue.Tick || S.Tick != Start + Tick ||
                            (Parry ? E.Target != 1 || E.Weight != TEXT("perfect") : E.By != 1) ||
                            (E.Move == TEXT("cool_blood") && E.Amount != 8) ||
                            (E.Move == TEXT("thrust_1") && !E.Crit) ||
                            (Shard && E.Type != TEXT("land") && E.Target != 3))
                        {
                            Error = FString::Printf(TEXT("Unexpected %s %s at chord tick %d"), Cue.Type, Cue.Move, Tick);
                            return false;
                        }
                        ++Cue.Heard;
                    }
                }
            }
            for (int32 I = 0; I < Num; ++I)
            {
                const FCue& Cue = Cues[I];
                if (Cue.Heard != Cue.Count)
                {
                    Error = FString::Printf(TEXT("Expected %d %s %s events, saw %d"), Cue.Count, Cue.Type, Cue.Move, Cue.Heard);
                    return false;
                }
                if (Combined)
                    UE_LOG(LogTemp, Display,
                        TEXT("VIGIL_CHORD_CUE group=%s type=%s move=%s count=%d tick=%d global_tick=%d seconds=%.3f"),
                        *Group.ToString(), Cue.Type, Cue.Move, Cue.Heard, Cue.Tick, Start + Cue.Tick, (Start + Cue.Tick) / 60.);
            }
        }
    }
    return true;
}

static bool CheckArmaments(FString& Error)
{
    FVigilSim S;
    constexpr const TCHAR* Regular[] = {TEXT("mattock_1"), TEXT("bolt_1"), TEXT("glyph_1")};
    constexpr const TCHAR* Heavy[] = {TEXT("mattock_heavy"), TEXT("quarrel"), TEXT("palimpsest")};
    constexpr int32 Release[] = {72, 87, 74};
    for (int32 Scene = 0; Scene < int32(UE_ARRAY_COUNT(Sets)); ++Scene)
    {
        const int32 Base = S.Tick;
        const FName Set = Sets[Scene], Move = Ability(Armaments + Scene);
        if (Select(Set, 1) != Armaments + Scene || Select(Move, 2) != Armaments + Scene)
        {
            Error = FString::Printf(TEXT("Invalid armament drill selection for %s"), Sets[Scene]);
            return false;
        }
        bool Cast = false, ReleaseSeen = false, RegularSeen = false, HeavySeen = false;
        bool Mark = false, Special = false, HeavyEffect = false;
        int32 Contacts = 0;
        for (int32 Tick = 1; Tick <= SceneTicks; ++Tick)
        {
            S.Events.Reset();
            const bool Reset = Input(S, 1, TEXT("armaments"));
            if (Reset != (Tick == 1) || !S.Local() || S.Local()->Build.WeaponSet != Set ||
                S.Local()->Kind != Roles[Scene].Kind || S.Local()->SpawnTick != Base ||
                S.Online || !S.NightId.IsEmpty() || (Reset && (S.Shots.Num() || S.Fields.Num() || S.Warnings.Num())))
            {
                Error = FString::Printf(TEXT("Unclean armament drill boundary on %s"), Sets[Scene]);
                return false;
            }
            S.Step();
            if (Scene == 0 && S.Bodies.Num() > 1) Mark |= S.Bodies[1].Y > .31f;
            if (Scene == 1 && S.Bodies.Num() > 1) Mark |= (S.Bodies[1].Conditions & VigilCondition::Pinned) != 0;
            if (Scene == 2)
                for (const auto& Field : S.Fields)
                    Mark |= Field.Kind == Move && Field.Until - Field.Start == 30 && Field.R == 2.4f;
            for (const auto& E : S.Events)
            {
                if (E.By != 1) continue;
                if (E.Move == Move)
                {
                    Cast |= E.Type == TEXT("skill") && Tick == CastTick;
                    ReleaseSeen |= E.Type == TEXT("swing") && Tick == Release[Scene];
                    Contacts += E.Type == TEXT("hit");
                }
                RegularSeen |= E.Move == Regular[Scene] && E.Type == TEXT("hit");
                HeavySeen |= E.Move == Heavy[Scene] && E.Type == TEXT("hit");
                if (Scene == 0)
                {
                    Special |= E.Type == TEXT("hit") && E.Move == Move;
                    HeavyEffect |= E.Type == TEXT("impact") && E.Move == Heavy[Scene] && E.Radius >= 2.2f;
                }
                else if (Scene == 1)
                {
                    Special |= E.Type == TEXT("impact") && E.Move == TEXT("windlass") && Tick > Release[1] && Tick < 131;
                    HeavyEffect |= E.Type == TEXT("loose") && E.Move == Heavy[Scene] && E.Kind == TEXT("bolt");
                }
                else
                {
                    Special |= E.Type == TEXT("impact") && E.Move == Move && Tick == Release[2] + 30;
                    HeavyEffect |= E.Type == TEXT("loose") && E.Move == Heavy[Scene] && E.Kind == TEXT("glass_script");
                }
                if (E.Type == TEXT("impact") || E.Type == TEXT("loose") || E.Type == TEXT("swing") ||
                    (E.Type == TEXT("hit") && E.Move == Move))
                {
                    UE_LOG(LogTemp, Display,
                        TEXT("VIGIL_ARMAMENT_CUE set=%s type=%s move=%s tick=%d global_tick=%d seconds=%.3f"),
                        Sets[Scene], *E.Type.ToString(), *E.Move.ToString(), Tick, S.Tick, S.Tick / 60.);
                }
            }
        }
        if (!Cast || !ReleaseSeen || !RegularSeen || !HeavySeen || !Special || !Mark || !HeavyEffect ||
            Contacts < (Scene == 2 ? 2 : 1) || S.Tick != Base + SceneTicks)
        {
            Error = FString::Printf(TEXT("Missing weapon contact or special effect in %s drill (%d %d %d %d %d %d %d, hits %d)"),
                                    Sets[Scene], Cast, ReleaseSeen, RegularSeen, HeavySeen, Special, Mark, HeavyEffect, Contacts);
            return false;
        }
    }
    return true;
}

bool Check(FString& Error)
{
    FVigilSim S;
    S.Online = true;
    if (Input(S, 1, TEXT("all")) || !S.Online || S.Bodies.Num())
    {
        Error = TEXT("Design review was allowed into an online game");
        return false;
    }
    S.Online = false;
    for (int32 Scene = 0; Scene < Count; ++Scene)
    {
        const FName Skill = Ability(Scene);
        const auto& Who = Roles[Scene / 3];
        if (Select(Skill, 0) != Scene || Select(Who.Kind, Scene % 3) != Scene)
        {
            Error = FString::Printf(TEXT("Invalid drill selection for %s"), *Skill.ToString());
            return false;
        }
        bool Fired = false, Connected = false, Counter = false, Ignited = false;
        bool Revived = false, Shattered = false, River = false;
        int32 Shots = 0, Marked = 0;
        for (int32 Tick = 1; Tick <= SceneTicks; ++Tick)
        {
            S.Events.Reset();
            const bool Reset = Input(S, 1, TEXT("all"));
            if (Reset != (Tick == 1) || !S.NightId.IsEmpty() || !S.Local() ||
                S.Local()->Kind != Who.Kind || S.Local()->SpawnTick != Scene * SceneTicks ||
                (Reset && (S.Shots.Num() || S.Fields.Num() || S.Warnings.Num())))
            {
                Error = FString::Printf(TEXT("Unclean scene boundary for %s"), *Skill.ToString());
                return false;
            }
            S.Step();
            for (const auto& E : S.Events)
            {
                if (E.By == 1 && E.Type == TEXT("skill") && E.Move == Skill && Tick == CastTick)
                {
                    Fired = true;
                    if (Skill == TEXT("mark")) Marked = E.Target;
                }
                if (E.By == 1 && E.Type == TEXT("hit"))
                {
                    Connected |= E.Move == Skill || (Marked && E.Target == Marked && E.Crit) ||
                        (Skill == TEXT("plant_standard") && (S.Local()->Conditions & VigilCondition::Standard)) ||
                        (Skill == TEXT("iron_oath") && S.Local()->Combat.OathUntil > S.Tick);
                    if (E.Move == TEXT("wildfire"))
                        for (const auto& Zone : S.Fields)
                            River |= Zone.Kind == TEXT("burning_river") && S.Tick >= Zone.Start && S.Tick < Zone.End;
                }
                if (E.By == 1 && E.Move == Skill && E.Type == TEXT("loose")) ++Shots;
                Counter |= E.Target == 1 && E.Type == TEXT("hit") && E.Weight == TEXT("perfect");
                Ignited |= E.Type == TEXT("ignite");
                Revived |= E.Type == TEXT("revived") && E.Target != 1;
                Shattered |= E.Type == TEXT("shatter") && E.By == 1;
            }
        }
        if (!Fired || S.Tick != (Scene + 1) * SceneTicks)
        {
            Error = FString::Printf(TEXT("No on-time cast or interrupted drill clock for %s"), *Skill.ToString());
            return false;
        }
        if ((Skill == TEXT("vespers") ? !Revived : !Connected) ||
            (Skill == TEXT("mirror_guard") && !Counter) ||
            (Skill == TEXT("spill_oil") && !Ignited) ||
            (Skill == TEXT("raise_dome") && !Shattered) ||
            (Skill == TEXT("wildfire") && !River) ||
            ((Skill == TEXT("roll_shot") || Skill == TEXT("shipbreaker")) && Shots != 3))
        {
            Error = FString::Printf(TEXT("No representative combat result for %s"), *Skill.ToString());
            return false;
        }
    }
    Error.Reset();
    return CheckChords(Error) && CheckArmaments(Error);
}
}
