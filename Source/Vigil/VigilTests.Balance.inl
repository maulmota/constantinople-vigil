// Included inside VigilTests' private namespace. This is the ordinary-play
// path. Every change after Start goes through Input, Choose or Step, apart
// from consuming the transient events exactly as a rendering client does.
struct FTrial
{
    int32 Tick = 0, Watch = 0, Cleared = 0, Kills = 0, FirstKill = 0;
    int32 Skills[3] = {}, Downs = 0, Revives = 0, Dodges = 0, Perfect = 0, Bank = 0, XP = 0;
    int32 Hits = 0, Charges = 0, Peak = 0, BossTick = 0, BossTicks = 0, BankedPlayers = 0, PartyBank = 0;
    int32 MidWatches = 0, MidDowns = 0, MidVespers = 0;
    float MidDamage = 0, MidFire = 0, MidStomp = 0, MidArrows = 0, MidHealing = 0;
    float Taken = 0, Dealt = 0;
    FName Outcome = TEXT("timeout");
    FString Error;
};

bool Legal(const FVigilInput& C)
{
    constexpr int32 Known = Key::Presses | Key::HeavyHold | Key::Guard | Key::Interact | Key::Sprint;
    return !(C.Buttons & ~Known) && FMath::IsFinite(C.Aim) && FMath::IsFinite(C.Mx) && FMath::IsFinite(C.Mz) &&
        C.Mx * C.Mx + C.Mz * C.Mz <= 1.0001f && FMath::Abs(C.Aim) <= UE_PI + .0001f;
}

void Record(const FVigilSim& S, FTrial& T)
{
    for (const auto& E : S.Events)
    {
        const bool Mid = E.Watch >= 4 && E.Watch <= 8;
        if (Mid)
        {
            if (E.Type == TEXT("watchStart")) ++T.MidWatches;
            else if (E.Type == TEXT("down")) ++T.MidDowns;
            else if (E.Type == TEXT("heal")) T.MidHealing += E.Amount;
            else if (E.Type == TEXT("skill") && E.Move == TEXT("vespers")) ++T.MidVespers;
        }
        if (E.Type == TEXT("waveStart") && E.Boss) T.BossTick = S.Tick;
        else if (E.Type == TEXT("watchClear"))
        {
            ++T.Cleared;
            if (T.BossTick) { T.BossTicks += S.Tick - T.BossTick; T.BossTick = 0; }
        }
        else if (E.Type == TEXT("death") && !Vigil::Hero(E.Kind))
        {
            ++T.Kills;
            if (!T.FirstKill) T.FirstKill = S.Tick;
        }
        else if (E.Type == TEXT("down")) ++T.Downs;
        else if (E.Type == TEXT("revived")) ++T.Revives;
        else if (E.Type == TEXT("dodge")) ++T.Dodges;
        else if (E.Type == TEXT("perfectDodge")) ++T.Perfect;
        else if (E.Type == TEXT("skill"))
        {
            if (const auto* B = S.Find(E.By); B && B->IsHero())
                for (int32 I = 0; I < 3; ++I) if (VigilCombat::Kit(B->Kind).Skills[I].Id == E.Move) ++T.Skills[I];
        }
        else if (E.Type == TEXT("hit") || E.Type == TEXT("tickDamage"))
        {
            const auto* Victim = S.Find(E.Target);
            if (!Victim) continue;
            if (Victim->IsHero())
            {
                T.Taken += E.Damage;
                if (E.Weight == TEXT("perfect")) ++T.Perfect;
                if (Mid)
                {
                    T.MidDamage += E.Damage;
                    if (E.Type == TEXT("tickDamage") && E.Element == TEXT("fire")) T.MidFire += E.Damage;
                    if (E.Move == TEXT("stomp")) T.MidStomp += E.Damage;
                    if (E.Move == TEXT("arrow")) T.MidArrows += E.Damage;
                }
            }
            else
            {
                T.Dealt += E.Damage;
                if (E.Type == TEXT("hit") && E.Damage > 0)
                {
                    ++T.Hits;
                    const auto* Attacker = S.Find(E.By);
                    if (E.Power >= .99f && Attacker && Attacker->IsHero())
                        for (const auto& Kit : Kits)
                            if (Attacker->Kind == Kit.Hero && E.Move == Kit.Heavy) ++T.Charges;
                }
            }
        }
    }
}

// The controller owns player choices. Here the same repeatable policy is
// used across trials, selecting exclusively from the actual offers.
void Decide(FVigilSim& S, int32 Id, int32 RingAt)
{
    const FVigilBody* P = S.Find(Id);
    if (!P || !P->Live()) return;
    if (S.Phase == TEXT("boon") && P->Picked.IsNone() && !P->Offers.IsEmpty())
        S.Choose(Id, TEXT("boon"), P->Offers[0]);
    else if (S.Phase == TEXT("choice") && P->Vote.IsNone() && !S.OathOffers.IsEmpty())
    {
        if (S.Watch >= RingAt) S.Choose(Id, TEXT("ring"));
        else S.Choose(Id, TEXT("oath"), S.OathOffers[0]);
    }
}

FTrial Play(int32 FirstKit, int32 Team, FName State, FName Difficulty, int32 Seed,
    int32 Watch, int32 RingAt, bool BossOnly, bool FirstKillOnly = false)
{
    FVigilSim S;
    FTrial T;
    S.Reset(Seed, State, Difficulty);
    int32 Ids[4] = {};
    for (int32 I = 0; I < Team; ++I) Ids[I] = Add(S, Kits[(FirstKit + I) % UE_ARRAY_COUNT(Kits)].Hero);
    S.Start(Watch, BossOnly);
    const int32 Limit = Vigil::Rate * (FirstKillOnly ? 60 : RingAt > Watch ? 2700 : 300);
    for (int32 Step = 0; Step < Limit && S.Phase != TEXT("over"); ++Step)
    {
        S.Events.Reset();
        for (int32 I = 0; I < Team; ++I)
        {
            const int32 Id = Ids[I];
            if (!S.Fighting()) { Decide(S, Id, RingAt); continue; }
            const FVigilInput C = VigilBot::Command(S, Id);
            if (!Legal(C))
            {
                T.Error = FString::Printf(TEXT("invalid input at tick %d for %d"), S.Tick, Id);
                break;
            }
            S.Input(Id, C);
        }
        if (!T.Error.IsEmpty()) break;
        S.Step();
        Record(S, T);
        if (S.Tick % 30 == 0)
        {
            for (const auto& B : S.Bodies)
            {
                const bool Finite = FMath::IsFinite(B.X + B.Z + B.Hp + B.Stamina + B.Fervour +
                    B.MaxHp + B.MaxStamina + B.MaxFervour + B.Radius);
                if (Finite && !B.Live()) continue;
                if (!Finite ||
                    B.Hp > B.MaxHp + .01f || B.Stamina < -.01f || B.Stamina > B.MaxStamina + .01f ||
                    B.Fervour < -.01f || B.Fervour > B.MaxFervour + .01f || VigilArena::Clearance(B.X, B.Z) + .01f < B.Radius)
                {
                    T.Error = FString::Printf(TEXT("invalid %s %s at %d  hp=%.1f/%.1f stamina=%.2f/%.1f fervour=%.2f/%.1f xz=%.3f,%.3f clearance=%.4f r=%.3f"),
                        *B.Kind.ToString(), *B.Action.ToString(), S.Tick, B.Hp, B.MaxHp, B.Stamina, B.MaxStamina,
                        B.Fervour, B.MaxFervour, B.X, B.Z, VigilArena::Clearance(B.X, B.Z), B.Radius);
                    break;
                }
            }
        }
        T.Peak = FMath::Max(T.Peak, Living(S));
        if (T.Peak > 18) T.Error = FString::Printf(TEXT("host size %d at tick %d"), T.Peak, S.Tick);
        if (!T.Error.IsEmpty() || (FirstKillOnly && T.FirstKill)) break;
    }
    T.Tick = S.Tick; T.Watch = S.Watch;
    if (T.BossTick) T.BossTicks += S.Tick - T.BossTick;
    if (!T.Error.IsEmpty()) T.Outcome = TEXT("invalid");
    else if (S.Phase == TEXT("over")) T.Outcome = S.Result;
    else if (FirstKillOnly && T.FirstKill) T.Outcome = TEXT("kill");
    if (S.Local()) { T.Bank = S.Local()->Banked; T.XP = S.Local()->Experience; }
    for (const auto& P : S.Bodies) if (P.IsHero() && P.Banked > 0) { T.PartyBank += P.Banked; ++T.BankedPlayers; }
    return T;
}

void Playable(FChecks& Check)
{
    for (int32 I = 0; I < UE_ARRAY_COUNT(Kits); ++I)
    {
        const FTrial T = Play(I, 1, TEXT("gilded"), TEXT("lamplight"), 43, 1, 1, false, true);
        Check.Test(T.Error.IsEmpty() && T.FirstKill > 180 && T.Hits > 0 && T.XP > 0,
            FString::Printf(TEXT("Unassisted opening kill by %s"), Kits[I].Hero),
            FString::Printf(TEXT("tick=%d  hits=%d  xp=%d  %s"), T.FirstKill, T.Hits, T.XP, *T.Error));
    }
}

void Balance(FChecks& Check)
{
    Check.Report += TEXT("\nBALANCE  Base kits, no gear bonuses. Times include count-ins. Boss time starts at waveStart.\n");
    Check.Report += TEXT("Damage and combat counts are party totals. XP and bank are player one. Paid counts party members who banked.\n");
    Check.Report += TEXT("First offered boon and oath per fighter. A defeat is a balance result. A timeout or invalid state fails QA.\n");
    int32 Runs = 0, Wins = 0, Falls = 0, Timeouts = 0, Violations = 0;
    const auto Sample = [&](int32 FirstKit, int32 Team, FName State, FName Difficulty, int32 Seed,
        int32 Watch, int32 RingAt, bool BossOnly)
    {
        FString Group;
        for (int32 I = 0; I < Team; ++I)
        {
            if (I) Group += TEXT("+");
            Group += Kits[(FirstKit + I) % UE_ARRAY_COUNT(Kits)].Hero;
        }
        const FTrial T = Play(FirstKit, Team, State, Difficulty, Seed, Watch, RingAt, BossOnly);
        ++Runs;
        if (T.Outcome == TEXT("timeout")) ++Timeouts;
        else if (!T.Error.IsEmpty() || T.Hits == 0) ++Violations;
        else if (T.Outcome == TEXT("fell")) ++Falls;
        else if (T.Outcome == TEXT("rang_out") || T.Outcome == TEXT("dawn")) ++Wins;
        else ++Violations;
        Check.Report.Appendf(TEXT("SAMPLE  %s %s/%s  seed=%d W%d%s  %s W%d clears=%d  %.1fs boss=%.1fs  ")
            TEXT("peak=%d kills=%d hits=%d fullHits=%d dealt=%.0f taken=%.0f  Q/E/R=%d/%d/%d dodges=%d perfect=%d ")
            TEXT("down=%d revived=%d  xp=%d bank=%d paid=%d/%d partyBank=%d %s\n"),
            *Group, *State.ToString(), *Difficulty.ToString(), Seed, Watch, BossOnly ? TEXT(" boss-only") : TEXT(""),
            *T.Outcome.ToString(), T.Watch, T.Cleared, T.Tick * Vigil::Dt, T.BossTicks * Vigil::Dt,
            T.Peak, T.Kills, T.Hits, T.Charges, T.Dealt, T.Taken, T.Skills[0], T.Skills[1], T.Skills[2],
            T.Dodges, T.Perfect, T.Downs, T.Revives, T.XP, T.Bank, T.BankedPlayers, Team, T.PartyBank,
            T.Hits == 0 && T.Error.IsEmpty() ? TEXT("no damaging contact") : *T.Error);
        if (Watch == 1 && RingAt == 12)
            Check.Report.Appendf(TEXT("WATCHES 4-8  %s  seed=%d entered=%d down=%d damage=%.0f fireTicks=%.0f ")
                TEXT("stomp=%.0f arrows=%.0f healing=%.0f vespers=%d\n"), *Group, Seed, T.MidWatches,
                T.MidDowns, T.MidDamage, T.MidFire, T.MidStomp, T.MidArrows, T.MidHealing, T.MidVespers);
    };
    for (int32 I = 0; I < UE_ARRAY_COUNT(Kits); ++I)
    {
        for (int32 Seed : {7,41,113}) Sample(I, 1, TEXT("gilded"), TEXT("lamplight"), Seed, 1, 1, false);
        Sample(I, 1, TEXT("gilded"), TEXT("lamplight"), 41, 3, 3, true);
    }
    Sample(0, 3, TEXT("drowned"), TEXT("dusk"), 41, 1, 3, false);
    Sample(3, 4, TEXT("burning"), TEXT("midnight"), 41, 1, 3, false);
    Sample(0, 4, TEXT("gilded"), TEXT("eclipse"), 41, 1, 1, false);
    for (int32 Watch : {6,9,12}) Sample(3, 4, TEXT("gilded"), TEXT("lamplight"), 41, Watch, Watch, true);
    for (int32 FirstKit : {0,3}) Sample(FirstKit, 4, TEXT("gilded"), TEXT("lamplight"), 7, 1, 12, false);
    Check.Test(Timeouts == 0 && Violations == 0, TEXT("Ordinary play terminates with legal commands, combat and bounded state"),
        FString::Printf(TEXT("runs=%d  extracted=%d  fell=%d  timeouts=%d  invalid=%d"), Runs, Wins, Falls, Timeouts, Violations));
}
