#include "VigilTests.h"

#include "VigilArena.h"
#include "VigilBot.h"
#include "VigilCombat.h"
#include "VigilDeck.h"
#include "VigilEnemies.h"
#include "VigilMonsters.h"
#include "VigilSim.h"

namespace VigilTests
{
namespace
{
    namespace Key = VigilButton;
    namespace Status = VigilCondition;

    // Independent expectations. A missing kit must not pass by falling back to
    // the spear fighter. These IDs are consumed by animation and audio too.
    struct FKitCase
    {
        const TCHAR* Hero;
        const TCHAR* Light;
        const TCHAR* Heavy;
        const TCHAR* Skills[3];
        bool Ranged;
    };

    constexpr FKitCase Kits[] = {
        {TEXT("martim"), TEXT("thrust_1"), TEXT("heavy"), {TEXT("shield_rush"), TEXT("plant_standard"), TEXT("harvest")}, false},
        {TEXT("toxotes"), TEXT("shot_1"), TEXT("loose"), {TEXT("roll_shot"), TEXT("mark"), TEXT("rain")}, true},
        {TEXT("kandelaptes"), TEXT("ember_1"), TEXT("great_fire"), {TEXT("spill_oil"), TEXT("gold_leaf"), TEXT("raise_dome")}, true},
        {TEXT("varangian"), TEXT("axe_1"), TEXT("axe_heavy"), {TEXT("keel_splitter"), TEXT("iron_oath"), TEXT("shipbreaker")}, false},
        {TEXT("spatharios"), TEXT("sabre_1"), TEXT("sabre_heavy"), {TEXT("needle_step"), TEXT("mirror_guard"), TEXT("silk_cut")}, false},
        {TEXT("melodos"), TEXT("mace_1"), TEXT("mace_heavy"), {TEXT("peal"), TEXT("vespers"), TEXT("great_bell")}, false},
        {TEXT("alchemist"), TEXT("jet_1"), TEXT("fire_pot"), {TEXT("brine"), TEXT("flashpoint"), TEXT("wildfire")}, true}
    };

    struct FChecks
    {
        FString& Report;
        int32 Passed = 0, Failed = 0;

        bool Test(bool OK, const FString& Name, const FString& Detail = FString())
        {
            if (OK) ++Passed;
            else ++Failed;
            Report.Appendf(TEXT("%s  %s%s%s\n"), OK ? TEXT("PASS") : TEXT("FAIL"), *Name,
                Detail.IsEmpty() ? TEXT("") : TEXT("  |  "), *Detail);
            return OK;
        }
    };

    int32 Add(FVigilSim& S, FName Hero)
    {
        FVigilBuild Build;
        Build.Hero = Hero;
        return S.AddHero(Build, Hero.ToString()).Id;
    }

    void Open(FVigilSim& S, int32 Party = 1, int32 Watch = 1, FName State = TEXT("gilded"), bool BossOnly = false)
    {
        S.Reset(41, State, TEXT("lamplight"));
        for (int32 I = 0; I < Party; ++I) Add(S, Kits[I].Hero);
        S.Start(Watch, BossOnly);
    }

    void Advance(FVigilSim& S, int32 Count)
    {
        for (int32 I = 0; I < Count; ++I) S.Step();
    }

    void Press(FVigilSim& S, int32 Buttons, float X = 0, float Z = 0, float Yaw = 0, int32 Lock = 0)
    {
        FVigilInput In;
        In.Seq = S.Tick + 1;
        In.Buttons = Buttons;
        In.Mx = X; In.Mz = Z; In.Aim = Yaw; In.LockId = Lock;
        S.Input(S.LocalId, In);
        S.Step();
    }

    int32 CountEvents(const FVigilSim& S, FName Type, FName Move = NAME_None, int32 By = 0)
    {
        int32 Count = 0;
        for (const auto& E : S.Events)
            if (E.Type == Type && (Move.IsNone() || E.Move == Move) && (!By || By == E.By)) ++Count;
        return Count;
    }

    int32 Living(const FVigilSim& S, int32 Wave = 0)
    {
        int32 Count = 0;
        for (const auto& B : S.Bodies)
            if (!B.IsHero() && B.Live() && (!Wave || B.SpawnWave == Wave)) ++Count;
        return Count;
    }

    void Put(FVigilBody& B, float X, float Z)
    {
        B.X = B.PrevX = X;
        B.Z = B.PrevZ = Z;
        B.Vx = B.Vz = 0;
    }

    // Isolate a single contact while still using Input, Step, collision,
    // projectiles and the real combat clocks. No queued wave in this fixture.
    int32 Range(FVigilSim& S, FName Hero = TEXT("martim"), float D = 1.65f,
        FName Enemy = TEXT("bronze_sentinel"), int32 Party = 1)
    {
        S.Reset(17, TEXT("gilded"), TEXT("dusk"));
        FVigilBuild Build;
        Build.Hero = Hero;
        Build.CritChance = 0;
        const int32 PlayerId = S.AddHero(Build, TEXT("Test")).Id;
        for (int32 I = 1; I < Party; ++I) Add(S, TEXT("martim"));
        S.Start();
        Advance(S, 180);
        S.Bodies.RemoveAll([](const FVigilBody& B){ return !B.IsHero(); });
        Put(*S.Find(PlayerId), 0, 0);
        S.Find(PlayerId)->Yaw = 0;
        FVigilBody& B = S.Spawn(Enemy, 0, D);
        B.Act(S.Tick, TEXT("idle"), 6000);
        B.Enemy.Ready = S.Tick + 6000;
        S.Events.Reset();
        return B.Id;
    }

    // Night fixtures simulate simultaneous deaths to test the actual queue,
    // per-wave XP accounting and transitions without making combat the oracle.
    // Neither the bot nor the balance sampler calls these fixture helpers.
    void Defeat(FVigilSim& S, int32 OnlyWave = 0)
    {
        for (auto& B : S.Bodies)
        {
            if (B.IsHero() || !B.Live() || (OnlyWave && B.SpawnWave != OnlyWave)) continue;
            B.Hp = 0;
            B.DeathTick = S.Tick;
            B.Act(S.Tick, TEXT("death"));
        }
    }

    bool FinishWatch(FVigilSim& S)
    {
        for (int32 I = 0; I < 1800 && S.Fighting(); ++I)
        {
            if (S.Phase == TEXT("wave")) Defeat(S);
            S.Step();
        }
        return S.Phase == TEXT("boon") || S.Phase == TEXT("choice") || S.Result == TEXT("dawn");
    }

    bool PickBoons(FVigilSim& S)
    {
        if (S.Phase == TEXT("boon"))
        {
            for (const auto& P : S.Bodies)
                if (P.IsHero() && P.Live() && P.Picked.IsNone() && !P.Offers.IsEmpty())
                    S.Choose(P.Id, TEXT("boon"), P.Offers[0]);
            S.Step();
        }
        return S.Phase == TEXT("choice") && !S.OathOffers.IsEmpty();
    }

    void KeepWave(FVigilSim& S)
    {
        for (auto& B : S.Bodies)
            if (!B.IsHero() && B.Live()) B.Act(S.Tick, TEXT("spawn"), 7200);
    }

    void CountIn(FChecks& Check)
    {
        FVigilSim S;
        Open(S);
        bool Safe = S.Phase == TEXT("breath") && S.Until == 180 && CountEvents(S, TEXT("watchStart")) == 1;
        for (int32 I = 1; I < 180; ++I)
        {
            S.Step();
            Safe &= S.Tick == I && S.Phase == TEXT("breath") && S.EnemiesLeft == 0 && Living(S) == 0;
        }
        Safe &= CountEvents(S, TEXT("spawn")) == 0 && CountEvents(S, TEXT("waveStart")) == 0;
        S.Step();
        Check.Test(Safe && S.Phase == TEXT("wave") && S.Tick == 180 && S.WaveStart == S.Tick &&
            S.Wave == 1 && S.Waves == 3 && !S.Boss && Living(S) == 6 && CountEvents(S, TEXT("waveStart")) == 1,
            TEXT("Opening wave after 180 safe ticks"),
            FString::Printf(TEXT("start=%d  enemies=%d"), S.WaveStart, Living(S)));

        bool Intervals = true;
        for (int32 Wave = 2; Wave <= 3; ++Wave)
        {
            Defeat(S); S.Step();
            const int32 At = S.Tick;
            Intervals &= S.Phase == TEXT("breath") && S.Wave == Wave && S.Until == At + 180 && !S.NextWave;
            Advance(S, 179);
            Intervals &= !Living(S) && S.Phase == TEXT("breath");
            S.Step();
            Intervals &= S.Phase == TEXT("wave") && S.WaveStart == At + 180 && Living(S) > 0;
        }
        Defeat(S); S.Step();
        Check.Test(Intervals && S.Phase == TEXT("boon") && CountEvents(S, TEXT("waveStart")) == 3 &&
            CountEvents(S, TEXT("watchClear")) == 1, TEXT("Three wave starts and one clear, no fourth count-in"));

        Open(S);
        FVigilBody& P = *S.Find(S.LocalId);
        const float StartZ = P.Z;
        P.Hp = 50;
        Press(S, 0, 0, -1, UE_PI); Advance(S, 29);
        const float Travel = StartZ - P.Z;
        Press(S, Key::Guard, 0, 0, UE_PI);
        const bool Guard = VigilCombat::Guarding(P);
        Press(S, Key::Flask);
        Advance(S, 65);
        const bool BeforeHeal = P.Hp == 50 && P.Flasks == 2 && P.Action == TEXT("flask");
        S.Step();
        Press(S, Key::Dodge, 1);
        Check.Test(Travel > 1.5f && Guard && BeforeHeal && P.Hp == 113 && P.Action == TEXT("dodge") &&
            S.Phase == TEXT("breath"), TEXT("Movement, guard, 66-tick flask and dodge during count-in"),
            FString::Printf(TEXT("ran=%.2fm  hp=%.0f  flasks=%d"), Travel, P.Hp, P.Flasks));

        for (int32 JoinAt : {179,185})
        {
            Open(S);
            Advance(S, JoinAt);
            const int32 Late = Add(S, TEXT("melodos"));
            Advance(S, 190 - JoinAt);
            bool Scaled = Living(S) == 9 && CountEvents(S, TEXT("waveStart")) == 1;
            const int32 Risen = Living(S);
            for (const auto& B : S.Bodies)
                if (!B.IsHero()) Scaled &= B.Kind == TEXT("drowned_oarsman") && B.MaxHp == 52;
            Defeat(S); S.Step();
            Check.Test(Scaled && S.Find(Late)->Experience == 60 && S.Local()->Experience == 60,
                FString::Printf(TEXT("Join at tick %d scales the host once, preserves the 60 XP pool"), JoinAt),
                FString::Printf(TEXT("risen=%d  xp=%d/%d"), Risen, S.Local()->Experience, S.Find(Late)->Experience));
        }

        Open(S, 2);
        Advance(S, 90);
        S.RemoveHero(S.Bodies[1].Id);
        Advance(S, 90);
        Check.Test(S.Party() == 1 && Living(S) == 6, TEXT("Leaving before the opening bell restores solo scale"));
    }

    void Timers(FChecks& Check)
    {
        FVigilSim S;
        Open(S);
        Advance(S, 180); KeepWave(S);
        const int32 MergeAt = S.WaveStart + 3600;
        Advance(S, 3419);
        const bool Early = S.NextWave == 0 && S.Wave == 1;
        S.Step();
        const bool Warned = S.NextWave == MergeAt && S.Phase == TEXT("wave");
        FVigilSim Cleared = S;
        Defeat(Cleared); Cleared.Step();
        const int32 Due = Cleared.Tick + 180;
        const bool Fresh = Cleared.Phase == TEXT("breath") && Cleared.Until == Due && Cleared.NextWave == 0;
        Advance(Cleared, 180);
        Check.Test(Fresh && Cleared.WaveStart == Due && CountEvents(Cleared, TEXT("waveStart")) == 2,
            TEXT("Clearing inside a merge warning starts a fresh three seconds"));

        Advance(S, 179);
        const bool Last = S.NextWave == MergeAt && S.Wave == 1 && CountEvents(S, TEXT("waveStart")) == 1;
        S.Step();
        Check.Test(Early && Warned && Last && S.WaveStart == MergeAt && S.NextWave == 0 &&
            Living(S, 1) == 6 && Living(S, 2) > 0 && CountEvents(S, TEXT("waveStart")) == 2,
            TEXT("Wave joins survivors at 60s with exactly 180 warning ticks"),
            FString::Printf(TEXT("merged=%d  survivors=%d  arrivals=%d"), S.WaveStart, Living(S, 1), Living(S, 2)));
        Defeat(S, 2); S.Step();
        const int32 SecondXP = S.Local()->Experience;
        Defeat(S, 1); S.Step();
        Check.Test(SecondXP == 80 && S.Local()->Experience == 140 && S.Phase == TEXT("breath") && S.Wave == 3,
            TEXT("Overlapping waves pay separate XP pools even in reverse kill order"),
            FString::Printf(TEXT("second=%d  total=%d"), SecondXP, S.Local()->Experience));

        Open(S, 1, 3);
        Advance(S, 180); KeepWave(S); Advance(S, 3601);
        const bool Waited = S.Wave == 1 && !S.Boss && S.NextWave == 0 && S.Waves == 2;
        Defeat(S); S.Step();
        const bool Counting = S.Boss && S.Phase == TEXT("breath") && S.Until == S.Tick + 180;
        Advance(S, 179);
        const bool Empty = Living(S) == 0;
        S.Step();
        Check.Test(Waited && Counting && Empty && S.Phase == TEXT("wave") && S.Boss && Living(S) == 1,
            TEXT("Boss waits out the minute, the first wave and its own count-in"));

        Open(S, 4, 8);
        Advance(S, 180);
        const int32 Queued = S.EnemiesLeft;
        const int32 Initial = Living(S);
        for (auto& B : S.Bodies)
            if (!B.IsHero() && B.Live()) { B.Hp = 0; break; }
        S.Step();
        Check.Test(Queued > 18 && Initial == 18 && Living(S) == 18 && S.EnemiesLeft == Queued - 1,
            TEXT("Four-player crowd fills a vacated slot without exceeding 18"),
            FString::Printf(TEXT("initial=%d  total=%d  after=%d"), Initial, Queued, Living(S)));
    }

    void Naves(FChecks& Check)
    {
        FVigilSim S;
        Open(S, 1, 1, TEXT("drowned"));
        Advance(S, 180);
        const int32 Risen = Living(S);
        bool Tide = S.HazardTicks == 0 && Risen == 7 && FMath::Abs(S.RewardNow - 1.4f) < .001f;
        for (const auto& B : S.Bodies)
            if (!B.IsHero()) Tide &= B.Action == TEXT("spawn") && B.Duration() == 120;
        Put(*S.Find(S.LocalId), 12, VigilArena::Rivers[0]);
        S.Step();
        Tide &= S.Fields.Num() == 2 && (S.Local()->Conditions & Status::Soaked);
        Defeat(S); S.Step();
        const int32 TideClock = S.HazardTicks;
        Advance(S, 180);
        Tide &= S.Phase == TEXT("wave") && S.Wave == 2 && S.HazardTicks == TideClock && S.Fields.IsEmpty();
        S.Step();
        Check.Test(Tide && S.HazardTicks == TideClock + 1 && S.Fields.Num() == 2 && S.Local()->Experience == 70,
            TEXT("Drowned adds a slow riser, pauses the tide, then resumes the same two rivers"),
            FString::Printf(TEXT("risen=%d  xp=%d  hazard=%d->%d  x%.2f"), Risen, S.Local()->Experience,
                TideClock, S.HazardTicks, S.RewardNow));

        Open(S, 1, 1, TEXT("burning"));
        S.Find(S.LocalId)->Hp = 20;
        Press(S, Key::Flask); Advance(S, 66);
        const float Healed = S.Local()->Hp - 20;
        Advance(S, 180 - S.Tick); KeepWave(S);
        Put(*S.Find(S.LocalId), 12, VigilArena::Rivers[1]);
        Advance(S, 1079);
        const bool Early = S.Fields.IsEmpty() && S.Warnings.IsEmpty();
        S.Step();
        const bool Warning = S.Fields.Num() == 1 && S.Warnings.Num() == 1 && S.Warnings[0].Red &&
            S.Warnings[0].Lands == S.Tick + 90 && S.Fields[0].Kind == TEXT("burning_river");
        Advance(S, 90);
        const float AfterFire = S.Local()->Hp;
        VigilCombat::Apply(S, *S.Find(S.LocalId), TEXT("bleeding"));
        const bool Bleeding = S.Local()->Combat.Bleeding > S.Tick;
        Defeat(S); S.Step();
        const int32 FireClock = S.HazardTicks;
        Advance(S, 179);
        Check.Test(Healed == 47 && FMath::Abs(S.RewardNow - 1.8f) < .001f && Early && Warning &&
            Bleeding && AfterFire == 59 && S.Local()->Hp == AfterFire && S.Phase == TEXT("breath") && S.HazardTicks == FireClock &&
            S.Fields.IsEmpty() && S.Warnings.IsEmpty() && !(S.Local()->Conditions & (Status::Bleeding | Status::Burning)),
            TEXT("Burning reduces healing, warns after 18s and clears fire and bleed at the next breath"),
            FString::Printf(TEXT("heal=%.0f  after fire=%.0f  during breath=%.0f  x%.2f"),
                Healed, AfterFire, S.Local()->Hp, S.RewardNow));
    }

    void Roster(FChecks& Check)
    {
        FVigilSim S;
        struct FMode { const TCHAR* Name; int32 Health; float Damage, Loot; bool HasTrait; };
        constexpr FMode Modes[] = {
            {TEXT("lamplight"), 47, .75f, 1.f, false}, {TEXT("dusk"), 55, 1.f, 1.35f, false},
            {TEXT("midnight"), 69, 1.2f, 1.8f, true}, {TEXT("eclipse"), 83, 1.4f, 2.5f, true}
        };
        for (const auto& M : Modes)
        {
            S.Reset(41, TEXT("gilded"), M.Name);
            Add(S, TEXT("martim")); S.Start(); Advance(S, 180);
            const float Health = S.Bodies.Num() > 1 ? S.Bodies[1].MaxHp : 0;
            const FName Trait = S.Spawn(TEXT("bronze_sentinel"), 0, 0).Trait;
            const bool Elite = Trait == TEXT("oiled") || Trait == TEXT("hollow") || Trait == TEXT("twinned");
            Check.Test(Health == M.Health && FMath::IsNearlyEqual(S.DamageScale(), M.Damage, .001f) &&
                FMath::IsNearlyEqual(S.RewardNow, M.Loot, .001f) && (M.HasTrait ? Elite : Trait.IsNone()),
                FString::Printf(TEXT("Difficulty scaling and Sentinel trait on %s"), M.Name),
                FString::Printf(TEXT("oarsman=%.0f  damage=x%.2f  rewards=x%.2f  trait=%s"),
                    Health, S.DamageScale(), S.RewardNow, *Trait.ToString()));
        }

        int32 FirstMoth = 99, FirstMourner = 99;
        bool Limits = true, Oarsman = false, Archer = false, Hound = false, Sentinel = false;
        for (int32 Watch = 1; Watch <= 4; ++Watch)
        {
            for (int32 Seed = 1; Seed <= 16; ++Seed)
            {
                S.Reset(Seed, TEXT("gilded"), TEXT("lamplight"));
                Add(S, TEXT("martim")); S.Start(Watch); Advance(S, 180);
                int32 Archers = 0, Moths = 0, Mourners = 0;
                for (const auto& B : S.Bodies)
                {
                    if (B.IsHero()) continue;
                    Oarsman |= B.Kind == TEXT("drowned_oarsman");
                    Hound |= B.Kind == TEXT("gilt_hound");
                    Sentinel |= B.Kind == TEXT("bronze_sentinel");
                    Archers += B.Kind == TEXT("cinder_archer");
                    Moths += B.Kind == TEXT("lamp_moth");
                    Mourners += B.Kind == TEXT("marble_mourner");
                }
                Archer |= Archers > 0;
                if (Moths) FirstMoth = FMath::Min(FirstMoth, Watch);
                if (Mourners) FirstMourner = FMath::Min(FirstMourner, Watch);
                Limits &= Archers <= 2 && Moths <= 1 && Mourners <= 2;
            }
        }
        Check.Test(Limits && Oarsman && Archer && Hound && Sentinel && FirstMoth == 2 && FirstMourner == 4,
            TEXT("All six regular enemies enter through wave generation with per-wave limits"),
            FString::Printf(TEXT("64 openings  first Moth=W%d  first Mourner=W%d"), FirstMoth, FirstMourner));
    }

    void Bosses(FChecks& Check)
    {
        FVigilSim S;
        for (int32 Watch : {3,6,9})
        {
            const FName Kind = Watch == 3 ? TEXT("chain_warden") : Watch == 6 ? TEXT("porphyry_empress") : TEXT("quadriga");
            Open(S, 1, Watch, TEXT("gilded"), true);
            Advance(S, 179);
            const bool Empty = S.Phase == TEXT("breath") && S.Boss && !Living(S);
            S.Step();
            const auto* Boss = S.Bodies.FindByPredicate([Kind](const FVigilBody& B){ return B.Kind == Kind; });
            if (!Check.Test(Empty && Boss && Living(S) == 1 && Boss->IsBoss() && Boss->Action == TEXT("spawn") &&
                Boss->Duration() == 60 && S.Boss && S.Wave == 2 && S.WaveStart == 180,
                FString::Printf(TEXT("Watch %d brings %s after a full count-in"), Watch, *Kind.ToString()))) continue;
            if (Watch != 6) continue;
            const int32 Queen = Boss->Id;
            S.Find(Queen)->Hp = .49f * Boss->MaxHp;
            for (int32 I = 0; I < 240 && Living(S) == 1; ++I) S.Step();
            int32 Doubles = 0;
            for (auto& B : S.Bodies)
            {
                if (B.Kind != Kind || !B.Variant || B.Enemy.Owner != Queen) continue;
                ++Doubles;
                B.Hp = 0;
            }
            S.Step();
            const bool Unpaid = Living(S) == 1 && !S.Local()->Experience && S.Phase == TEXT("wave");
            Defeat(S); S.Step();
            Check.Test(Doubles == 2 && Unpaid && S.Local()->Experience == 400 && S.Phase == TEXT("boon"),
                TEXT("Empress doubles neither end the wave nor spend its 400 XP"),
                FString::Printf(TEXT("doubles=%d  xp=%d"), Doubles, S.Local()->Experience));
        }

        // Both party sizes exercise the same 400 XP pool, including its
        // non-divisible remainder. Every playable kit has its own reflection.
        for (int32 Team : {3,4})
        {
            S.Reset(41, TEXT("gilded"), TEXT("lamplight"));
            int32 Heroes[4] = {};
            for (int32 I = 0; I < Team; ++I)
            {
                Heroes[I] = Add(S, Kits[I + (Team == 3 ? 0 : 3)].Hero);
                S.Find(Heroes[I])->Boons.Add(I & 1 ? TEXT("last_leaf") : TEXT("lit_edge"));
            }
            S.Start(12, true);
            Advance(S, 180);
            bool Mirrors = S.Boss && Living(S) == Team;
            int32 Paid = 0;
            for (int32 I = 0; I < Team; ++I)
            {
                const int32 Id = Heroes[I];
                const auto* P = S.Find(Id);
                auto* B = S.Bodies.FindByPredicate([Id](const FVigilBody& Body) {
                    return Body.Kind == TEXT("echo") && Body.Enemy.Owner == Id;
                });
                if (!B || !P) { Mirrors = false; break; }
                const auto Moves = VigilMonsters::Reflection(B->EchoOf);
                const FKitCase& Kit = Kits[I + (Team == 3 ? 0 : 3)];
                Mirrors &= B->EchoOf == P->Kind && B->Build.Hero == P->Kind && B->Boons.Num() == 1 &&
                    P->Boons.Num() == 1 && B->Boons.Contains(P->Boons[0]) && Moves.Num() > 1 &&
                    Moves[Moves.Num() - 1].Id == Kit.Skills[2];
                B->Hp = 0;
                S.Step();
                Paid += (400 - Paid) / (Team - I);
                for (int32 J = 0; J < Team; ++J) Mirrors &= S.Find(Heroes[J])->Experience == Paid;
                if (I + 1 < Team) Mirrors &= S.Phase == TEXT("wave") && Living(S) == Team - I - 1;
            }
            Check.Test(Mirrors && Paid == 400 && S.Result == TEXT("dawn"),
                FString::Printf(TEXT("Watch 12 mirrors %d kits and their boons, shares XP until the last Echo"), Team),
                FString::Printf(TEXT("xp=%d  result=%s"), S.Local()->Experience, *S.Result.ToString()));
        }
    }

    void Survival(FChecks& Check)
    {
        FVigilSim S;
        int32 Foe = Range(S, TEXT("martim"), 5, TEXT("drowned_oarsman"), 2);
        int32 FriendId = S.Bodies[1].Id;
        auto Down = [&S, &Foe](int32 Id)
        {
            VigilCombat::Hit(S, *S.Find(Foe), *S.Find(Id), TEXT("overhead"), 500, 0, UE_PI, true);
        };
        Put(*S.Find(FriendId), 1, 0);
        Down(FriendId);
        const bool First = S.Find(FriendId)->DownUntil == S.Tick + 1800;
        Press(S, Key::Interact); Advance(S, 79);
        const float Progress = S.Find(FriendId)->ReviveProgress;
        Press(S, 0); S.Step();
        const bool Reset = S.Find(FriendId)->ReviveProgress == 0;
        Press(S, Key::Interact); Advance(S, 178);
        const bool StillDown = !S.Find(FriendId)->Live();
        S.Step();
        const float Revived = S.Find(FriendId)->Hp;
        Press(S, 0); Advance(S, 84);
        Down(FriendId);
        Check.Test(First && Progress > .4f && Reset && StillDown && Revived == 56 &&
            CountEvents(S, TEXT("revived")) == 1 && S.Find(FriendId)->DownUntil == S.Tick + 1200,
            TEXT("Revive needs 180 continuous ticks, returns 40% health and shortens the next window"),
            FString::Printf(TEXT("progress=%.3f  hp=%.0f  next=%d"), Progress, Revived, S.Find(FriendId)->DownUntil - S.Tick));

        Foe = Range(S, TEXT("martim"), 5, TEXT("drowned_oarsman"), 2);
        FriendId = S.Bodies[1].Id;
        Down(FriendId);
        S.Find(FriendId)->DownUntil = S.Tick + 31;
        Defeat(S); S.Step();
        const int32 Left = S.Find(FriendId)->DownUntil - S.Tick;
        Advance(S, 180);
        const int32 After = S.Find(FriendId)->DownUntil - S.Tick;
        const bool Paused = !S.Find(FriendId)->Out && After == Left;
        Advance(S, Left);
        Check.Test(Paused && S.Find(FriendId)->Out && S.Phase == TEXT("wave"),
            TEXT("Bleed-out pauses during breath, expires during the next wave"),
            FString::Printf(TEXT("remaining=%d  after=%d"), Left, After));

        Foe = Range(S, TEXT("martim"), 5, TEXT("drowned_oarsman"), 2);
        FriendId = S.Bodies[1].Id;
        Put(*S.Find(FriendId), 1, 0);
        Down(FriendId);
        Defeat(S); S.Step();
        for (int32 I = 0; I < 180; ++I)
        {
            S.Input(S.LocalId, VigilBot::Command(S, S.LocalId));
            S.Step();
        }
        Check.Test(S.Find(FriendId)->Live() && CountEvents(S, TEXT("revived")) == 1,
            TEXT("Bot holds interact through the safe interval and revives a fallen ally"));

        Foe = Range(S, TEXT("martim"), 5, TEXT("drowned_oarsman"), 2);
        Down(S.Bodies[1].Id); Down(S.LocalId); S.Step();
        Check.Test(S.Phase == TEXT("over") && S.Result == TEXT("fell"), TEXT("All down ends co-op without solo second wind"));

        Foe = Range(S);
        Down(S.LocalId); Defeat(S); S.Step();
        const int32 HitStop = S.Local()->ActionTick - S.Local()->DeathTick;
        Advance(S, 106);
        const bool Waiting = S.Phase == TEXT("breath") && !S.Local()->Live();
        S.Step();
        const bool Up = S.Local()->Hp == 56 && !S.Local()->SecondWind && S.Phase == TEXT("breath");
        Advance(S, 85);
        const auto* Next = S.Bodies.FindByPredicate([](const FVigilBody& B){ return !B.IsHero() && B.Live(); });
        if (Next)
        {
            Foe = Next->Id;
            S.Find(Foe)->Act(S.Tick, TEXT("idle"), 600);
            Down(S.LocalId);
            S.Step();
        }
        Check.Test(Waiting && Up && S.Result == TEXT("fell") && CountEvents(S, TEXT("revived")) == 1,
            TEXT("Solo last-enemy trade grants one second wind at tick 108, never two"),
            FString::Printf(TEXT("delay=%d  upAt108=%d  result=%s"), HitStop, int32(Up), *S.Result.ToString()));
    }

    void Protection(FChecks& Check)
    {
        FVigilSim S;
        int32 Foe = Range(S, TEXT("martim"), 2, TEXT("drowned_oarsman"));
        auto Blow = [&S, &Foe](float Yaw = UE_PI, bool Red = false)
        {
            return VigilCombat::Hit(S, *S.Find(Foe), *S.Find(S.LocalId), TEXT("overhead"), 14, 0, Yaw, Red);
        };
        Press(S, Key::Guard);
        const FName Result = Blow();
        const bool Perfect = Result == TEXT("perfect") && S.Local()->Fervour == 14 &&
            S.Local()->Hp == S.Local()->MaxHp && S.Find(Foe)->Action == TEXT("staggered");
        Press(S, 0); Advance(S, 17);
        Press(S, Key::HeavyHold); Press(S, 0);
        Advance(S, 65);
        Check.Test(Perfect && CountEvents(S, TEXT("hit"), TEXT("execute")) == 1 &&
            S.Events.ContainsByPredicate([](const FVigilEvent& E){ return E.Weight == TEXT("execution") && E.Killed; }),
            TEXT("Perfect guard awards 14 fervour, staggers and opens one execution"),
            FString::Printf(TEXT("defence=%s  executions=%d"), *Result.ToString(), CountEvents(S, TEXT("hit"), TEXT("execute"))));

        Foe = Range(S);
        Press(S, Key::Guard | Key::Light);
        const bool Thrust = S.Local()->Action == TEXT("guard_thrust") && !S.Local()->Combo;
        Advance(S, 8);
        const bool Guarded = Blow() == TEXT("guarded") && S.Local()->Hp == 137;
        S.Step();
        S.Find(S.LocalId)->Stamina = 1;
        Blow();
        Check.Test(Thrust && Guarded && S.Local()->Action == TEXT("guard_break") &&
            CountEvents(S, TEXT("guardBreak")) == 1, TEXT("Shield thrust cannot chain, late guard chips, exhausted guard breaks"));

        Foe = Range(S);
        Press(S, Key::Guard);
        const bool Rear = Blow(0) == TEXT("light") && S.Local()->Hp == 126;
        Foe = Range(S);
        Press(S, Key::Guard);
        Check.Test(Rear && Blow(UE_PI, true) == TEXT("light") && S.Local()->Hp == 126,
            TEXT("Rear and red attacks bypass a shield"));

        Foe = Range(S, TEXT("toxotes"), 4);
        Press(S, Key::Dodge, 1); Blow(); Blow();
        Advance(S, 16);
        const bool Immune = Blow().IsNone() && S.Local()->Hp == 100 && S.Local()->Fervour == 14;
        S.Step();
        const bool Vulnerable = !Blow().IsNone() && S.Local()->Hp == 86;
        Check.Test(Immune && Vulnerable && CountEvents(S, TEXT("perfectDodge")) == 1,
            TEXT("Dodge protects for 17 ticks, repeated contact awards a single perfect dodge"));

        Foe = Range(S, TEXT("kandelaptes"), 4);
        Press(S, Key::Guard);
        const bool Ward = Blow() == TEXT("perfect") && S.Shots.Num() == 5;
        Foe = Range(S, TEXT("toxotes"), 4);
        Press(S, Key::Guard);
        Check.Test(Ward && !VigilCombat::Guarding(*S.Local()) && Blow() == TEXT("light"),
            TEXT("Perfect ward releases five shards, bow aim leaves the archer exposed"));
    }

    void Contact(FChecks& Check)
    {
        FVigilSim S;
        int32 Foe = Range(S, TEXT("martim"), 2, TEXT("bronze_sentinel"), 2);
        const int32 Ally = S.Bodies[1].Id;
        FVigilBody& P = *S.Find(S.LocalId);
        const FVigilBody& B = *S.Find(Foe);
        Press(S, Key::Light); Advance(S, 10);
        const bool Pending = B.Hp == B.MaxHp && P.Action == TEXT("thrust_1") && P.Windup == 11;
        S.Step();
        const bool Impact = B.Hp == B.MaxHp - 18 && P.FrozenUntil == S.Tick + 3 && B.FrozenUntil == P.FrozenUntil &&
            !S.Find(Ally)->FrozenUntil && P.Fervour == 5;
        Advance(S, 12);
        const bool Single = CountEvents(S, TEXT("hit"), TEXT("thrust_1")) == 1;
        const int32 NextAt = P.ActionTick + P.Duration();
        Press(S, Key::Light); Advance(S, NextAt - S.Tick);
        const bool Buffered = P.Action == TEXT("thrust_2");
        const float AllyHP = S.Find(Ally)->Hp;
        const FName Friendly = VigilCombat::Hit(S, P, *S.Find(Ally), TEXT("thrust_1"), 18, 6, 0);
        Check.Test(Pending && Impact && Single && Buffered && Friendly.IsNone() && S.Find(Ally)->Hp == AllyHP,
            TEXT("11-tick thrust, single contact, local hit-stop, buffered follow-up and no friendly fire"),
            FString::Printf(TEXT("hit=%d  combo=%d  allyHp=%.0f"), int32(Impact), P.Combo, S.Find(Ally)->Hp));

        Foe = Range(S);
        Press(S, Key::Light | Key::HeavyHold);
        const bool Light = S.Local()->Action == TEXT("thrust_1");
        Advance(S, 54);
        const bool Full = S.Local()->Action == TEXT("charge") && S.Local()->Charge == 1 &&
            S.Local()->Stamina == S.Local()->MaxStamina && S.Find(Foe)->Hp == S.Find(Foe)->MaxHp;
        Press(S, 0);
        const bool Released = S.Local()->Action == TEXT("heavy") && S.Local()->Windup == 7 &&
            S.Local()->Stamina == S.Local()->MaxStamina - 32;
        Advance(S, 7);
        Check.Test(Light && Full && Released && S.Find(Foe)->Hp == S.Find(Foe)->MaxHp - 59,
            TEXT("Held press converts to a full heavy, charges stamina once and hits on release +7"),
            FString::Printf(TEXT("damage=%.0f  stamina=%.0f"), S.Find(Foe)->MaxHp - S.Find(Foe)->Hp, S.Local()->Stamina));

        Foe = Range(S, TEXT("martim"), 1.45f);
        auto& Other = S.Spawn(TEXT("bronze_sentinel"), 0, 3);
        Other.Act(S.Tick, TEXT("idle"), 600);
        VigilCombat::KnockDown(S, *S.Find(Foe));
        VigilCombat::KnockDown(S, Other);
        Press(S, Key::HeavyHold); Press(S, 0); Advance(S, 69);
        Check.Test(CountEvents(S, TEXT("hit"), TEXT("execute")) == 1 &&
            (Other.Action == TEXT("staggered") || S.Find(Foe)->Action == TEXT("staggered")),
            TEXT("One ordinary heavy cannot execute two staggered targets"));

        FVigilBody A, Crossing;
        A.Active = 16;
        Crossing.Z = Crossing.PrevZ = 3;
        Crossing.X = -2; Crossing.PrevX = 2;
        const bool Swept = VigilCombat::Touches(A, Crossing, TEXT("arc"), 6.8f, 200, 1, 8);
        Crossing.PrevX = Crossing.X;
        Check.Test(Swept && !VigilCombat::Touches(A, Crossing, TEXT("arc"), 6.8f, 200, 1, 8),
            TEXT("A travelling sweep catches a crossing fighter and misses a stationary one"));
    }

    bool SkillEffect(FVigilSim& S, int32 Foe, FName Id)
    {
        auto HasField = [&S](FName Kind)
        {
            return S.Fields.ContainsByPredicate([Kind](const FVigilField& V){ return V.Kind == Kind; });
        };
        if (Id == TEXT("mark")) return (S.Find(Foe)->Conditions & Status::Marked) != 0;
        if (Id == TEXT("gold_leaf")) return S.Local()->Shield == 45;
        if (Id == TEXT("plant_standard")) return HasField(TEXT("standard"));
        if (Id == TEXT("mirror_guard"))
        {
            Advance(S, 7);
            const FName Weight = VigilCombat::Hit(S, *S.Find(Foe), *S.Find(S.LocalId), TEXT("overhead"), 14, 0, 0);
            return Weight == TEXT("perfect") && CountEvents(S, TEXT("hit"), Id) == 1;
        }
        Advance(S, 65);
        if (Id == TEXT("spill_oil")) return HasField(TEXT("oil"));
        if (Id == TEXT("raise_dome")) return HasField(TEXT("dome"));
        if (Id == TEXT("vespers")) return HasField(Id) && S.Local()->Hp > 60;
        if (Id == TEXT("iron_oath")) return S.Local()->Combat.OathUntil > S.Tick;
        if (Id == TEXT("roll_shot") || Id == TEXT("shipbreaker")) return CountEvents(S, TEXT("loose")) == 3;
        if (Id == TEXT("flashpoint")) return CountEvents(S, TEXT("impact"), TEXT("steam")) == 1;
        if (Id == TEXT("peal")) return (S.Find(Foe)->Conditions & Status::Rung) != 0;
        if (Id == TEXT("brine")) return (S.Find(Foe)->Conditions & Status::Soaked) != 0;
        if (Id == TEXT("silk_cut")) return CountEvents(S, TEXT("hit"), Id) == 3;
        return CountEvents(S, TEXT("hit"), Id) > 0;
    }

    void Fighters(FChecks& Check)
    {
        FVigilSim S;
        constexpr int32 Buttons[] = {Key::SkillQ, Key::SkillE, Key::SkillR};
        for (const auto& Kit : Kits)
        {
            const float D = Kit.Ranged ? 5.f : 1.5f;
            const int32 Foe = Range(S, Kit.Hero, D);
            Press(S, Key::Light, 0, 0, 0, Foe);
            const bool Light = S.Local()->Action == Kit.Light && S.Local()->Stamina < S.Local()->MaxStamina;
            Advance(S, 48);
            const float LightDamage = S.Find(Foe)->MaxHp - S.Find(Foe)->Hp;
            const bool Contacted = CountEvents(S, TEXT("hit"), Kit.Light, S.LocalId) == 1 &&
                LightDamage > 0 && S.Local()->Fervour > 0;
            const int32 HeavyFoe = Range(S, Kit.Hero, D);
            Press(S, Key::HeavyHold, 0, 0, 0, HeavyFoe); Advance(S, 54);
            const bool Full = S.Local()->Action == TEXT("charge") && S.Local()->Charge == 1;
            Press(S, 0, 0, 0, 0, HeavyFoe);
            const bool Release = S.Local()->Action == Kit.Heavy;
            Advance(S, 55);
            const float HeavyDamage = S.Find(HeavyFoe)->MaxHp - S.Find(HeavyFoe)->Hp;
            const bool Flight = !Kit.Ranged || (CountEvents(S, TEXT("loose")) == 1 && CountEvents(S, TEXT("land")) == 1);
            Check.Test(Light && Contacted && Full && Release && Flight && HeavyDamage > LightDamage,
                FString::Printf(TEXT("%s  %s and %s"), Kit.Hero, Kit.Light, Kit.Heavy),
                FString::Printf(TEXT("light=%.0f  charged=%.0f  launches=%d"), LightDamage, HeavyDamage, CountEvents(S, TEXT("loose"))));

            for (int32 Index = 0; Index < 3; ++Index)
            {
                const FName Id = Kit.Skills[Index];
                const int32 Target = Range(S, Kit.Hero, D);
                const FVigilSkill& Skill = VigilCombat::Kit(Kit.Hero).Skills[Index];
                FVigilBody& Player = *S.Find(S.LocalId);
                Player.Fervour = 100;
                if (Id == TEXT("vespers")) Player.Hp = 60;
                if (Id == TEXT("flashpoint")) VigilCombat::Apply(S, *S.Find(Target), TEXT("soaked"), S.LocalId);
                Press(S, Buttons[Index], 0, 0, 0, Target);
                const int32 Cost = VigilCombat::Cost(Player, Index);
                const int32 Cooldown = Player.Cooldowns[Index] - S.Tick;
                const bool Paid = Skill.Id == Id && Player.Action == Id && Cost == Skill.Cost &&
                    Player.Fervour == 100 - Cost && Cooldown == Vigil::Ticks(float(Skill.CooldownMs)) &&
                    CountEvents(S, TEXT("skill"), Id, S.LocalId) == 1;
                const bool Effect = Paid && SkillEffect(S, Target, Id);
                Check.Test(Paid && Effect, FString::Printf(TEXT("%s  %s"), Kit.Hero, *Id.ToString()),
                    FString::Printf(TEXT("cost=%d  cooldown=%dt  effect=%d"), Cost, Cooldown, int32(Effect)));
            }
        }
    }

    void Rewards(FChecks& Check)
    {
        FVigilSim S;
        for (bool Alternate : {false, true})
        {
            S.Reset(117, TEXT("gilded"), TEXT("lamplight"), true);
            Add(S, TEXT("martim")); Add(S, TEXT("melodos"));
            S.Bellfounder = true;
            S.Sounding = Alternate;
            S.Start(6);
            const FName Expected = Alternate ? TEXT("sounder") : TEXT("porphyry_empress");
            const bool Cleared = FinishWatch(S);
            Check.Test(Cleared && S.Phase == TEXT("boon") && S.Local()->Experience == 610 &&
                S.Local()->BaseLoot == 229 && S.Local()->Offers.Num() == 3 &&
                S.Events.ContainsByPredicate([Expected](const FVigilEvent& E){ return E.Type == TEXT("spawn") && E.Kind == Expected; }),
                TEXT("Watch VI route preserves the first wave, boss rewards and three personal choices"), Expected.ToString());
        }
        for (int32 Party = 1; Party <= 4; ++Party)
        {
            Open(S, Party);
            S.Find(S.LocalId)->Flasks = 0;
            bool Pay = FinishWatch(S) && S.Local()->Flasks == 1;
            for (const auto& P : S.Bodies)
                if (P.IsHero()) Pay &= P.Experience == 240 && P.Tesserae == 139 && P.Drops.Num() == 1;
            const int32 OpeningXP = S.Local()->Experience, OpeningLoot = S.Local()->Tesserae;
            Open(S, Party, 3);
            S.Find(S.LocalId)->Flasks = 0;
            Pay &= FinishWatch(S) && S.Local()->Flasks == 3 && FMath::IsNearlyEqual(S.RewardNow, 1.74f, .001f);
            for (const auto& P : S.Bodies)
                if (P.IsHero()) Pay &= P.Experience == 520 && P.Tesserae == 336 && P.Drops.Num() == 1 &&
                    P.Drops[0].ToString().EndsWith(TEXT("2"));
            Check.Test(Pay, FString::Printf(TEXT("Personal rewards, flask refill and boss premium for %d player(s)"), Party),
                FString::Printf(TEXT("W1 xp=%d loot=%d  W3 xp=%d loot=%d x%.2f"),
                    OpeningXP, OpeningLoot, S.Local()->Experience, S.Local()->Tesserae, S.RewardNow));
        }

        Open(S, 3);
        if (!Check.Test(FinishWatch(S) && S.Local()->Offers.Num() == 3, TEXT("Three personal boon offers"))) return;
        const int32 A = S.Bodies[0].Id, B = S.Bodies[1].Id, C = S.Bodies[2].Id;
        const FName Offer = S.Local()->Offers[0];
        const bool Validated = !S.Choose(A, TEXT("ring")) && !S.Choose(A, TEXT("boon"), TEXT("bogus")) &&
            S.Choose(A, TEXT("boon"), Offer) && !S.Choose(A, TEXT("boon"), Offer) &&
            S.Local()->Boons.Num() == 1 && S.Local()->Boons.Contains(Offer);
        if (!Check.Test(Validated && PickBoons(S) && S.OathOffers.Num() == 3 && S.Local()->Drops.Num() == 1 &&
            S.Find(B)->Drops.Num() == 1,
            TEXT("Boon is offered, personal and single-use, then three oath offers"))) return;

        const FName Owned = S.Local()->Drops[0];
        const bool Purse = S.Choose(A, TEXT("purse")) && S.Local()->Purse.IsNone() &&
            !S.Choose(A, TEXT("purse"), TEXT("tesserae")) && !S.Choose(A, TEXT("purse"), TEXT("relic")) &&
            !S.Choose(A, TEXT("purse"), S.Find(B)->Drops.Last()) && S.Choose(A, TEXT("purse"), Owned) &&
            S.Local()->Purse == Owned;
        Check.Test(Purse, TEXT("Purse accepts a personal drop or empty, rejects unowned gear, currency and relic IDs"),
            FString::Printf(TEXT("protected=%s"), *S.Local()->Purse.ToString()));

        S.Find(C)->Tesserae += 1;
        const FName Less = S.OathOffers[0], More = S.OathOffers[1];
        const bool Voted = !S.Choose(B, TEXT("oath"), TEXT("bogus")) && S.Choose(A, TEXT("ring")) &&
            !S.Choose(A, TEXT("oath"), More) && S.Choose(B, TEXT("oath"), Less) && S.Choose(C, TEXT("oath"), More);
        S.Step();
        const bool Next = S.Watch == 2 && S.Party() == 2 && S.Phase == TEXT("breath") && S.Until == S.Tick + 180 &&
            S.Oaths.Num() == 1 && S.Oaths[0] == More && CountEvents(S, TEXT("ringOut")) == 1;
        const bool Continued = FinishWatch(S) && S.Find(A)->Banked == 139 && S.Find(A)->Experience == 240 &&
            S.Find(A)->Drops.Num() == 1 && S.Find(B)->Experience > 240 && S.Find(B)->Drops.Num() == 2;
        Check.Test(Voted && Next && Continued, TEXT("Solo extraction is final, the richest remaining vote breaks a tie"),
            FString::Printf(TEXT("bank=%d  left xp=%d  stayed xp=%d"), S.Find(A)->Banked, S.Find(A)->Experience, S.Find(B)->Experience));

        // Local reward cards stay until the last human decision, even with
        // allied bots. Cross both old timeouts before making each choice.
        for (int32 Seats=1; Seats<=4; ++Seats)
        {
            Open(S,Seats);
            bool Pending=FinishWatch(S) && !S.Online && S.Until==0 && !S.Local()->Offers.IsEmpty();
            const auto Hand=S.Local()->Offers;
            Advance(S,2200);
            Pending &= S.Phase==TEXT("boon") && S.Until==0 && S.Local()->Offers==Hand &&
                S.Local()->Boons.IsEmpty() && S.Local()->Picked.IsNone() && PickBoons(S);
            const auto Terms=S.OathOffers;
            Advance(S,2400);
            Pending &= S.Phase==TEXT("choice") && S.Until==0 && !Terms.IsEmpty() &&
                S.OathOffers==Terms && S.Local()->Vote.IsNone() && !S.Local()->RungOut;
            for (const auto& P:S.Bodies)
                if (P.IsHero() && P.Live()) Pending &= S.Choose(P.Id,TEXT("ring"));
            S.Step();
            Check.Test(Pending && S.Result==TEXT("rang_out") && S.Local()->Banked>0,
                TEXT("Solo rewards wait for input, then bank normally"),FString::Printf(TEXT("seats=%d"),Seats));
        }

        Open(S);
        S.Online=true;
        if (!Check.Test(FinishWatch(S) && !S.Local()->Offers.IsEmpty() && S.Until == S.Tick + 1200,
            TEXT("Online boon timer starts at 20 seconds"))) return;
        const FName Default = S.Local()->Offers[0];
        Advance(S, 1199);
        const bool Before = S.Phase == TEXT("boon") && S.Local()->Boons.IsEmpty();
        S.Step();
        const bool Picked = S.Phase == TEXT("choice") && S.Until == S.Tick + 2100 && S.Local()->Boons.Contains(Default);
        Advance(S, 2129);
        const bool Grace = S.Phase == TEXT("choice") && !S.Local()->RungOut;
        S.Step();
        Check.Test(Before && Picked && Grace && S.Phase == TEXT("over") && S.Result == TEXT("rang_out") &&
            S.Local()->Banked == 139, TEXT("Timeout chooses first boon, then banks after 35 seconds plus 30 network ticks"));

        // A timeout and the next breath can share one simulation tick.
        // The companion's next Watch must not appear on the leaver's receipt.
        for (int32 At=1; At<12; ++At)
        {
            Open(S, 2, At);
            S.Online=true;
            if (!Check.Test(FinishWatch(S) && PickBoons(S) && !S.OathOffers.IsEmpty(),
                TEXT("Split vote fixture reaches a choice"), FString::FromInt(At))) return;
            const int32 Leaver=S.Bodies[1].Id;
            const int32 AtRisk=S.Find(Leaver)->Tesserae;
            const int32 EarnedXP=S.Find(Leaver)->Experience;
            S.Choose(S.LocalId,TEXT("oath"),S.OathOffers[0]);
            S.Tick=S.Until+29;
            S.Step();
            const auto* Exited=S.Find(Leaver);
            const FName Expected=At>=9 ? TEXT("dawn"):TEXT("rang_out");
            Check.Test(Exited && S.Watch==At+1 && S.Phase==TEXT("breath") && Exited->RungOut &&
                Exited->Banked==AtRisk && Exited->Experience==EarnedXP && Exited->SettlementWatch(S.Watch)==At &&
                Exited->SettlementOutcome(S.Result)==Expected && Exited->SettlementOutcome(TEXT("dawn"))==Expected &&
                Exited->SettlementOutcome(TEXT("fell"))==Expected,
                TEXT("Timed-out seat keeps the actual departure Watch, outcome and earnings"),FString::FromInt(At));
        }

        Open(S, 2, 3);
        if (!Check.Test(FinishWatch(S) && PickBoons(S), TEXT("Boss clear reaches a personal choice"))) return;
        const int32 Ring = S.Bodies[0].Id, Stay = S.Bodies[1].Id;
        const FName Oath = S.OathOffers[0];
        S.Choose(Ring, TEXT("ring"));
        S.Choose(Stay, TEXT("oath"), Oath);
        S.Step();
        const float Bonus = (Oath == TEXT("two_captains") || Oath == TEXT("all_at_once")) ? .25f :
            (Oath == TEXT("full_benches") || Oath == TEXT("oil_on_water") || Oath == TEXT("dry_throat") ||
             Oath == TEXT("shallow_cup") || Oath == TEXT("twin_hounds") || Oath == TEXT("honour_guard") ||
             Oath == TEXT("narrow_choice")) ? .20f : .15f;
        Check.Test(S.Watch == 4 && S.Find(Ring)->Banked == 336 && S.Find(Stay)->Banked == 0 &&
            FMath::IsNearlyEqual(S.RewardNow, 1.45f + Bonus, .001f) &&
            S.Find(Stay)->Tesserae == FMath::RoundToInt(193.f * (1.45f + Bonus)),
            TEXT("Lighting the next lamp forfeits the 20 percent extraction premium"),
            FString::Printf(TEXT("ring=%d  stayed=%d x%.2f"), S.Find(Ring)->Banked, S.Find(Stay)->Tesserae, S.RewardNow));

        Open(S);
        S.Oaths.Add(TEXT("second_breath"));
        Advance(S, 180); Defeat(S); S.Step();
        const bool Rose = S.Phase == TEXT("wave") && Living(S) == 1 && S.Local()->Experience == 60;
        Defeat(S); S.Step();
        Check.Test(Rose && S.Phase == TEXT("breath") && S.Local()->Experience == 60 && FinishWatch(S) &&
            S.Local()->Experience == 240, TEXT("Second Breath raises exactly one enemy without duplicate XP"));
    }

    void Burdens(FChecks& Check)
    {
        FVigilSim S;
        S.Reset(41, TEXT("gilded"), TEXT("lamplight"));
        Add(S, TEXT("martim"));
        S.Oaths = {TEXT("full_benches"), TEXT("two_captains"), TEXT("heavy_hands"), TEXT("dry_throat")};
        S.Start();
        const bool Terms = S.Local()->Flasks == 2 && FMath::IsNearlyEqual(S.RewardNow, 1.8f, .001f);
        Press(S, Key::Dodge, 1);
        const float DodgeCost = S.Local()->MaxStamina - S.Local()->Stamina;
        Advance(S, 179);
        int32 Captains = 0;
        for (const auto& B : S.Bodies) Captains += B.Kind == TEXT("bronze_sentinel");
        const int32 Count = Living(S);
        Defeat(S); S.Step();
        const int32 FirstXP = S.Local()->Experience;
        const bool Complete = FinishWatch(S);
        Check.Test(Terms && FMath::IsNearlyEqual(DodgeCost, 30.8f, .001f) && Captains == 1 && Count == 9 &&
            FirstXP == 150 && Complete && S.Local()->Experience == 380 && S.Local()->Flasks == 2,
            TEXT("Full Benches, Two Captains, Heavy Hands and Dry Throat stack and respect the flask cap"),
            FString::Printf(TEXT("dodge=%.1f  enemies=%d  captains=%d  xp=%d->%d  flasks=%d"),
                DodgeCost, Count, Captains, FirstXP, S.Local()->Experience, S.Local()->Flasks));

        const int32 Foe = Range(S, TEXT("martim"), 1.5f, TEXT("drowned_oarsman"));
        S.Oaths.Add(TEXT("oil_on_water"));
        VigilCombat::Hit(S, *S.Find(S.LocalId), *S.Find(Foe), TEXT("thrust_1"), 500, 0, 0);
        const bool OnDeath = S.Fields.Num() == 1 && S.Fields[0].By == Foe && S.Fields[0].Kind == TEXT("fire") &&
            S.Fields[0].Combat.bHostile && S.Fields[0].Until == S.Tick + 240;
        S.Step();
        Check.Test(OnDeath && S.Phase == TEXT("breath") && S.Fields.IsEmpty(),
            TEXT("Oil on Water leaves four seconds of hostile fire and the next breath clears it"));

        S.Reset(41, TEXT("gilded"), TEXT("lamplight"), true);
        const int32 A = Add(S, TEXT("martim")), B = Add(S, TEXT("toxotes"));
        S.Oaths = {TEXT("short_wick"), TEXT("lamp_tithe"), TEXT("stone_nerves"), TEXT("quickening"),
            TEXT("twin_hounds"), TEXT("long_draw"), TEXT("shallow_cup")};
        S.Find(A)->Fervour = 23; S.Find(B)->Fervour = 7;
        S.Lamps &= ~(1 << 5);
        S.Start();
        const bool Tax = S.Find(A)->Fervour == 3 && S.Find(B)->Fervour == 0 &&
            S.Lamps == (4095 & ~0x249 & ~(1 << 5)) && FMath::IsNearlyEqual(S.RewardNow, 2.15f, .001f);
        Put(*S.Find(A), -7.5f, 15);
        Press(S, Key::Interact); Press(S, 0);
        const bool Relit = (S.Lamps & 1) && !(S.Lamps & (1 << 5));
        Advance(S, 178);
        bool Tough = true;
        int32 Hounds = 0, Archers = 0, Sailors = 0;
        for (const auto& E : S.Bodies) if (!E.IsHero() && E.Live())
        {
            FVigilBody Base;
            Base.Kind = E.Kind;
            VigilEnemies::Init(Base);
            Tough &= FMath::IsNearlyEqual(E.MaxStagger, Base.MaxStagger * 1.2f, .001f);
            Hounds += E.Kind == TEXT("gilt_hound");
            Archers += E.Kind == TEXT("cinder_archer");
            Sailors += E.Kind == TEXT("drowned_oarsman");
        }
        Check.Test(Tough && Hounds == 2 && Archers == 1 && Sailors == 9,
            TEXT("Stone Nerves raises ordinary stagger thresholds and both reinforcement oaths preserve the original roster"));
        bool Spare = true;
        for (auto& E : S.Bodies) if (!E.IsHero() && E.Live())
        {
            if (Spare && E.Kind == TEXT("drowned_oarsman")) { Spare = false; continue; }
            E.Hp = 0;
        }
        S.Step();
        const bool Shared = S.Find(A)->Experience > 0 && S.Find(A)->Experience < 60;
        Defeat(S); S.Step();
        const bool FirstWave = S.Find(A)->Experience == 60 && S.Find(B)->Experience == 60;
        const bool OneTithe = S.Find(A)->Fervour == 3 && (S.Lamps & 1);
        if (!Check.Test(FinishWatch(S) && PickBoons(S), TEXT("Stacked oaths reach the first vote"))) return;
        Check.Test(Shared && FirstWave && S.Find(A)->Experience == 240 && S.Find(B)->Experience == 240 &&
            S.Find(A)->BaseLoot == 121 && S.Find(B)->BaseLoot == 121,
            TEXT("Reinforcements share the wave budget through the final kill without inflating XP or base loot"));
        S.Find(A)->Fervour = 40;
        S.Choose(A, TEXT("oath"), S.OathOffers[0]); S.Choose(B, TEXT("oath"), S.OathOffers[0]); S.Step();
        Check.Test(Tax && Relit && OneTithe && S.Watch == 2 && S.Find(A)->Fervour == 20 && !(S.Lamps & 0x249),
            TEXT("Short Wick lamps can be relit and Lamp Tithe takes at most twenty once per Watch"));

        S.Reset(41, TEXT("gilded"), TEXT("lamplight"));
        Add(S, TEXT("martim"));
        S.Oaths.Add(TEXT("stone_nerves"));
        S.Start(3, true); Advance(S, 180);
        FVigilBody Warden;
        Warden.Kind = TEXT("chain_warden");
        VigilEnemies::Init(Warden);
        Check.Test(S.Bodies.Num() == 2 && S.Bodies[1].IsBoss() && S.Bodies[1].MaxStagger == Warden.MaxStagger,
            TEXT("Stone Nerves leaves the boss stagger threshold alone"));

        for (bool Legacy : {false, true})
        {
            S.Reset(41, TEXT("gilded"), TEXT("lamplight"));
            S.LegacyDraft = Legacy;
            const int32 Hero = Add(S, TEXT("martim"));
            S.Find(Hero)->Fervour = 40;
            S.Oaths = {TEXT("quickening"), TEXT("lamp_tithe")};
            S.Start(); Advance(S, 180); KeepWave(S);
            const int32 Delay = Legacy ? 2700 : 1800;
            const int32 Landing = S.WaveStart + Delay;
            Advance(S, Delay - 181);
            const bool Before = !S.NextWave && S.Wave == 1;
            S.Step();
            const bool Warning = S.NextWave == Landing && S.Tick == Landing - 180;
            Advance(S, 179);
            const bool Last = S.Wave == 1;
            S.Step();
            Check.Test(Before && Warning && Last && S.Wave == 2 && S.WaveStart == Landing &&
                S.Find(Hero)->Fervour == (Legacy ? 25 : 20) && Living(S, 1) && Living(S, 2),
                Legacy ? TEXT("Legacy Quickening joins waves at 45 seconds and retains the old tithe") :
                TEXT("Quickening joins waves at 30 seconds after a full three-second warning"));
        }
        S.Reset(41, TEXT("gilded"), TEXT("lamplight"));
        Add(S, TEXT("martim")); S.Oaths.Add(TEXT("quickening"));
        S.Start(3); Advance(S, 180); KeepWave(S); Advance(S, 3601);
        Check.Test(S.Wave == 1 && !S.NextWave && Living(S, 1) && !Living(S, 2),
            TEXT("Quickening never starts a boss while ordinary enemies are alive"));

        for (FName Nave : {FName(TEXT("gilded")), FName(TEXT("burning"))})
        {
            S.Reset(41, Nave, TEXT("lamplight"));
            const int32 Hero = Add(S, TEXT("martim"));
            S.Oaths = {TEXT("shallow_cup"), TEXT("dry_throat")};
            S.Start(); S.Find(Hero)->Hp = 1;
            Press(S, Key::Flask); Advance(S, 65);
            const bool Delayed = S.Find(Hero)->Hp == 1 && S.Find(Hero)->Flasks == 1;
            S.Step();
            const float Grant = S.Find(Hero)->MaxHp * .45f * .75f * (Nave == TEXT("burning") ? .75f : 1.f);
            Check.Test(Delayed && S.Find(Hero)->Hp == 1 + FMath::RoundToFloat(Grant),
                TEXT("Shallow Cup reduces only the flask grant before nave scaling"), Nave.ToString());
        }
    }

    void Arena(FChecks& Check)
    {
        float Worst = MAX_flt;
        for (float Sign : {-1.f, 1.f})
            for (float Row : {-6.6f, -2.2f, 2.2f, 6.6f})
                for (float Offset : {0.f, -.1f, .1f, -.375f, .375f})
                {
                    float X = 15.57f * Sign, Z = Row + Offset;
                    VigilArena::Place(X, Z, .43f);
                    const float Pillar = FMath::Sqrt(FMath::Square(X - Sign * 14.6f) + FMath::Square(Z - Row));
                    Worst = FMath::Min(Worst, FMath::Min(VigilArena::Clearance(X, Z) - .43f, Pillar - 1.05f));
                }
        Check.Test(Worst >= -.0001f, TEXT("Outer columns never force a fighter through the wall"),
            FString::Printf(TEXT("40 placements  worst margin=%.5fm"), Worst));
    }

    void Journey(FChecks& Check)
    {
        const auto Fresh = [](const TArray<FName>& Offered, const TArray<FName>& Taken, int32 Size = 3)
        {
            if (Offered.Num() != Size) return false;
            for (int32 I = 0; I < Size; ++I)
                if (Offered[I].IsNone() || Offered[I] == TEXT("keep_vigil") || Taken.Contains(Offered[I]) ||
                    Offered[I] == Offered[(I + 1) % Size]) return false;
            return true;
        };
        const TArray<FName> LateBoons = {TEXT("undertow"), TEXT("river_step"), TEXT("cool_blood"),
            TEXT("cut_glass"), TEXT("starfall"), TEXT("clear_pane")};
        const TArray<FName> LateOaths = {TEXT("short_wick"), TEXT("lamp_tithe"), TEXT("stone_nerves"),
            TEXT("quickening"), TEXT("twin_hounds"), TEXT("long_draw"), TEXT("shallow_cup")};
        FVigilSim S;
        const TArray<FName> Materials[] = {
            {TEXT("ember_step"), TEXT("lit_edge"), TEXT("kindling"), TEXT("hot_wine"), TEXT("spare_oil")},
            {TEXT("gold_answer"), TEXT("last_leaf"), TEXT("gilders_hand"), TEXT("assay"), TEXT("carry_standard")},
            {TEXT("toll"), TEXT("deep_voice"), TEXT("aftersound"), TEXT("passing_bell"), TEXT("paid_back"), TEXT("call_response")},
            {TEXT("undertow"), TEXT("river_step"), TEXT("cool_blood"), TEXT("backwash"), TEXT("two_tanks")},
            {TEXT("cut_glass"), TEXT("starfall"), TEXT("clear_pane"), TEXT("thin_glass"), TEXT("open_eye"), TEXT("borrowed_blow")}
        };
        const auto Groups = [&Materials](const TArray<FName>& Cards)
        {
            int32 Mask = 0;
            for (FName Id : Cards)
                for (int32 I = 0; I < int32(UE_ARRAY_COUNT(Materials)); ++I)
                    if (Materials[I].Contains(Id)) Mask |= 1 << I;
            return Mask;
        };
        int32 Seen = 0;
        bool Stable = true;
        for (int32 Seed = 1; Seed <= 16 && Stable; ++Seed)
        {
            S.Reset(Seed, TEXT("gilded"), TEXT("lamplight"));
            Add(S, TEXT("martim")); S.Start();
            FVigilSim Legacy = S;
            Legacy.LegacyDraft = true;
            Stable = FinishWatch(S) && FinishWatch(Legacy) && Fresh(S.Local()->Offers, S.Local()->Boons);
            if (!Stable) break;
            int32 Mask = 0;
            for (const FName Id : S.Local()->Offers)
            {
                const int32 Bit = Groups({Id});
                Stable &= Bit != 0 && !(Mask & Bit);
                Mask |= Bit;
            }
            Seen |= Mask;
            for (FName Id : Legacy.Local()->Offers) Stable &= !LateBoons.Contains(Id);
            Stable &= PickBoons(S) && PickBoons(Legacy) && Fresh(S.OathOffers, S.Oaths);
            for (FName Id : Legacy.OathOffers) Stable &= !LateOaths.Contains(Id);
            Stable &= S.Rng.FRand() == Legacy.Rng.FRand() && S.Local()->Drops == Legacy.Local()->Drops;
        }
        Check.Test(Stable && Seen == 31, TEXT("Opening draws reach all five materials and preserve legacy RNG and drops"));
        bool Third = true;
        const FName Signatures[] = {TEXT("carry_standard"), TEXT("open_eye"), TEXT("spare_oil"), TEXT("paid_back"),
            TEXT("borrowed_blow"), TEXT("call_response"), TEXT("two_tanks")};
        for (int32 K = 0; K < int32(UE_ARRAY_COUNT(Kits)); ++K)
        for (bool Narrow : {false, true})
        {
            S.Reset(117 + K, TEXT("drowned"), TEXT("dusk"));
            const int32 Player = Add(S, Kits[K].Hero);
            if (Narrow) S.Oaths.Add(TEXT("narrow_choice"));
            S.Start(3, true);
            const bool Complete = FinishWatch(S);
            Third &= Complete && Fresh(S.Local()->Offers, S.Local()->Boons, Narrow ? 2 : 3);
            if (!Third) continue;
            Third &= S.Local()->Offers[1] == Signatures[K] && VigilDeck::Signature(Kits[K].Hero) == Signatures[K] &&
                !S.Choose(Player, TEXT("boon"), Signatures[(K + 1) % UE_ARRAY_COUNT(Signatures)]) &&
                S.Choose(Player, TEXT("boon"), Signatures[K]) && PickBoons(S) && Fresh(S.OathOffers, S.Oaths);
        }
        Check.Test(Third, TEXT("Watch III reserves the right signature for every class, even under Narrow Choice"));
        bool Distinct = true;
        for (const auto& Pool : Materials)
        {
            FVigilBody Tester;
            Tester.Boons = {Pool[0], Pool[0], Pool[1]};
            const FName Group = VigilDeck::Material(Pool[0]);
            Distinct &= !VigilDeck::Chord(Tester, Group);
            Tester.Boons.Add(Pool[3]);
            Distinct &= VigilDeck::Chord(Tester, Group) && VigilDeck::Count(Tester.Boons, Group) == 3;
            Tester.Boons.Add(Pool[4]);
            Distinct &= VigilDeck::Chord(Tester, Group) && VigilDeck::Count(Tester.Boons, Group) == 4;
        }
        Check.Test(Distinct, TEXT("Any three different choices complete a chord and a fourth preserves it"));
        // Logout removes the old body. Reconnect allocates a fresh identity.
        // Cover a disconnect before picking, after picking, and after voting.
        bool Clean = true;
        for (int32 Point = 0; Point < 3 && Clean; ++Point)
        {
            S.Reset(117, TEXT("drowned"), TEXT("dusk"), true);
            const int32 HostId = Add(S, TEXT("martim")), OldId = Add(S, TEXT("toxotes"));
            S.Start();
            Clean = FinishWatch(S) && Fresh(S.Local()->Offers, S.Local()->Boons) &&
                Fresh(S.Find(OldId)->Offers, S.Find(OldId)->Boons);
            if (!Clean) break;
            const FName OldCard = S.Find(OldId)->Offers[1];
            if (Point >= 1) Clean &= S.Choose(OldId, TEXT("boon"), OldCard);
            if (Point == 2)
            {
                Clean &= PickBoons(S) && Fresh(S.OathOffers, S.Oaths);
                if (!Clean) break;
                Clean &= S.Choose(OldId, TEXT("oath"), S.OathOffers[2]);
            }
            const TArray<FName> SavedHand = S.Local()->Offers, SavedVote = S.OathOffers;
            FRandomStream Before = S.Rng;
            S.RemoveHero(OldId);
            const int32 NewId = Add(S, TEXT("toxotes"));
            const FVigilBody& FreshGuest = *S.Find(NewId);
            FRandomStream After = S.Rng;
            Clean &= NewId != OldId && !S.Find(OldId) && S.Host == HostId && S.Party() == 2 &&
                FreshGuest.Offers.IsEmpty() && FreshGuest.Drops.IsEmpty() && FreshGuest.Boons.IsEmpty() &&
                FreshGuest.Picked == TEXT("joined") && FreshGuest.Vote.IsNone() && !FreshGuest.Experience &&
                !FreshGuest.Tesserae && !S.Choose(NewId, TEXT("boon"), OldCard) &&
                !S.Choose(OldId, TEXT("boon"), OldCard) && S.Local()->Offers == SavedHand &&
                S.OathOffers == SavedVote && Before.FRand() == After.FRand();
            Clean &= PickBoons(S) && Fresh(S.OathOffers, S.Oaths);
            if (!Clean) break;
            const FName Oath = S.OathOffers[0];
            Clean &= S.Choose(HostId, TEXT("oath"), Oath) && S.Choose(NewId, TEXT("oath"), Oath);
            S.Step();
            Clean &= S.Watch == 2 && S.Oaths.Num() == 1 && S.Oaths[0] == Oath &&
                S.Find(NewId)->Picked.IsNone() && S.Find(NewId)->Vote.IsNone() && FinishWatch(S);
            Clean &= Fresh(S.Find(NewId)->Offers, S.Find(NewId)->Boons, Oath == TEXT("narrow_choice") ? 2 : 3) &&
                S.Find(NewId)->Drops.Num() == 1;
        }
        Check.Test(Clean, TEXT("Rejoining between Watches cannot keep a stale vote or redraw a personal hand"));
        Open(S);
        int32 LastXP = 0;
        bool Offers = true, Extraction = false, Echo = false;
        for (int32 Watch = 1; Watch <= 12; ++Watch)
        {
            if (S.Watch != Watch || !FinishWatch(S)) { Offers = false; break; }
            Offers &= S.Local()->Experience > LastXP && S.Local()->Drops.Num() == Watch;
            LastXP = S.Local()->Experience;
            if (Watch == 12)
            {
                Echo = S.Phase == TEXT("over") && S.Result == TEXT("dawn") && S.Local()->Banked > 0 &&
                    S.Local()->Banked == S.Local()->Tesserae && S.Events.ContainsByPredicate([](const FVigilEvent& E)
                    { return E.Type == TEXT("spawn") && E.Kind == TEXT("echo"); });
                break;
            }
            const int32 Width = S.Oaths.Contains(TEXT("narrow_choice")) ? 2 : 3;
            Offers &= S.Phase == TEXT("boon") && Fresh(S.Local()->Offers, S.Local()->Boons, Width);
            const int32 Owned = Groups(S.Local()->Boons);
            if (Owned != 31 && S.Local()->Offers.Num() == 3)
                Offers &= !(Owned & Groups({S.Local()->Offers[2]}));
            if (!PickBoons(S)) { Offers = false; break; }
            Offers &= Fresh(S.OathOffers, S.Oaths) && S.Local()->Boons.Num() == Watch;
            Offers &= Watch <= 8 || !S.OathOffers.Contains(TEXT("narrow_choice"));
            Offers &= Watch < 11 || !S.OathOffers.Contains(TEXT("quickening"));
            if (Watch == 9)
            {
                FVigilSim Dawn = S;
                Dawn.Choose(Dawn.LocalId, TEXT("ring"));
                Dawn.Step();
                Extraction = Dawn.Result == TEXT("dawn") && Dawn.Local()->Banked == Dawn.Local()->Tesserae &&
                    Dawn.Local()->Banked > 0;
            }
            S.Choose(S.LocalId, TEXT("oath"), S.OathOffers[0]);
            S.Step();
            Offers &= S.Phase == TEXT("breath") && S.Until == S.Tick + 180 && S.Oaths.Num() == Watch;
            S.Events.Reset();
        }
        Check.Test(Offers && S.Local()->Boons.Num() == 11 && S.Oaths.Num() == 11,
            TEXT("Every Watch offers the correct number of fresh boons and three timely oaths"),
            FString::Printf(TEXT("boons=%d  oaths=%d  drops=%d"), S.Local()->Boons.Num(), S.Oaths.Num(), S.Local()->Drops.Num()));
        Check.Test(Extraction && Echo, TEXT("Both dawn branches bank correctly on Watch 9 or after the Watch 12 Echo"),
            FString::Printf(TEXT("watch=%d  xp=%d  bank=%d"), S.Watch, LastXP, S.Local()->Banked));

        // Old or edited runs may have exhausted the deck before dawn.
        Open(S, 1, 4);
        S.LegacyDraft = true;
        S.Oaths = {TEXT("full_benches"), TEXT("two_captains"), TEXT("oil_on_water"), TEXT("second_breath"),
            TEXT("dry_throat"), TEXT("heavy_hands"), TEXT("short_wick"), TEXT("lamp_tithe"), TEXT("stone_nerves"),
            TEXT("quickening"), TEXT("twin_hounds"), TEXT("long_draw"), TEXT("shallow_cup")};
        if (!Check.Test(FinishWatch(S) && PickBoons(S) && S.OathOffers.Num() == 1 && S.OathOffers[0] == TEXT("keep_vigil"),
            TEXT("Keep the Vigil remains available on a fully exhausted legacy deck"))) return;
        const float Prior = S.RewardNow;
        S.Choose(S.LocalId, TEXT("oath"), TEXT("keep_vigil")); S.Step();
        Check.Test(S.Watch == 5 && FMath::IsNearlyEqual(S.RewardNow, Prior + .1f, .001f),
            TEXT("The legacy fallback still continues the night with its original bonus"));

        Open(S);
        Advance(S, 180);
        for (auto& B : S.Bodies) if (!B.IsHero()) { B.Hp = 0; break; }
        S.Step();
        const int32 Early = S.Local()->Experience;
        const int32 Late = Add(S, TEXT("toxotes"));
        Defeat(S); S.Step();
        Check.Test(Early == 10 && S.Local()->Experience == 60 && S.Find(Late)->Experience == 50,
            TEXT("A mid-wave join shares only remaining XP"), FString::Printf(TEXT("starter=%d  late=%d"),
                S.Local()->Experience, S.Find(Late)->Experience));

        Open(S, 2);
        Advance(S, 180);
        const int32 Lost = S.Bodies[1].Id;
        FVigilBody& Fallen = *S.Find(Lost);
        Fallen.Hp = 0; Fallen.DownUntil = S.Tick + 1;
        S.Step();
        const bool Finished = FinishWatch(S);
        Check.Test(Finished && S.Find(Lost)->Out && S.Find(Lost)->SettlementWatch(12)==1 &&
            S.Find(Lost)->SettlementOutcome(TEXT("dawn"))==TEXT("fell") && !S.Find(Lost)->Experience && S.Find(Lost)->Drops.IsEmpty() &&
            S.Find(Lost)->Offers.IsEmpty() && S.Local()->Experience == 240, TEXT("A lost fighter cannot collect later XP, gear or boons"));

        Open(S);
        if (!Check.Test(FinishWatch(S) && PickBoons(S) && !S.Local()->Drops.IsEmpty(),
            TEXT("Purse loss fixture reaches a choice with loot"))) return;
        const FName Safe = S.Local()->Drops[0];
        S.Choose(S.LocalId, TEXT("purse"), Safe);
        S.Choose(S.LocalId, TEXT("oath"), S.OathOffers[0]); S.Step();
        Advance(S, 180);
        FVigilBody& Solo = *S.Find(S.LocalId);
        Solo.SecondWind = false;
        for (auto& B : S.Bodies) if (!B.IsHero() && B.Live())
        {
            VigilCombat::Hit(S, B, Solo, TEXT("overhead"), 500, 0, UE_PI, true);
            break;
        }
        S.Step();
        Check.Test(S.Result == TEXT("fell") && !S.Local()->Banked && S.Local()->Experience == 240 &&
            S.Local()->Purse == Safe, TEXT("Falling after continuing banks nothing and preserves XP and the selected purse"),
            FString::Printf(TEXT("bank=%d  xp=%d  purse=%s"), S.Local()->Banked, S.Local()->Experience, *S.Local()->Purse.ToString()));
    }

#include "VigilTests.Controls.inl"
#include "VigilTests.Balance.inl"
}

bool Run(FString& Report, bool bBalance)
{
    Report.Reset();
    Report += TEXT("Vigil gameplay QA  /  60 Hz  /  deterministic fixtures and ordinary inputs\n");
    FChecks Check{Report};
    FString Detail;
    const bool Combat = VigilCombat::Check(Detail);
    Check.Test(Combat, TEXT("Combat fixtures including talents, conditions and projectile flight"), Detail);
    Detail.Reset();
    const bool Host = VigilEnemies::Check(Detail);
    Check.Test(Host, TEXT("Host timings, Warden chain, Empress doubles, Quadriga crash, lamps and gaze"), Detail);
    Arena(Check);
    CountIn(Check);
    Timers(Check);
    Naves(Check);
    Roster(Check);
    Bosses(Check);
    Survival(Check);
    Protection(Check);
    Contact(Check);
    Fighters(Check);
    Rewards(Check);
    Burdens(Check);
    Journey(Check);
    Controls(Check);
    Tactics(Check);
    Replay(Check);
    Playable(Check);
    if (bBalance) Balance(Check);
    Report.Appendf(TEXT("\nVigil gameplay  %d passed  %d failed\n"), Check.Passed, Check.Failed);
    return Check.Failed == 0;
}
}
