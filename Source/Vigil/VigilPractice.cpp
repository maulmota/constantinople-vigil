#include "VigilPractice.h"

#include "VigilCombat.h"
#include "VigilEnemies.h"
#include "VigilSim.h"

namespace VigilPractice
{
namespace
{
    constexpr int32 QuietTicks = 5 * Vigil::Rate;
    constexpr float PostZ = 12.5f;
    constexpr float ArmReach = 2.55f;

    int32 BossWatch(FName Target)
    {
        if (Target==TEXT("chain_warden") || Target==TEXT("bellfounder")) return 3;
        if (Target==TEXT("porphyry_empress") || Target==TEXT("sounder")) return 6;
        if (Target==TEXT("quadriga") || Target==TEXT("horologist")) return 9;
        if (Target==TEXT("echo") || Target==TEXT("keeper")) return 12;
        return 0;
    }

    void SetPost(FVigilSim& S)
    {
        S.Phase=TEXT("wave");
        S.Wave=S.Waves=S.EnemiesLeft=1;
        S.WaveStart=S.Tick;
        auto& P=S.Bodies[0];
        P.X=P.PrevX=0;
        P.Z=P.PrevZ=PostZ+1.7f;
        P.Yaw=P.Input.Aim=UE_PI;
        P.Fervour=P.MaxFervour;

        // A combat body, deliberately absent from the monster roster,
        // encounter budget, spawn telegraphs, and multiplayer protocol.
        auto& B=S.Bodies.AddDefaulted_GetRef();
        B.Id=S.Next++;
        B.Kind=TEXT("practice_post");
        B.Name=S.Defence ? TEXT("Guard post") : TEXT("Practice post");
        B.Z=B.PrevZ=PostZ;
        B.Height=1.82f;
        B.Radius=.43f;
        B.MaxStagger=60;
        B.Hp=B.MaxHp=60000; // refreshed after every tick, including executions
        B.Act(S.Tick,TEXT("idle"));
    }

    void ReadyPost(FVigilSim& S)
    {
        auto& B=S.Bodies[1];
        const int32 Next=S.Tick+1;
        B.Combat.PushX=B.Combat.PushZ=0;
        if (B.Action==TEXT("idle") || B.Combat.ExecutionOwner || Next<B.FrozenUntil ||
            Next-B.ActionTick<B.Duration()) return;
        if (B.Action==TEXT("staggered")) B.Stagger=0;
        if (S.Defence && !B.Enemy.Move.IsNone()) VigilEnemies::Interrupt(S,B);
        B.Act(Next,TEXT("idle"));
    }

    struct FPostStroke
    {
        FName Move, Shape;
        int32 Windup, Active, Recovery;
        float Span, Damage;
        int32 Travel;
        bool Red;
    };

    void WindUp(FVigilSim& S, FVigilBody& B, const FVigilBody& P, const FPostStroke& M)
    {
        const float X=P.X-B.X, Z=P.Z-B.Z;
        if (S.Tick-S.WaveStart<Vigil::Rate || X*X+Z*Z>FMath::Square(ArmReach+P.Radius) ||
            S.Blocked(B.X,B.Z,P.X,P.Z)) return;

        // Commit once. The player can leave the lane or walk behind the arm.
        B.Yaw=FMath::Atan2(X,Z);
        B.Act(S.Tick,M.Move,M.Windup,M.Active,M.Recovery);
        B.Target=B.Enemy.Target=P.Id;
        B.Enemy.Move=M.Move;
        B.Enemy.AimLock=S.Tick; // native hitstop retimes both the action and its warning
        B.Enemy.LastActive=-1;
        B.Enemy.LastStrike[0]=0;
        B.Enemy.bReleased=false;

        auto& W=S.Warnings.AddDefaulted_GetRef();
        W.Id=S.Next++; W.By=B.Id; W.Tick=W.AimLockTick=S.Tick; W.Lands=S.Tick+B.Windup;
        W.Move=M.Move; W.Shape=M.Shape; W.Red=M.Red;
        W.X=B.X; W.Z=B.Z; W.Yaw=B.Yaw;
        if (M.Shape==TEXT("line")) { W.Length=ArmReach; W.Width=M.Span; }
        else { W.Radius=ArmReach; W.Angle=M.Span; }
        auto& E=S.Emit(TEXT("telegraph"),B.Id,P.Id);
        E.Id=W.Id; E.Move=W.Move; E.Kind=W.Shape;
        E.X=W.X; E.Z=W.Z; E.Yaw=W.Yaw; E.Radius=ArmReach;
    }

    void DefendPost(FVigilSim& S)
    {
        static const FPostStroke Sweep{TEXT("post_sweep"),TEXT("arc"),72,9,84,110,12,1,false};
        static const FPostStroke Overhead{TEXT("post_overhead"),TEXT("line"),84,1,96,.68f,20,0,true};
        auto& P=S.Bodies[0];
        auto& B=S.Bodies[1];
        auto& AI=B.Enemy;
        if (!AI.Move.IsNone() && AI.Move!=B.Action) VigilEnemies::Interrupt(S,B);
        if (!P.Live() || !B.Live() || B.Combat.ExecutionOwner || S.Tick<B.FrozenUntil) return;
        if (B.Action==TEXT("idle"))
        {
            WindUp(S,B,P,AI.Pattern ? Overhead : Sweep);
            return;
        }
        const int32 Age=S.Tick-B.ActionTick-B.Windup;
        if (AI.Move.IsNone() || Age<0 || Age>=B.Active || AI.LastActive==Age) return;
        AI.LastActive=Age;
        const auto& M=AI.Move==Overhead.Move ? Overhead : Sweep;
        if (!AI.bReleased)
        {
            AI.bReleased=true;
            AI.Pattern=M.Red ? 0 : 1; // an interrupted windup repeats the same lesson
            S.Warnings.RemoveAll([&B](const FVigilWarning& W){return W.By==B.Id && W.Move==B.Action;});
            auto& E=S.Emit(TEXT("swing"),B.Id,P.Id);
            E.Move=M.Move; E.Weight=M.Red ? TEXT("heavy") : TEXT("light");
            E.X=B.X; E.Z=B.Z; E.Yaw=B.Yaw;
        }

        // One crossing per stroke, including a dodge. Let combat resolve facing,
        // stamina, invulnerability, perfect responses and the attacker's poise.
        if (AI.LastStrike[0]) return;
        if (VigilCombat::Touches(B,P,M.Shape,ArmReach,M.Span,M.Travel,Age) && !S.Blocked(B.X,B.Z,P.X,P.Z))
        {
            AI.LastStrike[0]=P.Id;
            const FName Weight=VigilCombat::Hit(S,B,P,M.Move,M.Damage,0,FMath::Atan2(P.X-B.X,P.Z-B.Z),
                M.Red,false,0,M.Travel);
            if (Weight.IsNone())
                S.DefenceResult=P.Action==TEXT("dodge") && (P.Conditions & VigilCondition::Invulnerable)
                    ? TEXT("dodge") : TEXT("clear");
            else
            {
                S.DefenceResult=Weight==TEXT("guarded") || Weight==TEXT("perfect") ? Weight : FName(TEXT("hit"));
                // The padded arm must not walk a stationary student out of range.
                P.Combat.PushX=P.Combat.PushZ=0;
            }
        }
        else if (Age+1==B.Active) S.DefenceResult=TEXT("clear");
        else return;
        S.DefenceTick=S.Tick;
    }

    void Score(FVigilSim& S, int32 FirstEvent, bool Post)
    {
        // A render frame can collect several simulation ticks. Never replay
        // the hits that were already counted earlier in the same frame.
        for (int32 I=FirstEvent; I<S.Events.Num(); ++I)
        {
            auto& E=S.Events[I];
            if (E.Type!=TEXT("hit") && E.Type!=TEXT("tickDamage")) continue;
            if (Post && E.Type==TEXT("hit") && E.Target==S.Bodies[1].Id) E.Material=TEXT("wood");
            if (E.By!=S.LocalId || E.Target==S.LocalId || E.Damage<=0) continue;
            if (!S.PracticeHits || (Post && E.Tick-S.PracticeEnd>=QuietTicks))
            {
                S.PracticeHits=0;
                S.PracticeDamage=0;
                S.PracticeStart=E.Tick;
            }
            ++S.PracticeHits;
            S.PracticeDamage+=E.Damage;
            S.PracticeLast=E.Damage;
            S.PracticeEnd=E.Tick;
        }
    }
}

bool Begin(FVigilSim& S, FName Target)
{
    const bool Defence=Target==TEXT("guard_post");
    const bool Post=Defence || Target==TEXT("practice_post");
    const int32 Watch=BossWatch(Target);
    if ((!Post && !Watch) || S.Online || !S.Practice.IsNone() || S.Phase!=TEXT("waiting") ||
        S.Bodies.Num()!=1 || !S.Bodies[0].IsHero() || !S.Bodies[0].Live() || S.Bodies[0].Id!=S.LocalId)
        return false;

    S.Practice=Post ? FName(TEXT("practice_post")) : Target;
    S.Defence=Defence;
    S.DefenceResult=NAME_None;
    S.DefenceTick=0;
    S.Bellfounder=Target==TEXT("bellfounder");
    S.Sounding=Target==TEXT("sounder");
    S.Hour=Target==TEXT("horologist");
    S.Keeper=Target==TEXT("keeper");
    if (S.Keeper)
    {
        FVigilBody& P=S.Bodies[0];
        P.X=P.PrevX=-8.9f;
        P.Z=P.PrevZ=4;
        P.Input.Aim=P.Yaw=UE_PI;
    }
    if (S.Bellfounder || S.Sounding || S.Hour) S.Bodies[0].Z=S.Bodies[0].PrevZ=5;
    S.NightId.Reset();
    S.UpdateRewards();
    if (Post) SetPost(S);
    else S.Start(Watch,true);
    return true;
}

void Step(FVigilSim& S)
{
    if (S.Online || S.Practice.IsNone() || S.Paused || !S.Fighting() || S.Party()!=1) return;
    const bool Post=S.Practice==TEXT("practice_post");
    if (Post)
    {
        if (S.Bodies.Num()!=2 || S.Bodies[1].Kind!=S.Practice) return;
        ReadyPost(S);
    }
    const int32 FirstEvent=S.Events.Num();
    S.Step();
    if (Post && S.Defence) DefendPost(S);
    Score(S,FirstEvent,Post);
    if (!Post) return;

    auto& B=S.Bodies[1];
    B.Hp=B.MaxHp;
    auto& P=S.Bodies[0];
    if ((S.Tick-S.WaveStart)%QuietTicks==0) P.Fervour=P.MaxFervour;
    // Leave chip or missed-guard damage visible for a second, then reset for
    // the next tell. A passive post still waits five seconds after a combo.
    const bool Rested=S.Defence ? S.Tick-S.DefenceTick>=Vigil::Rate :
        S.Tick-(S.PracticeHits ? S.PracticeEnd : S.WaveStart)>=QuietTicks;
    if (Rested && P.Live())
    {
        P.Hp=P.MaxHp;
        P.Flasks=3;
    }
}

bool Check(FString& Error)
{
    Error.Reset();
    const auto Fail=[&Error](const TCHAR* Message)
    {
        Error=FString::Printf(TEXT("Practice failed at %s"),Message);
        return false;
    };
    FVigilSim S;
    const auto Reset=[&S](FName Hero=TEXT("martim"),bool Online=false)
    {
        S.Reset(117,TEXT("gilded"),TEXT("lamplight"),Online);
        FVigilBuild Build;
        Build.Hero=Hero;
        Build.CritChance=0;
        S.AddHero(Build,TEXT("Witness"));
    };
    const auto Advance=[&S](int32 Ticks){ for (int32 I=0; I<Ticks; ++I) Step(S); };
    const auto Press=[&S](int32 Buttons)
    {
        FVigilInput I;
        I.Seq=S.Tick+1; I.Aim=UE_PI; I.Buttons=Buttons; I.LockId=S.Bodies[1].Id;
        S.Input(S.LocalId,I);
        Step(S);
    };
    const auto NoRewards=[&S]()
    {
        const auto& P=S.Bodies[0];
        return S.NightId.IsEmpty() && S.RewardNow==0 && S.RewardNext==0 &&
            !P.Experience && !P.Tesserae && !P.BaseLoot && !P.Banked && P.Purse.IsNone() &&
            P.Drops.IsEmpty() && P.Offers.IsEmpty() && P.Boons.IsEmpty() && S.OathOffers.IsEmpty() &&
            !S.Events.ContainsByPredicate([](const FVigilEvent& E)
            {
                return E.Type==TEXT("loot") || E.Type==TEXT("boon") || E.Type==TEXT("watchClear") ||
                    E.Type==TEXT("oath") || E.Type==TEXT("ringOut");
            });
    };

    Reset(TEXT("martim"),true);
    if (Begin(S,TEXT("practice_post")) || Begin(S,TEXT("guard_post")) || Begin(S,TEXT("echo")) || S.Defence || !S.Practice.IsNone() ||
        S.NightId.IsEmpty() || S.Phase!=TEXT("waiting")) return Fail(TEXT("online practice refused without mutation"));
    Reset();
    S.AddHero(FVigilBuild(),TEXT("Guest"));
    if (Begin(S,TEXT("chain_warden")) || Begin(S,TEXT("practice_post")) || Begin(S,TEXT("guard_post")))
        return Fail(TEXT("one local fighter only"));
    Reset();
    if (Begin(S,TEXT("drowned_oarsman")) || Begin(S,NAME_None)) return Fail(TEXT("reject unknown training targets"));
    S.Start();
    if (Begin(S,TEXT("practice_post")) || Begin(S,TEXT("guard_post"))) return Fail(TEXT("cannot convert a real night"));
    Step(S);
    if (S.Tick || S.RewardNow<=0 || !S.Practice.IsNone()) return Fail(TEXT("a night advances only through its normal loop"));

    for (const TCHAR* Hero : {TEXT("martim"),TEXT("toxotes"),TEXT("kandelaptes"),TEXT("varangian"),
        TEXT("spatharios"),TEXT("melodos"),TEXT("alchemist")})
    {
        Reset(Hero);
        if (!Begin(S,TEXT("practice_post")) || S.Bodies.Num()!=2 || S.Boss || S.Phase!=TEXT("wave") ||
            S.Bodies[0].Fervour!=S.Bodies[0].MaxFervour || Begin(S,TEXT("echo"))) return Fail(TEXT("post setup"));
        S.Paused=true;
        Step(S);
        if (S.Tick!=0) return Fail(TEXT("pause holds training clocks"));
        S.Paused=false;
        Press(VigilButton::Light);
        Advance(89);
        const auto& B=S.Bodies[1];
        const auto* Direct=S.Events.FindByPredicate([](const FVigilEvent& E){ return E.Type==TEXT("hit"); });
        if (!Direct || Direct->Target!=B.Id || Direct->Damage<=0 || Direct->Material!=TEXT("wood") ||
            S.PracticeStart!=Direct->Tick || S.PracticeHits<1 || S.PracticeDamage<Direct->Damage ||
            B.X!=0 || B.Z!=PostZ || B.Hp!=B.MaxHp || !B.Live() || B.IsHero() || !NoRewards())
            return Fail(TEXT("all seven kits can land a real strike on a fixed post"));
    }

    Reset();
    Begin(S,TEXT("practice_post"));
    Press(VigilButton::Light);
    Advance(75);
    if (S.PracticeHits!=1 || S.PracticeDamage!=18 || S.PracticeLast!=18 ||
        S.PracticeStart!=S.PracticeEnd) return Fail(TEXT("single contact counted only once across frames"));
    auto& P=S.Bodies[0];
    P.Fervour=1; P.Hp=35; P.Flasks=0;
    Advance(QuietTicks-1-S.Tick);
    if (P.Fervour!=1 || P.Hp!=35 || P.Flasks) return Fail(TEXT("no early practice refill"));
    Step(S);
    if (P.Fervour!=P.MaxFervour || P.Hp!=35) return Fail(TEXT("periodic full fervour"));
    Advance(S.PracticeEnd+QuietTicks-1-S.Tick);
    if (P.Flasks!=0 || P.Hp!=35) return Fail(TEXT("refill waits for five full seconds after damage"));
    Step(S);
    if (P.Flasks!=3 || P.Hp!=P.MaxHp || S.PracticeDamage!=18) return Fail(TEXT("idle restores resources and preserves the readout"));
    const int32 Previous=S.PracticeEnd;
    S.Events.Reset();
    Press(VigilButton::Light);
    Advance(70);
    if (S.PracticeHits!=1 || S.PracticeDamage!=S.PracticeLast || S.PracticeStart<=Previous)
        return Fail(TEXT("first hit after idle starts the next attempt"));
    auto& B=S.Bodies[1];
    VigilCombat::KnockDown(S,B);
    Press(VigilButton::HeavyHold);
    Press(0);
    Advance(84);
    if (!S.Events.ContainsByPredicate([](const FVigilEvent& E){return E.Weight==TEXT("execution") && !E.Killed;}) ||
        B.Action!=TEXT("idle") || !B.Live() || B.Stagger>0 || B.X!=0 || B.Z!=PostZ || S.PracticeHits!=2)
        return Fail(TEXT("post stays planted and recovers after an execution"));
    Advance(3601);
    if (S.Phase!=TEXT("wave") || S.Bodies.Num()!=2 || S.EnemiesLeft!=1 || S.Defence || S.DefenceTick || !S.DefenceResult.IsNone() ||
        S.Bodies[1].Action!=TEXT("idle") || !S.Warnings.IsEmpty() || !NoRewards())
        return Fail(TEXT("post never fights back, spawns a wave or grants loot"));

    Reset(TEXT("toxotes"));
    Begin(S,TEXT("practice_post"));
    Press(VigilButton::SkillE);
    auto& Marked=S.Bodies[1];
    if (Marked.Combat.Marked<=S.Tick) return Fail(TEXT("post accepts a mark"));
    VigilCombat::Apply(S,Marked,TEXT("burning"),S.LocalId);
    Advance(120);
    if (S.PracticeHits!=2 || S.PracticeDamage!=16 || S.PracticeLast!=8 ||
        S.PracticeEnd-S.PracticeStart!=60 || !NoRewards()) return Fail(TEXT("marked damage over time"));

    const auto Drill=[&](FName Hero=TEXT("martim"))
    {
        Reset(Hero);
        return Begin(S,TEXT("guard_post")) && S.Defence && S.Practice==TEXT("practice_post") &&
            S.Bodies.Num()==2 && S.Bodies[1].Kind==S.Practice && !S.Boss && !S.Sounding && !S.Bellfounder && !S.Hour && !S.Keeper &&
            !S.DefenceTick && S.DefenceResult.IsNone() && !S.PracticeHits && NoRewards();
    };
    const auto PostEvents=[&S](FName Type,FName Move=NAME_None)
    {
        int32 Count=0;
        for (const auto& E:S.Events)
            if (E.By==S.Bodies[1].Id && E.Type==Type && (Move.IsNone() || E.Move==Move)) ++Count;
        return Count;
    };
    if (!Drill() || Begin(S,TEXT("practice_post"))) return Fail(TEXT("defence selection stays local and explicit"));
    {
        const auto& Student=S.Bodies[0];
        const auto& Arm=S.Bodies[1];
        Advance(59);
        if (!S.Warnings.IsEmpty() || Arm.Action!=TEXT("idle")) return Fail(TEXT("first second is quiet"));
        Step(S);
        if (S.Warnings.Num()!=1 || PostEvents(TEXT("telegraph"),TEXT("post_sweep"))!=1)
            return Fail(TEXT("exactly one sweep warning"));
        const auto Ivory=S.Warnings[0];
        if (Ivory.Red || Ivory.Shape!=TEXT("arc") || Ivory.Move!=Arm.Action || Ivory.Tick!=60 || Ivory.AimLockTick!=60 ||
            Ivory.Lands!=132 || Ivory.X!=Arm.X || Ivory.Z!=PostZ || Ivory.Yaw!=0 || Ivory.Radius!=2.55f || Ivory.Angle!=110 ||
            Ivory.By!=Arm.Id || Arm.Target!=Student.Id || Arm.Windup!=72 || Arm.Active!=9 || Arm.Recovery!=84 ||
            S.Events.Last().Id!=Ivory.Id || S.Events.Last().Target!=Student.Id)
            return Fail(TEXT("ivory tell matches the hinge, target and strike clock"));
        S.Paused=true;
        Advance(30);
        if (S.Tick!=60 || S.Warnings.Num()!=1 || S.Warnings[0].Lands!=132) return Fail(TEXT("pause holds a live tell"));
        S.Paused=false;
        Press(VigilButton::Guard);
        Advance(71);
        if (!S.Warnings.IsEmpty() || PostEvents(TEXT("swing"),Ivory.Move)!=1 || S.DefenceTick)
            return Fail(TEXT("release starts at the edge of the sweep"));
        Advance(3);
        if (S.DefenceTick!=135 || S.DefenceResult!=TEXT("guarded") || Student.Action!=TEXT("guard_hit") ||
            Student.Hp!=Student.MaxHp-2 || Student.Stamina>=Student.MaxStamina || S.Events.Last().Material!=TEXT("bronze") ||
            S.PracticeHits || S.PracticeDamage) return Fail(TEXT("held guard spends stamina and chips health"));
        Advance(59);
        if (Student.Hp==Student.MaxHp || PostEvents(TEXT("hit"))!=1) return Fail(TEXT("one contact survives hitstop"));
        Step(S);
        if (Student.Hp!=Student.MaxHp) return Fail(TEXT("drill restores health after one second"));
        Press(0);
        Advance(Arm.ActionTick+Arm.Duration()-S.Tick);
        if (S.Warnings.Num()!=1 || PostEvents(TEXT("telegraph"),TEXT("post_overhead"))!=1)
            return Fail(TEXT("overhead follows the actual sweep recovery"));
        const auto Red=S.Warnings[0];
        if (!Red.Red || Red.Shape!=TEXT("line") || Red.Move!=Arm.Action || Red.Length!=2.55f || Red.Width!=.68f ||
            Red.Lands!=S.Tick+84 || Arm.Active!=1 || Arm.Recovery!=96) return Fail(TEXT("red overhead geometry"));
        Advance(82);
        Press(VigilButton::Guard);
        Step(S);
        if (S.DefenceTick!=Red.Lands || S.DefenceResult!=TEXT("hit") || Student.Hp!=Student.MaxHp-15 ||
            PostEvents(TEXT("hit"),Red.Move)!=1 || S.Events.Last().Weight!=TEXT("heavy") ||
            !S.Warnings.IsEmpty() || !NoRewards()) return Fail(TEXT("a fresh guard cannot stop the red overhead"));
    }

    for (const TCHAR* Hero : {TEXT("martim"),TEXT("toxotes"),TEXT("kandelaptes"),TEXT("varangian"),
        TEXT("spatharios"),TEXT("melodos"),TEXT("alchemist")})
    {
        if (!Drill(Hero)) return Fail(TEXT("retry clears previous feedback"));
        Advance(127);
        Press(VigilButton::Guard); // first tick of the default eight-tick perfect window
        Advance(7);
        const auto& Student=S.Bodies[0];
        const bool Aim=Student.Kind==TEXT("toxotes") || Student.Kind==TEXT("alchemist");
        if (S.DefenceTick!=135 || PostEvents(TEXT("hit"))!=1 || S.PracticeHits ||
            (Aim ? S.DefenceResult!=TEXT("hit") || Student.Hp!=Student.MaxHp-9 :
                S.DefenceResult!=TEXT("perfect") || Student.Hp!=Student.MaxHp || S.Bodies[1].Stagger!=35) ||
            (Student.Kind==TEXT("spatharios") && Student.Combat.RiposteUntil!=S.Tick+180) ||
            (Student.Kind==TEXT("kandelaptes") && S.Shots.Num()!=5))
            return Fail(TEXT("each kit keeps its real aim, perfect guard and passive rules"));
    }

    if (!Drill()) return Fail(TEXT("guard break drill"));
    Advance(126);
    Press(VigilButton::Guard); // one tick too early for a perfect guard
    Advance(7);
    S.Bodies[0].Stamina=1;
    Step(S);
    if (S.DefenceResult!=TEXT("hit") || PostEvents(TEXT("guardBreak"))!=1 || S.Bodies[0].Action!=TEXT("guard_break"))
        return Fail(TEXT("an exhausted guard breaks at the actual timing boundary"));
    if (!Drill()) return Fail(TEXT("facing drill"));
    Advance(132);
    FVigilInput Away;
    Away.Seq=S.Tick+1; Away.Aim=0; Away.Buttons=VigilButton::Guard;
    S.Input(S.LocalId,Away);
    Advance(3);
    if (S.DefenceResult!=TEXT("hit") || S.Bodies[0].Hp!=S.Bodies[0].MaxHp-9)
        return Fail(TEXT("a well-timed guard facing away is open"));

    if (!Drill(TEXT("toxotes"))) return Fail(TEXT("archer drill"));
    Advance(131);
    Press(VigilButton::Dodge);
    Advance(9);
    if (S.DefenceResult!=TEXT("dodge") || !S.Bodies[0].Combat.bNextCrit || PostEvents(TEXT("hit")) ||
        S.Bodies[0].Stamina>=S.Bodies[0].MaxStamina) return Fail(TEXT("rolling through ivory primes the archer's shot once"));
    S.Events.Reset();
    Advance(225-S.Tick);
    if (S.DefenceResult!=TEXT("dodge") || S.Warnings.Num()!=1 || !S.Warnings[0].Red)
        return Fail(TEXT("feedback outlives the presentation event batch"));
    Advance(83);
    Press(VigilButton::Dodge);
    if (S.DefenceTick!=309 || S.DefenceResult!=TEXT("dodge") || PostEvents(TEXT("hit")) ||
        S.Bodies[0].Hp!=S.Bodies[0].MaxHp) return Fail(TEXT("a dodge on release avoids red damage"));

    if (!Drill()) return Fail(TEXT("movement drill"));
    S.Bodies[0].Z=PostZ+3;
    Advance(120);
    if (!S.Warnings.IsEmpty() || PostEvents(TEXT("telegraph"))) return Fail(TEXT("leave the post to rest"));
    S.Bodies[0].X=1.7f; S.Bodies[0].Z=PostZ;
    Step(S);
    S.Bodies[0].X=-1.7f;
    Advance(80);
    if (S.DefenceResult!=TEXT("clear") || !FMath::IsNearlyEqual(S.Bodies[1].Yaw,UE_HALF_PI) || PostEvents(TEXT("hit")))
        return Fail(TEXT("the planted swing cannot turn behind itself"));
    Advance(85);
    if (S.Warnings.Num()!=1 || !S.Warnings[0].Red || !FMath::IsNearlyEqual(S.Warnings[0].Yaw,-UE_HALF_PI))
        return Fail(TEXT("the next tell reacquires the player"));
    S.Bodies[0].Z=PostZ+.78f; // just outside .34 m half-width plus .43 m body radius
    Advance(84);
    if (S.DefenceTick!=S.Tick || S.DefenceResult!=TEXT("clear") || PostEvents(TEXT("hit")))
        return Fail(TEXT("stepping clear of the locked red lane works without invulnerability"));

    for (float Side : {-1.f,1.f})
    {
        if (!Drill()) return Fail(TEXT("sweep direction drill"));
        Advance(60);
        S.Bodies[0].X=Side*1.3f; S.Bodies[0].Z=PostZ+1.3f;
        Advance(80);
        if (S.DefenceTick!=(Side<0 ? 132 : 139) || PostEvents(TEXT("hit"))!=1)
            return Fail(TEXT("the arm crosses the right shoulder before the left"));
    }
    if (!Drill()) return Fail(TEXT("cover drill"));
    Advance(60);
    auto& Cover=S.Fields.AddDefaulted_GetRef();
    Cover.Kind=TEXT("column"); Cover.Z=PostZ+.85f; Cover.R=.3f; Cover.Until=180;
    Advance(80);
    if (S.DefenceResult!=TEXT("clear") || PostEvents(TEXT("hit"))) return Fail(TEXT("an intervening column stops the arm"));

    if (!Drill()) return Fail(TEXT("interruption drill"));
    Advance(80);
    Press(VigilButton::Light);
    Advance(15);
    if (S.PracticeHits!=1 || S.PracticeDamage!=18 || S.Warnings.Num()!=1 || S.Warnings[0].Lands<=132 ||
        S.Warnings[0].Lands!=S.Bodies[1].ActionTick+S.Bodies[1].Windup)
        return Fail(TEXT("a real thrust shifts the tell and arm by the same hitstop"));
    VigilCombat::KnockDown(S,S.Bodies[1],48);
    if (!S.Warnings.IsEmpty() || PostEvents(TEXT("telegraphEnd"))!=1) return Fail(TEXT("stagger cancels the tell"));
    Advance(48);
    if (PostEvents(TEXT("swing")) || S.DefenceTick || S.Warnings.Num()!=1 || S.Warnings[0].Red)
        return Fail(TEXT("an interrupted arm retries the unreleased stroke"));

    if (!Drill()) return Fail(TEXT("endurance drill"));
    S.Freeze=0;
    S.Difficulty=TEXT("eclipse");
    S.State=TEXT("burning");
    Advance(59+20*(165+181));
    if (PostEvents(TEXT("swing"),TEXT("post_sweep"))!=20 || PostEvents(TEXT("swing"),TEXT("post_overhead"))!=20 ||
        PostEvents(TEXT("hit"))!=40 || !S.Bodies[0].Live() || S.Bodies[0].Downs || S.Bodies[0].X!=0 ||
        S.Bodies[0].Z!=PostZ+1.7f || S.Bodies[1].Z!=PostZ || S.PracticeHits || !NoRewards())
        return Fail(TEXT("forty alternating contacts without drift, defeat, score or a payout"));

    for (const TCHAR* Kind : {TEXT("chain_warden"),TEXT("bellfounder"),TEXT("porphyry_empress"),
        TEXT("sounder"),TEXT("quadriga"),TEXT("horologist"),TEXT("keeper"),TEXT("echo")})
    {
        Reset(TEXT("spatharios"));
        S.Bellfounder=FName(Kind)==TEXT("chain_warden"); // explicit practice selection wins
        S.Sounding=FName(Kind)==TEXT("porphyry_empress");
        S.Hour=FName(Kind)==TEXT("quadriga");
        S.Keeper=FName(Kind)==TEXT("echo");
        if (!Begin(S,Kind) || S.Defence || S.Watch!=BossWatch(Kind) || S.Phase!=TEXT("breath") ||
            !S.Boss || S.Until-S.Tick!=180 || !NoRewards()) return Fail(TEXT("boss-only watch count-in"));
        Advance(180);
        if (S.Bodies.Num()!=2 || S.Bodies[1].Kind!=S.Practice || S.Phase!=TEXT("wave") ||
            (S.Practice==TEXT("echo") && S.Bodies[1].EchoOf!=S.Bodies[0].Kind) ||
            S.Choose(S.LocalId,TEXT("ring")) || !NoRewards()) return Fail(TEXT("normal boss spawn and no banking"));
        if (S.Practice==TEXT("bellfounder") && (!S.Bellfounder || !S.Bodies[1].IsBoss() ||
            S.Bodies[0].Z!=5 || S.Bodies[1].Z!=-5)) return Fail(TEXT("Bellfounder rehearsal begins ten metres apart"));
        if (S.Practice==TEXT("horologist") && (!S.Hour || S.Watch!=9 || !S.Bodies[1].IsBoss() ||
            S.Bodies[0].Z!=5 || S.Bodies[1].Z!=-5)) return Fail(TEXT("Horologist rehearsal begins ten metres apart"));
        if (S.Practice==TEXT("keeper") && (!S.Keeper || S.Watch!=12 || !S.Bodies[1].IsBoss() ||
            S.Bodies[0].Z!=4 || S.Bodies[1].Z!=-5)) return Fail(TEXT("Keeper rehearsal begins beside the west pendant"));
        if (S.Practice==TEXT("sounder") && (!S.Sounding || S.Watch!=6 || !S.Bodies[1].IsBoss() ||
            S.Bodies[0].Z!=5 || S.Bodies[1].Z!=-5)) return Fail(TEXT("Sounder rehearsal begins ten metres apart"));
        S.Bodies[1].Hp=0;
        Step(S);
        if (S.Result!=TEXT("won") || S.Phase!=TEXT("over") || !NoRewards()) return Fail(TEXT("boss death ends rehearsal without a payout"));
        const int32 FinalTick=S.Tick;
        Step(S);
        if (S.Tick!=FinalTick) return Fail(TEXT("completed trial is terminal"));
    }

    Reset();
    Begin(S,TEXT("chain_warden"));
    Advance(180);
    auto& Fighter=S.Bodies[0];
    const auto Defeat=[&S,&Fighter]()
    {
        VigilCombat::Hit(S,S.Bodies[1],Fighter,TEXT("smash"),1000,0,0,true);
    };
    Defeat();
    Advance(107);
    if (!Fighter.DownUntil || S.Phase==TEXT("over")) return Fail(TEXT("second wind delay"));
    Step(S);
    if (!Fighter.Live() || Fighter.SecondWind) return Fail(TEXT("one ordinary solo second wind"));
    Advance(85);
    Defeat();
    Step(S);
    if (S.Result!=TEXT("fell") || S.Phase!=TEXT("over") || !NoRewards()) return Fail(TEXT("rehearsal loss is final and unpaid"));
    return true;
}
} // namespace VigilPractice
