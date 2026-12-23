#include "VigilOrigin.h"
#include "VigilCombat.h"
#include "VigilSim.h"
#include "VigilSkills.h"

namespace VigilOrigin
{
    // The first three materials already had working chords. Exercise
    // their original triggers against the narrower and wider rules used
    // by the extended campaign, including a surviving Warden execution.
    static bool CheckEffects(FString& Error)
    {
        using namespace VigilCombat;
        using namespace VigilCombat::Detail;
        FVigilSim S;
        const auto Fail=[&Error](const TCHAR* Why){Error=FString(TEXT("Original reactions. "))+Why;return false;};
        const auto Open=[&S](FName Kind=TEXT("martim")) -> FVigilBody&
        {
            S.Reset(7,TEXT("gilded"),TEXT("dusk"));
            S.Original=true; S.Phase=TEXT("wave");
            FVigilBuild Build; Build.Hero=Kind; Build.CritChance=0;
            auto& P=S.AddHero(Build,TEXT("First"));
            P.Z=P.PrevZ=P.Yaw=0;
            return P;
        };
        const auto Target=[&S](float X,float Z) -> FVigilBody&
        {
            auto& B=S.Spawn(TEXT("drowned_oarsman"),X,Z);
            B.Act(S.Tick,TEXT("idle"),6000);
            B.Hp=B.MaxHp=B.MaxStagger=1000;
            return B;
        };
        const TArray<FName> Gold={TEXT("gold_answer"),TEXT("last_leaf"),TEXT("gilders_hand")};
        // The first foe makes the same steering choice regardless of which
        // way its neighbour will be pushed later on this tick.
        float FirstX=0;
        for (int32 Direction : {-1,1})
        {
            Open();
            auto& First=Target(0,8);
            First.Act(0,TEXT("locomotion")); First.Enemy.Ready=6000; First.Yaw=UE_PI;
            auto& Later=Target(1.1f,8); Later.Combat.PushX=6.f*Direction;
            S.Step();
            if (Direction>0 && First.X!=FirstX) return Fail(TEXT("Enemy reacted to a later push"));
            if (First.Z>=8 || FMath::Abs(Later.X-1.1f-.1f*Direction)>.00001f)
                return Fail(TEXT("Missing steering or enemy knockback"));
            FirstX=First.X;
        }
        {
            auto& Bow=Open(TEXT("toxotes"));
            auto& Friend=S.AddHero(FVigilBuild(),TEXT("Second"));
            auto& Reserved=Target(0,2); auto& Next=Target(0,4);
            Reserved.Act(0,TEXT("executed"),8); Reserved.Combat.ExecutionOwner=Friend.Id;
            Bow.Charge=1;
            EmitShot(S,Bow,Weapon(Bow.Kind).Heavy,0,Next.Id,0,0);
            for (int32 I=0;I<6;++I) Shots(S);
            if (Reserved.Hp!=1000 || Next.Hp!=934 || Bow.Fervour!=2)
                return Fail(TEXT("Glass arrow crossing a reserved target"));
        }
        {
            auto& Mage=Open(TEXT("kandelaptes"));
            auto& Victim=Target(0,8);
            S.Tick=6; Mage.Act(0,TEXT("execute"),7,1,20); Mage.Combat.Target=Victim.Id;
            Victim.Act(0,TEXT("executed"),8); Victim.Combat.ExecutionOwner=Mage.Id;
            Zone(S,Mage,TEXT("oil"),0,8,3,360);
            FireAt(S,0,8,0);
            if (Victim.Hp!=1000 || Victim.Combat.Burning!=246 || Victim.Combat.ExecutionOwner!=Mage.Id)
                return Fail(TEXT("Own oil did not preserve execution priority"));
            S.Tick=7; Attack(S,Mage);
            if (Victim.Hp!=846 || Victim.Action!=TEXT("executed") || Victim.Combat.ExecutionOwner)
                return Fail(TEXT("The reserved execution did not land once"));
        }
        // Measured from first-edition input frames with an initial 3 m/s
        // strafe, then a locked cast against an oarsman sliding 6 m/s.
        for (const bool Bow : {false,true})
        {
            const FName Kind=Bow ? TEXT("toxotes") : TEXT("kandelaptes");
            auto& P=Open(Kind);
            Target(0,1.3f);
            P.Vx=3;
            FVigilInput I; I.Seq=1; I.Aim=0; I.Buttons=VigilButton::Light|VigilButton::Guard;
            S.Input(P.Id,I); S.Step();
            if (P.Action!=(Bow ? TEXT("shove") : TEXT("staff_sweep")) || FMath::Abs(P.X-.04f)>.00001f)
                return Fail(TEXT("Missing momentum at the opening of a close attack"));
            ++I.Seq; I.Buttons=0;
            S.Input(P.Id,I); S.Step();
            if (FMath::Abs(P.X-.04f)>.00001f) return Fail(TEXT("Momentum applied twice"));
            auto& Caster=Open(Kind);
            auto& Enemy=Target(0,8);
            Caster.Fervour=100; Enemy.Combat.PushX=6;
            I.Seq=1; I.Buttons=Bow ? VigilButton::SkillR : VigilButton::SkillQ; I.LockId=Enemy.Id;
            S.Input(Caster.Id,I); S.Step();
            if (Caster.Action!=(Bow ? TEXT("rain") : TEXT("spill_oil")) || Caster.Combat.TX ||
                Caster.Combat.TZ!=8 || FMath::Abs(Enemy.X-.1f)>.00001f)
                return Fail(TEXT("The cast followed knockback instead of locking the original position"));
        }
        {
            auto& P=Open();
            P.Boons={TEXT("lit_edge"),TEXT("ember_step"),TEXT("kindling")};
            auto& First=Target(0,8);
            auto& Second=Target(0,10);
            auto& Third=Target(0,12);
            First.Hp=Second.Hp=20; Third.Hp=100;
            Apply(S,First,TEXT("burning"),P.Id); Apply(S,Second,TEXT("burning"),P.Id);
            Hurt(S,First,30,&P);
            if (First.Hp || Second.Hp || Third.Hp!=75) return Fail(TEXT("Bonfire did not travel to the third foe"));
        }
        for (bool Burning : {false,true})
        {
            auto& P=Open();
            P.Boons=Gold; P.Hp=40;
            if (Burning) S.State=TEXT("burning");
            auto& B=Target(0,8);
            for (int32 I=0;I<2;++I)
            {
                Apply(S,B,TEXT("gilded"),P.Id);
                Hit(S,P,B,TEXT("harvest"),25,0,0);
            }
            if (P.Hp!=(Burning ? 52 : 56)) return Fail(TEXT("Repeated Golden Hour or Burning heal"));
        }
        {
            auto& P=Open();
            P.Build.Stagger=1.25f;
            P.Boons={TEXT("aftersound"),TEXT("deep_voice"),TEXT("toll")};
            auto& Side=Target(2.6f,0); Side.MaxStagger=22;
            auto& Near=Target(0,5);
            auto& Far=Target(0,7);
            P.Act(0,TEXT("heavy"),0,7,28); P.Charge=1;
            Attack(S,P);
            if (Side.Hp!=985 || Side.Action!=TEXT("staggered") || Side.Combat.Rung!=300 ||
                Near.Combat.Rung!=300 || Far.Combat.Rung) return Fail(TEXT("AfterSound or Every Bell radius"));
        }
        {
            auto& P=Open(TEXT("toxotes")); P.Boons=Gold;
            auto& B=Target(0,8);
            P.Act(0,TEXT("dodge"),30); P.Conditions=VigilCondition::Invulnerable;
            Hit(S,B,P,TEXT("arrow"),13,0,UE_PI);
            if (!P.Combat.bNextCrit || B.Combat.Gilded) return Fail(TEXT("Gold Answer fired on a dodge"));
        }
        {
            auto& P=Open(); P.Boons=Gold; P.Build.Talents.Add(TEXT("living_gate"));
            auto& B=Target(0,8);
            for (int32 T : {1,30})
            {
                S.Tick=T; P.Act(T,TEXT("guard")); P.Combat.GuardStart=T;
                Hit(S,B,P,TEXT("lunge"),15,0,UE_PI);
            }
            if (B.Combat.Gilded!=390 || P.Combat.Gate!=210) return Fail(TEXT("Guard did not renew gold and gate"));
        }
        {
            auto& P=Open(); P.Build.Talents.Add(TEXT("exposed"));
            auto& B=S.Spawn(TEXT("chain_warden"),0,2);
            B.Act(0,TEXT("executed"),8); B.Combat.ExecutionOwner=P.Id;
            P.Act(0,TEXT("execute"),7,1,20); P.Combat.Target=B.Id;
            S.Tick=7; Attack(S,P);
            if (B.MaxHp-B.Hp!=115 || B.Action!=TEXT("executed") || B.Duration()!=20)
                return Fail(TEXT("Extra Warden execution damage or recovery"));
        }
        {
            auto& P=Open(TEXT("kandelaptes"));
            auto& B=Target(0,8);
            Apply(S,B,TEXT("soaked")); Apply(S,B,TEXT("burning"),P.Id); Apply(S,B,TEXT("burning"),P.Id);
            if (B.Combat.Soaked || B.Combat.Burning!=240 || B.Stagger!=20) return Fail(TEXT("Steam and second ignition"));
            Zone(S,P,TEXT("oil"),0,8,3,360); Zone(S,P,TEXT("oil"),0,8,3,360);
            for (auto& F:S.Fields) F.Lit=1;
            S.Tick=60; const float Before=B.Hp; Fields(S);
            if (Before-B.Hp!=32) return Fail(TEXT("Overlapping pools should both deal damage"));
        }
        {
            auto& P=Open(); P.Z=P.PrevZ=5;
            S.State=TEXT("drowned"); S.Phase=TEXT("breath"); S.Until=180; S.Step();
            if (P.Combat.Soaked!=361 || S.Next!=2) return Fail(TEXT("Tide on the count-in"));
            S.State=TEXT("burning"); S.HazardTicks=1100; Calm(S);
            if (S.HazardTicks!=1410) return Fail(TEXT("Cancelled river clock"));
        }
        return true;
    }

    static void DefeatWave(FVigilSim& S)
    {
        for (auto& B:S.Bodies)
        {
            if (B.IsHero() || !B.Live()) continue;
            B.Act(S.Tick,TEXT("idle"));
            VigilCombat::Detail::Hurt(S,B,99999,S.Find(S.LocalId));
        }
    }

    static bool CheckPier(FString& Error)
    {
        // Shield Rush at the outer pier. Captured Body.place coordinates
        // after the first step and repeated pressure in the same direction.
        FVigilSim S;
        S.Reset(117,TEXT("gilded"),TEXT("lamplight"));
        FVigilBuild Build; Build.Hero=TEXT("martim");
        auto& P=S.AddHero(Build,TEXT("First"));
        for (bool First : {true,false})
        for (float SX : {-1.f,1.f}) for (float SZ : {-1.f,1.f})
        {
            S.Original=First;
            const float DX=SX*.208735332f,DZ=SZ*.01985405f;
            P.X=SX*12.9949074f; P.Z=SZ*14.5299702f;
            for (int32 I=0;I<31;++I)
            {
                const float X=P.X,Z=P.Z;
                S.Move(P,DX,DZ);
                if (FMath::Square(P.X-X)+FMath::Square(P.Z-Z)>.22f*.22f ||
                    (!I && (FMath::Abs(P.X-SX*12.9314098f)>1.e-5f || FMath::Abs(P.Z-SZ*14.5244943f)>1.e-5f)))
                {
                    Error=TEXT("Original pier. Rush escaped its contact at a curved end");
                    return false;
                }
            }
            if (FMath::Abs(P.X-SX*12.9257716f)>1.e-5f || FMath::Abs(P.Z-SZ*14.5235447f)>1.e-5f)
            {
                Error=TEXT("Original pier. Sustained contact drifted");
                return false;
            }
        }
        // Raised columns take priority over the shared slide until expiry.
        auto& V=S.Fields.AddDefaulted_GetRef();
        V.Kind=TEXT("column"); V.X=-12.4f; V.Z=-13.8f; V.R=.55f; V.Until=S.Tick+1;
        P.X=-12.9949074f; P.Z=-14.5299702f;
        float X=P.X-.208735332f,Z=P.Z-.01985405f;
        S.Place(X,Z,P.Radius);
        S.Move(P,-.208735332f,-.01985405f);
        if (P.X!=X || P.Z!=Z)
        {
            Error=TEXT("Shared pier. A temporary column was bypassed");
            return false;
        }
        ++S.Tick;
        P.X=-12.9949074f; P.Z=-14.5299702f;
        S.Move(P,-.208735332f,-.01985405f);
        if (FMath::Abs(P.X+12.9314098f)>1.e-5f || FMath::Abs(P.Z+14.5244943f)>1.e-5f)
        {
            Error=TEXT("Shared pier. An expired column still blocked the slide");
            return false;
        }
        return true;
    }

    bool Check(FString& Error)
    {
        auto Fail=[&Error](const TCHAR* Reason){Error=FString(TEXT("Original night. "))+Reason;return false;};
        // First-edition seed 117. Remove each batch on the first tick after
        // it arrives so the director, receipts and draws can be compared
        // independently of bot choices or time spent moving around pillars.
        FVigilSim S;
        S.Reset(117,TEXT("gilded"),TEXT("lamplight"));
        if (S.Original) return Fail(TEXT("Reset enabled the opt-in route"));
        S.Original=S.Bellfounder=S.Sounding=S.Hour=S.Keeper=true;
        FVigilBuild Build;
        S.AddHero(Build,TEXT("Martim"));
        S.Start();
        if (S.Bellfounder || S.Sounding || S.Hour || S.Keeper) return Fail(TEXT("An alternate boss is still selected"));
        int32 Wardens=0;
        const int32 ExpectedXP[]={240,670,1230,1900,2680,3350,4430,5630,6490};
        const int32 ExpectedTake[]={139,477,1138,1763,2835,4738,5974,8183,11992};
        const FName ExpectedDrops[]={TEXT("charm0"),TEXT("weapon0"),TEXT("head2"),TEXT("body1"),
            TEXT("hands1"),TEXT("feet3"),TEXT("charm2"),TEXT("weapon2"),TEXT("head3")};
        const FName ExpectedTerms[]={TEXT("full_benches"),TEXT("heavy_hands"),TEXT("dry_throat"),
            TEXT("second_breath"),TEXT("oil_on_water"),TEXT("two_captains"),TEXT("keep_vigil"),TEXT("keep_vigil")};
        for (int32 I=0;I<9;++I)
        {
            if (S.Watch!=I+1 || S.Phase!=TEXT("breath")) return Fail(TEXT("Watch did not open on its count-in"));
            for (int32 N=0;N<900 && S.Fighting();++N)
            {
                if (S.Phase==TEXT("wave"))
                {
                    int32 Alive=0;
                    for (const auto& B:S.Bodies) if (!B.IsHero() && B.Live())
                    {
                        ++Alive;
                        if (B.IsBoss())
                        {
                            ++Wardens;
                            if (B.Kind!=TEXT("chain_warden") || B.MaxHp!=2210 || S.Watch!=Wardens*3 ||
                                S.Wave!=2 || S.EnemiesLeft!=1) return Fail(TEXT("Wrong Warden, health or Watch"));
                        }
                        else if (B.Kind!=TEXT("drowned_oarsman") && B.Kind!=TEXT("gilt_hound") &&
                                 B.Kind!=TEXT("cinder_archer") && B.Kind!=TEXT("bronze_sentinel"))
                            return Fail(TEXT("Extended enemy entered the original route"));
                    }
                    if (Alive<1 || Alive>18) return Fail(TEXT("Live wave cap or queue"));
                    DefeatWave(S);
                }
                S.Step();
                S.Events.Reset();
            }
            const auto* P=S.Local();
            if (!P || P->Experience!=ExpectedXP[I] || P->Tesserae!=ExpectedTake[I] ||
                P->Drops.Num()!=I+1 || P->Drops[I]!=ExpectedDrops[I]) return Fail(TEXT("XP, tesserae or drop diverged"));
            if (I==8) break;
            if (S.Phase!=TEXT("boon") || S.Until!=S.Tick+1200 || P->Offers.Num()!=FMath::Min(3,9-I))
                return Fail(TEXT("Boon count or timer"));
            if (!S.Choose(P->Id,TEXT("boon"),P->Offers[(P->Id+S.Watch)%P->Offers.Num()]))
                return Fail(TEXT("Boon pick"));
            S.Step();
            if (S.Phase!=TEXT("choice") || S.Until!=S.Tick+2100 ||
                S.OathOffers.Num()!=FMath::Clamp(6-I,1,3)) return Fail(TEXT("Oath count or timer"));
            const FName Choice=S.OathOffers[(P->Id+S.Watch)%S.OathOffers.Num()];
            if (Choice!=ExpectedTerms[I] || !S.Choose(P->Id,TEXT("oath"),Choice)) return Fail(TEXT("Oath pick"));
            if (!I && Forecast(S,P->BaseLoot,Choice)!=182) return Fail(TEXT("Projected carried loot"));
            S.Step();
        }
        if (S.Result!=TEXT("dawn") || S.Tick!=4374 || S.Next!=406 || Wardens!=3 ||
            S.Local()->Banked!=11992 || S.Local()->Boons.Num()!=8 || S.Oaths.Num()!=8 ||
            uint32(S.Roll()*4294967296.)!=2943189193u)
            return Fail(TEXT("Warden IX did not end the first route on its original draw"));

        S.Reset(41,TEXT("drowned"),TEXT("midnight"),true);
        S.Original=true;
        S.AddHero(Build,TEXT("One"));
        S.Start();
        S.Tick=179; S.Step(); S.Step();
        if (S.Next!=9 || S.EnemiesLeft!=7) return Fail(TEXT("A visible tide consumed a gameplay ID"));
        for (int32 I=0;I<3;++I) S.AddHero(Build,TEXT("Late"));
        if (S.WatchParty()!=4 || S.EnemiesLeft!=17 || S.Bodies[1].MaxHp!=93)
            return Fail(TEXT("Late-join scale or four-player half-point health"));
        for (auto& B:S.Bodies) if (!B.IsHero() && (B.Windup!=120 || !B.Trait.IsNone()))
            return Fail(TEXT("Drowned warning or unexpected trait"));

        S.Reset(1,TEXT("gilded"),TEXT("eclipse"));
        S.Original=true;
        S.AddHero(Build,TEXT("Solo")); S.Start();
        for (int32 I=0;I<900 && S.Fighting();++I)
        {
            if (S.Phase==TEXT("wave")) DefeatWave(S);
            S.Step();
        }
        if (S.Phase!=TEXT("boon") || S.Local()->Offers.IsEmpty()) return Fail(TEXT("Missing solo hand"));
        const FName Auto=S.Local()->Offers[0];
        S.Tick=S.Until-1; S.Step();
        if (S.Phase!=TEXT("choice") || !S.Local()->Boons.Contains(Auto)) return Fail(TEXT("Timed solo hand"));
        S.Tick=S.Until+28; S.Step();
        if (S.Local()->RungOut) return Fail(TEXT("Ring before 30-tick grace elapsed"));
        S.Step();
        if (S.Result!=TEXT("rang_out") || S.Local()->Banked!=348) return Fail(TEXT("Timed solo extraction"));
        S.Reset(117,TEXT("gilded"),TEXT("lamplight"));
        S.AddHero(Build,TEXT("Expanded")); S.Start(9,true);
        S.Tick=179; S.Step();
        if (S.Original || S.Bodies.Num()!=2 || S.Bodies[1].Kind!=TEXT("quadriga"))
            return Fail(TEXT("Reset did not restore the extended route"));
        return CheckPier(Error) && CheckEffects(Error);
    }
}
