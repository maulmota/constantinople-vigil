#pragma once

#include "VigilTypes.h"

// The same catalogue drives offers, combat and Echoes. The first fifteen
// entries are in their V10 order so old runs can opt into the old draft.
namespace VigilDeck
{
    struct FBoon
    {
        FName Id, Group;
        FName Hero=NAME_None;
    };
    inline const FBoon Cards[]={
        {TEXT("ember_step"),TEXT("flame")},
        {TEXT("lit_edge"),TEXT("flame")},
        {TEXT("kindling"),TEXT("flame")},
        {TEXT("gold_answer"),TEXT("gold")},
        {TEXT("last_leaf"),TEXT("gold")},
        {TEXT("gilders_hand"),TEXT("gold")},
        {TEXT("toll"),TEXT("bronze")},
        {TEXT("deep_voice"),TEXT("bronze")},
        {TEXT("aftersound"),TEXT("bronze")},
        {TEXT("undertow"),TEXT("water")},
        {TEXT("river_step"),TEXT("water")},
        {TEXT("cool_blood"),TEXT("water")},
        {TEXT("cut_glass"),TEXT("glass")},
        {TEXT("starfall"),TEXT("glass")},
        {TEXT("clear_pane"),TEXT("glass")},
        {TEXT("hot_wine"),TEXT("flame")},
        {TEXT("assay"),TEXT("gold")},
        {TEXT("passing_bell"),TEXT("bronze")},
        {TEXT("backwash"),TEXT("water")},
        {TEXT("thin_glass"),TEXT("glass")},
        {TEXT("carry_standard"),TEXT("gold"),TEXT("martim")},
        {TEXT("open_eye"),TEXT("glass"),TEXT("toxotes")},
        {TEXT("spare_oil"),TEXT("flame"),TEXT("kandelaptes")},
        {TEXT("paid_back"),TEXT("bronze"),TEXT("varangian")},
        {TEXT("borrowed_blow"),TEXT("glass"),TEXT("spatharios")},
        {TEXT("call_response"),TEXT("bronze"),TEXT("melodos")},
        {TEXT("two_tanks"),TEXT("water"),TEXT("alchemist")}
    };

    inline FName Material(FName Id)
    {
        for (const FBoon& Card : Cards) if (Card.Id==Id) return Card.Group;
        return NAME_None;
    }

    inline FName Signature(FName Hero)
    {
        if (!Hero.IsNone())
            for (const FBoon& Card : Cards) if (Card.Hero==Hero) return Card.Id;
        return NAME_None;
    }

    inline int32 Count(const TArray<FName>& Boons,FName MaterialId)
    {
        // Count catalogue entries, so duplicate or unknown names cannot
        // complete a chord. HUD callers can cap the fraction at three.
        int32 Held=0;
        for (const FBoon& Card : Cards)
            if (Card.Group==MaterialId && Boons.Contains(Card.Id)) ++Held;
        return Held;
    }

    inline bool Chord(const FVigilBody& Body,FName MaterialId)
    {
        return Body.Boons.Num()>=3 && Count(Body.Boons,MaterialId)>=3;
    }
}
