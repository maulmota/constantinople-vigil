#include "VigilSim.h"
#include "VigilCombat.h"
#include "VigilDeck.h"
#include "VigilOrigin.h"
#include "VigilProfile.h"
#include "VigilSkills.h"

namespace VigilDraft
{
    enum ECost : uint8 { Host, Gift, Burden };
    struct FOath { FName Id; ECost Group; int32 Percent; };
    const FOath Terms[]={
        {TEXT("full_benches"),Host,20}, {TEXT("two_captains"),Host,25},
        {TEXT("oil_on_water"),Gift,20}, {TEXT("second_breath"),Gift,15},
        {TEXT("dry_throat"),Burden,20}, {TEXT("heavy_hands"),Burden,15},
        {TEXT("short_wick"),Gift,15}, {TEXT("lamp_tithe"),Burden,15},
        {TEXT("stone_nerves"),Host,15}, {TEXT("quickening"),Host,15},
        {TEXT("twin_hounds"),Host,20}, {TEXT("long_draw"),Host,15},
        {TEXT("shallow_cup"),Burden,20}, {TEXT("all_at_once"),Gift,25},
        {TEXT("honour_guard"),Host,20}, {TEXT("narrow_choice"),Burden,20}
    };

    float Bonus(FName Id)
    {
        for (const FOath& O : Terms) if (O.Id==Id) return float(O.Percent)/100.f;
        return Id==TEXT("keep_vigil") ? .10f : .20f;
    }

    // The original draw splices an ordered copy. Picking the only remaining
    // card, including Keep the vigil, still advances the shared stream.
    template <class Card,size_t N>
    void OriginalDraw(FVigilSim& S,const Card (&Deck)[N],int32 Count,const TArray<FName>& Taken,
        TArray<FName>& Offers,bool Oath=false)
    {
        Offers.Reset();
        TArray<FName,TInlineAllocator<9>> Left;
        for (int32 I=0;I<Count && I<int32(N);++I)
            if (!Taken.Contains(Deck[I].Id)) Left.Add(Deck[I].Id);
        if (Oath && Left.IsEmpty()) Left.Add(TEXT("keep_vigil"));
        while (!Left.IsEmpty() && Offers.Num()<3)
        {
            const int32 Index=int32(S.Roll()*Left.Num());
            Offers.Add(Left[Index]); Left.RemoveAt(Index,1,EAllowShrinking::No);
        }
    }

    // Keep double precision through the final integer payout. The browser
    // sums oath rewards in deck order, counting repeated Keep the vigil.
    double OriginalRate(const FVigilFrame& S,int32 Cleared,bool Crown,FName NewOath=NAME_None)
    {
        const double Challenge=S.Difficulty==TEXT("eclipse") ? 2.5 : S.Difficulty==TEXT("midnight") ? 1.8 :
            S.Difficulty==TEXT("dusk") ? 1.35 : 1.0;
        const double Nave=S.State==TEXT("burning") ? 1.8 : S.State==TEXT("drowned") ? 1.4 : 1.0;
        double Total=0;
        int32 VigilCount=NewOath==TEXT("keep_vigil") ? 1 : 0;
        for (int32 I=0;I<6;++I)
            if (S.Oaths.Contains(Terms[I].Id) || NewOath==Terms[I].Id) Total+=Terms[I].Percent/100.0;
        for (FName O:S.Oaths) if (O==TEXT("keep_vigil")) ++VigilCount;
        Total+=.1*VigilCount;
        return Challenge*Nave*(1.0+Cleared*.15+Total)*(Crown ? 1.2 : 1.0);
    }

    // The pre-draft path retains the exact prefix, deck order and swap removal.
    template <class Card,size_t N>
    void Plain(const Card (&Deck)[N],size_t Count,const TArray<FName>& Taken,TArray<FName>& Offers,FRandomStream& Rng)
    {
        Offers.Reset();
        TArray<FName,TInlineAllocator<24>> Left;
        for (size_t I=0;I<Count && I<N;++I)
            if (!Taken.Contains(Deck[I].Id)) Left.Add(Deck[I].Id);
        while (!Left.IsEmpty() && Offers.Num()<3)
        {
            const int32 Index=Rng.RandRange(0,Left.Num()-1);
            Offers.Add(Left[Index]); Left.RemoveAtSwap(Index);
        }
    }

    void DrawBoons(FVigilBody& P,int32 Watch,bool Narrow,FRandomStream& Rng)
    {
        using namespace VigilDeck;
        P.Offers.Reset();
        const int32 Limit=Narrow ? 2 : 3;
        TArray<int32,TInlineAllocator<24>> Left, Best;
        TArray<FName,TInlineAllocator<3>> Shown;
        int32 Reserved=INDEX_NONE;
        for (int32 I=0;I<int32(UE_ARRAY_COUNT(Cards));++I)
        {
            const FBoon& B=Cards[I];
            if (P.Boons.Contains(B.Id)) continue;
            if (!B.Hero.IsNone())
            {
                if (Watch<3 || B.Hero!=P.Kind) continue;
                // Reserve the middle slot, including a two-card hand. It can
                // still finish a chord, so allow another material alongside.
                if (Watch==3) { Reserved=I; Shown.Add(B.Group); continue; }
            }
            Left.Add(I);
        }

        // Fork from this hand only. A copy without the salt would use the
        // very same roll that picks the first card, biasing the first suit.
        FRandomStream Nudge=Rng;
        Nudge.Initialize(Nudge.RandRange(0,0x007fffff)^0x56494749);
        const bool Help=Nudge.RandRange(0,99)<60;
        // Keep three stream advances in a regular draft even when the
        // second slot is guaranteed or Narrow Choice hides the last slot.
        const int32 Rolls=FMath::Min(3,Left.Num()+int32(Reserved!=INDEX_NONE));
        while ((!Left.IsEmpty() || Reserved!=INDEX_NONE) && P.Offers.Num()<Limit)
        {
            const int32 Slot=P.Offers.Num();
            if (Reserved!=INDEX_NONE && (Slot==1 || Left.IsEmpty()))
            {
                (void)Rng.FRand();
                P.Offers.Add(Cards[Reserved].Id);
                Reserved=INDEX_NONE;
                continue;
            }
            int32 High=-1;
            Best.Reset();
            for (int32 I=0;I<Left.Num();++I)
            {
                const FName Group=Cards[Left[I]].Group;
                const int32 Progress=Count(P.Boons,Group);
                const bool Fresh=!Shown.Contains(Group);
                int32 Rank=0;
                if (Slot==0 && Help && Progress<3) Rank=2*Progress;
                if (Reserved!=INDEX_NONE && Fresh) ++Rank;
                if (Slot==1 && P.Boons.IsEmpty()) Rank=Fresh ? 1 : 0;
                // Two-card hands retain the pivot except for the guaranteed
                // signature. Never suppress a fourth or fifth card entirely.
                if (Slot==Limit-1) Rank=(Progress==0 ? 2 : 0)+int32(Fresh);
                if (Rank>High) { Best.Reset(); High=Rank; }
                if (Rank==High) Best.Add(I);
            }
            const int32 Index=Best[Rng.RandRange(0,Best.Num()-1)];
            const FBoon& Chosen=Cards[Left[Index]];
            P.Offers.Add(Chosen.Id); Shown.Add(Chosen.Group);
            Left.RemoveAtSwap(Index);
        }
        for (int32 I=P.Offers.Num(); I<Rolls; ++I) (void)Rng.FRand();
    }

    void DrawOaths(int32 Watch,const TArray<FName>& Taken,TArray<FName>& Offers,FRandomStream& Rng)
    {
        TArray<int32,TInlineAllocator<16>> Left;
        for (int32 I=0;I<int32(UE_ARRAY_COUNT(Terms));++I)
        {
            const FName Id=Terms[I].Id;
            if (Watch>8 && Id==TEXT("narrow_choice")) continue;
            if (!Taken.Contains(Id)) Left.Add(I);
        }
        // XII has no overlapping wave. Remove Quickening only if there are
        // three valid alternatives left, including for late or edited runs.
        if (Watch==11 && Left.Num()>3)
            Left.RemoveAll([](int32 I){ return Terms[I].Id==TEXT("quickening"); });
        if (Left.Num()<3)
        {
            Offers.Reset();
            while (!Left.IsEmpty())
            {
                const int32 Index=Rng.RandRange(0,Left.Num()-1);
                Offers.Add(Terms[Left[Index]].Id); Left.RemoveAtSwap(Index);
            }
            return;
        }

        // At most 560 triples for the current deck. Choose a whole hand
        // uniformly so no family or reward tier is tied to the first slot.
        struct FHand { int32 Cards[3]; };
        TArray<FHand,TInlineAllocator<140>> Hands;
        int32 Best=-1;
        for (int32 I=0;I<Left.Num();++I)
        for (int32 J=0;J<I;++J)
        for (int32 K=0;K<J;++K)
        {
            const FOath& A=Terms[Left[I]], &B=Terms[Left[J]], &C=Terms[Left[K]];
            const int32 Families=1+(A.Group!=B.Group)+(C.Group!=A.Group && C.Group!=B.Group);
            const bool Low=A.Percent<=15 || B.Percent<=15 || C.Percent<=15;
            const bool High=A.Percent>15 || B.Percent>15 || C.Percent>15;
            const int32 Score=2*Families+(Low && High);
            if (Score>Best) { Hands.Reset(); Best=Score; }
            if (Score==Best) Hands.Add(FHand{{Left[I],Left[J],Left[K]}});
        }
        FHand Pick=Hands[Rng.RandRange(0,Hands.Num()-1)];
        Swap(Pick.Cards[0],Pick.Cards[Rng.RandRange(0,2)]);
        Swap(Pick.Cards[1],Pick.Cards[Rng.RandRange(1,2)]);
        Offers.Reset();
        for (int32 I : Pick.Cards) Offers.Add(Terms[I].Id);
    }
}

int32 VigilOrigin::Forecast(const FVigilFrame& Frame,int32 BaseLoot,FName NewOath)
{
    const int32 NextWatch=Frame.Watch+1;
    return int32(BaseLoot*VigilDraft::OriginalRate(Frame,NextWatch,NextWatch%3==0,NewOath)+.5);
}

void FVigilSim::UpdateRewards()
{
    if (!Practice.IsNone()) { RewardNow=RewardNext=0; return; }
    const bool Complete=Phase==TEXT("choice") || Phase==TEXT("boon");
    const int32 Cleared=Watch-(Complete ? 0:1);
    if (Original)
    {
        const double Now=VigilDraft::OriginalRate(*this,Cleared,Complete && Watch%3==0);
        RewardNow=float(Now);
        RewardNext=float(VigilDraft::OriginalRate(*this,Cleared+1,false));
        for (auto& P:Bodies) if (P.IsHero() && !P.RungOut && !P.Out)
            P.Tesserae=int32(P.BaseLoot*Now+.5);
        return;
    }
    const float Challenge=Difficulty==TEXT("eclipse") ? 2.5f : Difficulty==TEXT("midnight") ? 1.8f :
        Difficulty==TEXT("dusk") ? 1.35f : 1.f;
    const float Nave=State==TEXT("burning") ? 1.8f : State==TEXT("drowned") ? 1.4f : 1.f;
    float Total=1.f+.15f*Cleared;
    for (auto O:Oaths) Total+=VigilDraft::Bonus(O);
    RewardNow=Challenge*Nave*Total*((Complete && Watch%3==0) ? 1.20f : 1.f);
    RewardNext=Challenge*Nave*(Total+.15f);
    for (auto& P:Bodies) if (P.IsHero() && !P.RungOut && !P.Out)
        P.Tesserae=FMath::RoundToInt(P.BaseLoot*RewardNow);
}

void FVigilSim::ClearWatch()
{
    if (!Practice.IsNone())
    {
        Fields.Reset(); Shots.Reset(); Warnings.Reset(); EnemiesLeft=0;
        End(TEXT("won"));
        return;
    }
    Emit(TEXT("watchClear"));
    Fields.Reset(); Shots.Reset(); Warnings.Reset(); EnemiesLeft=0;
    Phase=TEXT("boon"); DecisionAt=Tick; Until=Online || Original ? Tick+1200 : 0; NextWave=0;
    const int32 Cap=Oaths.Contains(TEXT("dry_throat")) ? 2:3;
    const bool Crown=Watch%3==0;
    const int32 Tier=FMath::Min(3,Watch/3+(Crown?1:0));
    static constexpr const TCHAR* Slots[]={TEXT("weapon"),TEXT("head"),TEXT("body"),TEXT("hands"),TEXT("feet"),TEXT("charm")};
    for (auto& P:Bodies) if (P.IsHero() && !P.RungOut && !P.Out)
    {
        if (!P.Live()) VigilCombat::Revive(*this,P);
        VigilCombat::ResetWatch(*this,P);
        P.Act(Tick,TEXT("locomotion")); P.Vx=P.Vz=0; P.FrozenUntil=0;
        P.Flasks=Crown ? Cap : FMath::Min(Cap,P.Flasks+1);
        P.BaseLoot+=Earned+25;
        // Rotate through all equipment slots before a duplicate slot can drop.
        const uint32 Index=Original ?
            uint32((uint64(uint32(Rng.GetInitialSeed()))+Watch+P.Id)%UE_ARRAY_COUNT(Slots)) :
            (uint32(Rng.GetInitialSeed())+uint32(Watch)+uint32(P.Id))%UE_ARRAY_COUNT(Slots);
        FName Drop=Index==0 ? FVigilProfile::WeaponId(P.Kind,Tier,Original ? NAME_None : P.Build.WeaponSet) :
            FName(*FString::Printf(TEXT("%s%d"),Slots[Index],Tier));
        P.Drops.Add(Drop);
        if (P.Purse.IsNone()) P.Purse=Drop;
        // The last hand is sampled on IX too. Dawn closes it immediately.
        if (Original) VigilDraft::OriginalDraw(*this,VigilDeck::Cards,9,P.Boons,P.Offers);
        else if (Watch<12)
        {
            if (LegacyDraft) VigilDraft::Plain(VigilDeck::Cards,Watch<=3 ? 9 : 15,P.Boons,P.Offers,Rng);
            else VigilDraft::DrawBoons(P,Watch,Oaths.Contains(TEXT("narrow_choice")),Rng);
        }
    }
    UpdateRewards();
    for (const auto& P:Bodies) if (P.IsHero() && P.Live())
    {
        auto& E=Emit(TEXT("loot"),P.Id);
        E.Amount=Original ? float(int32((Earned+25)*VigilDraft::OriginalRate(*this,Watch,Crown)+.5)) :
            FMath::RoundToFloat((Earned+25)*RewardNow);
    }
    if (Watch>=(Original ? 9 : 12)) End(TEXT("dawn"));
}

bool FVigilSim::Choose(int32 Id,FName Command,FName Value)
{
    FVigilBody* P=Find(Id);
    if (!P || !P->IsHero() || !P->Live()) return false;
    if (Phase==TEXT("waiting"))
    {
        if (Command==TEXT("start") && Id==Host) { Start(); return true; }
        if (Command==TEXT("ready")) { P->Ready=(Value==TEXT("1") || Value==TEXT("true")); return true; }
        return false;
    }
    if (Phase==TEXT("boon") && Command==TEXT("boon") && P->Picked.IsNone() && P->Offers.Contains(Value))
    {
        P->Boons.AddUnique(Value); P->Picked=Value;
        // The reward frame is visible before the next combat status tick.
        if (Value==TEXT("spare_oil")) VigilCombat::Detail::RefreshOil(*P,Tick);
        Emit(TEXT("boon"),Id).Move=Value;
        return true;
    }
    if (Phase!=TEXT("choice")) return false;
    if (Command==TEXT("purse") && (Value.IsNone() || P->Drops.Contains(Value)))
    {
        P->Purse=Value; return true;
    }
    if (Command==TEXT("ring"))
    {
        P->RungWatch=Watch;
        P->RungDawn=!Original && Watch>=9;
        P->RungOut=true; P->Vote=TEXT("ring"); P->Banked=P->Tesserae;
        Emit(TEXT("ringOut"),Id).Amount=float(P->Banked);
        return true;
    }
    if (Command==TEXT("oath") && OathOffers.Contains(Value))
    {
        P->Vote=Value; return true;
    }
    return false;
}

void FVigilSim::BoonPhase()
{
    for (auto& P:Bodies)
    {
        if (!P.IsHero() || !P.Live() || !P.Picked.IsNone() || P.Offers.IsEmpty()) continue;
        if (!Until || Tick<Until) return;
        Choose(P.Id,TEXT("boon"),P.Offers[0]);
    }
    Phase=TEXT("choice"); DecisionAt=Tick; Until=Online || Original ? Tick+2100 : 0;
    if (Original) VigilDraft::OriginalDraw(*this,VigilDraft::Terms,6,Oaths,OathOffers,true);
    else if (LegacyDraft) VigilDraft::Plain(VigilDraft::Terms,Watch<=3 ? 6 : 13,Oaths,OathOffers,Rng);
    else VigilDraft::DrawOaths(Watch,Oaths,OathOffers,Rng);
    if (OathOffers.IsEmpty()) OathOffers.Add(TEXT("keep_vigil"));
}

void FVigilSim::ChoicePhase()
{
    for (auto& P:Bodies) if (P.IsHero() && P.Live() && P.Vote.IsNone())
    {
        if (!Until || Tick<Until+30) return;
        Choose(P.Id,TEXT("ring"));
    }
    ResolveVotes();
}

void FVigilSim::ResolveVotes()
{
    const FVigilBody* Winner=nullptr;
    int32 Best=0;
    for (const auto& P:Bodies) if (P.IsHero() && P.Live())
    {
        int32 Votes=0;
        for (const auto& V:Bodies) if (V.IsHero() && V.Live() && V.Vote==P.Vote) ++Votes;
        if (!Winner || Votes>Best || (Votes==Best && (P.Tesserae>Winner->Tesserae ||
            (P.Tesserae==Winner->Tesserae && P.Id<Winner->Id))))
        {
            Best=Votes; Winner=&P;
        }
    }
    if (!Winner) { End(Watch>=9 ? TEXT("dawn") : TEXT("rang_out")); return; }
    Oaths.Add(Winner->Vote);
    Emit(TEXT("oath"),Winner->Id).Move=Winner->Vote;
    ++Watch;
    TestBoss=false;
    BeginWatch();
}

void FVigilSim::End(FName Outcome)
{
    Phase=TEXT("over"); Result=Outcome; Until=NextWave=0;
    // In the browser the UI ledger remembered the previous displayed
    // amount. Here Tesserae serves that purpose until the loss receipt.
    if (Original && Outcome==TEXT("fell"))
        for (auto& P:Bodies) if (P.IsHero() && !P.RungOut) P.BaseLoot=P.Banked=0;
    for (auto& B:Bodies) if (B.IsHero() && !B.RungOut && !B.Out)
        B.Banked=Outcome==TEXT("dawn") ? B.Tesserae : 0;
    FVigilEvent& E=Emit(TEXT("over"));
    E.Result=Outcome;
}
