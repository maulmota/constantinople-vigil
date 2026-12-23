// Command-level regressions use controlled frames. Playable and Balance
// separately drive unmodified fights with the same public bot entry point.
void Controls(FChecks& Check)
{
    FVigilSim S;
    for (const auto& Kit : Kits)
    {
        const int32 Target = Range(S, Kit.Hero, 1.45f, TEXT("drowned_oarsman"));
        auto& P = *S.Find(S.LocalId);
        auto& B = *S.Find(Target);
        P.LastSeq = 650;
        const auto Command = [&](){ return VigilBot::Command(S, P.Id); };
        const FVigilInput Light = Command();
        const bool Aimed = Light.LockId == B.Id && Light.Seq > P.LastSeq && (Light.Buttons & Key::Light) &&
            FMath::Abs(Light.Aim) < .001f;
        P.Input = Light;
        P.Act(S.Tick - 24, TEXT("charge")); P.Charge = .3f;
        const bool Held = (Command().Buttons & Key::HeavyHold) != 0;
        P.Charge = 1.f;
        const bool Released = !(Command().Buttons & Key::HeavyHold);
        auto& W = S.Warnings.AddDefaulted_GetRef();
        W.By = Target; W.Lands = S.Tick + 4; W.Shape = TEXT("ring"); W.Move = TEXT("stomp"); W.Radius = 3;
        const bool Cancel = Command().Buttons == Key::Dodge;
        P.Act(S.Tick, TEXT("locomotion")); P.Charge = 0;
        const bool Parry = Command().Buttons == (P.Kind == TEXT("alchemist") || P.Kind == TEXT("toxotes") ? Key::Dodge : Key::Guard);
        W.Red = true;
        const FVigilInput Escape = Command();
        const bool Evade = Escape.Buttons == Key::Dodge && Escape.Mx * Escape.Mx + Escape.Mz * Escape.Mz > .9f;
        S.Warnings.Reset();

        // Offer the right situation and deny the preferred button on
        // cooldown. This catches a fallback kit or an unreachable skill.
        Put(B, 0, 4);
        P.Fervour = 50;
        const int32 Q = Command().Buttons;
        P.Cooldowns[0] = P.Cooldowns[2] = S.Tick + 180;
        P.Hp = P.MaxHp * .67f;
        B.Kind = TEXT("chain_warden"); B.Conditions |= Status::Soaked;
        Put(B, 0, 2.5f);
        if (P.Kind == TEXT("spatharios"))
        {
            auto& Tell = S.Warnings.AddDefaulted_GetRef();
            Tell.By = Target; Tell.Lands = S.Tick + 12; Tell.Shape = TEXT("ring"); Tell.Radius = 4;
        }
        const int32 E = Command().Buttons;
        S.Warnings.Reset();
        P.Cooldowns[1] = S.Tick + 180;
        P.Cooldowns[2] = 0; P.Fervour = 100; P.Hp = P.MaxHp;
        const int32 R = Command().Buttons;
        Check.Test(Aimed && Held && Released && Cancel && Parry && Evade &&
            Q == Key::SkillQ && E == Key::SkillE && R == Key::SkillR,
            FString::Printf(TEXT("Bot controls for %s"), Kit.Hero),
            FString::Printf(TEXT("aim=%d hold=%d release=%d cancel=%d defend=%d evade=%d Q/E/R=%d/%d/%d"),
                int32(Aimed), int32(Held), int32(Released), int32(Cancel), int32(Parry), int32(Evade),
                int32(Q == Key::SkillQ), int32(E == Key::SkillE), int32(R == Key::SkillR)));
    }

    for (const TCHAR* Hero : {TEXT("toxotes"), TEXT("alchemist")})
    {
        Range(S, Hero, 7.5f, TEXT("drowned_oarsman"));
        for (int32 I = 0; I < 45 && S.Shots.IsEmpty(); ++I)
        {
            S.Input(S.LocalId, VigilBot::Command(S, S.LocalId));
            S.Step();
        }
        Check.Test(!S.Shots.IsEmpty() && S.Shots[0].Friendly && S.Shots[0].Combat.bAimed &&
            CountEvents(S, TEXT("loose"), NAME_None, S.LocalId) == 1,
            FString::Printf(TEXT("Bot holds aim until %s projectile release"), Hero));
    }

    const int32 Foe = Range(S, TEXT("martim"), 3.f, TEXT("drowned_oarsman"));
    const auto Buttons = [&](){ return VigilBot::Command(S, S.LocalId).Buttons; };
    auto& Shot = S.Shots.AddDefaulted_GetRef();
    Shot.By = Foe; Shot.Z = 2.f; Shot.Vz = -21.f;
    const bool Incoming = Buttons() == Key::Guard;
    Shot.Friendly = true;
    const bool Friendly = Buttons() != Key::Guard;
    Shot.Friendly = false; Shot.Vz = 21.f;
    const bool Departing = Buttons() != Key::Guard;
    S.Shots.Reset();
    auto& Jet = S.Warnings.AddDefaulted_GetRef();
    Jet.By = Foe; Jet.Move = TEXT("jet_1"); Jet.Shape = TEXT("line"); Jet.Lands = S.Tick + 4;
    Jet.Z = -4; Jet.Length = 8; Jet.Width = .85f;
    Check.Test(Incoming && Friendly && Departing && Buttons() == Key::Guard,
        TEXT("Bot reads hostile flight and direct Echo jets, ignores departing and friendly shots"));
    S.Warnings.Reset();

    const int32 Near = S.Spawn(TEXT("drowned_oarsman"), 1.5f, 0).Id;
    S.Find(Near)->Act(S.Tick, TEXT("idle"));
    auto& Player = *S.Find(S.LocalId);
    Player.Act(S.Tick, TEXT("charge")); Player.Input.LockId = Foe;
    const bool Locked = VigilBot::Command(S, Player.Id).LockId == Foe;
    S.Find(Foe)->Hp = 0;
    const auto Next = VigilBot::Command(S, Player.Id);
    Check.Test(Locked && Next.LockId == Near && FMath::Abs(Next.Aim - UE_PI * .5f) < .001f,
        TEXT("Bot retains a live charge target then reacquires after death"));

    S.Paused = true;
    const bool Paused = Buttons() == 0;
    S.Paused = false; S.Phase = TEXT("choice");
    const bool Choosing = Buttons() == 0;
    S.Phase = TEXT("wave"); Player.DownUntil = S.Tick + 300;
    Check.Test(Paused && Choosing && !Buttons() && !VigilBot::Command(S, Near).Buttons && !VigilBot::Command(S, -1).Buttons,
        TEXT("Bot is idle for pauses, choices, downed players, enemies and missing IDs"));

    const int32 Behind = Range(S, TEXT("toxotes"), 5, TEXT("drowned_oarsman"));
    Put(*S.Find(S.LocalId), 10.6f, 14.8f); Put(*S.Find(Behind), 10.6f, 19.8f);
    const auto Aside = VigilBot::Command(S, S.LocalId);
    Check.Test(S.Blocked(10.6f, 14.8f, 10.6f, 19.8f) && !Aside.Buttons && FMath::Abs(Aside.Mx) > .25f,
        TEXT("Bot moves across a blocked firing line before attacking"));
}

void Tactics(FChecks& Check)
{
    FVigilSim S;
    const auto Bot = [&](){ return VigilBot::Command(S, S.LocalId); };
    int32 Foe = Range(S, TEXT("varangian"), 1.6f, TEXT("drowned_oarsman"));
    const bool Clear = (Bot().Buttons & Key::Light) != 0;
    auto& Arrow = S.Warnings.AddDefaulted_GetRef();
    Arrow.Move = TEXT("arrow"); Arrow.Shape = TEXT("line"); Arrow.By = Foe;
    Arrow.Length = 18; Arrow.Width = .5f; Arrow.Z = -4; Arrow.Lands = S.Tick + 8;
    const bool Wait = !Bot().Buttons;
    Arrow.X = 3;
    const bool Miss = (Bot().Buttons & Key::Light) != 0;
    Arrow.X = 0;
    S.Find(S.LocalId)->Act(S.Tick - 25, TEXT("charge"));
    S.Find(S.LocalId)->Charge = .32f;
    const bool Hold = Bot().Buttons == Key::HeavyHold;
    Arrow.Move = TEXT("lunge"); Arrow.Lands = S.Tick + 3;
    Check.Test(Clear && Wait && Miss && Hold && Bot().Buttons == Key::Dodge,
        TEXT("Bot anticipates an arrow crossing its lane and keeps a dodge available during charge"));

    Foe = Range(S, TEXT("varangian"), 3.07f);
    const auto Approach = Bot();
    Put(*S.Find(Foe), 0, 2.4f);
    Check.Test(Approach.Mz > .8f && !(Approach.Buttons & Key::HeavyHold) && Bot().Buttons == Key::HeavyHold,
        TEXT("Varangian closes the last step before charging a Sentinel"));

    Foe = Range(S, TEXT("spatharios"), 4, TEXT("drowned_oarsman"));
    S.Find(S.LocalId)->Fervour = 50;
    const bool Rush = Bot().Buttons == Key::SkillQ;
    auto& Fire = S.Fields.AddDefaulted_GetRef();
    Fire.Kind = TEXT("fire"); Fire.By = Foe; Fire.R = 1.25f; Fire.Z = 2; Fire.Start = S.Tick; Fire.Until = S.Tick + 240;
    const auto Aside = Bot();
    Fire.Z = 0;
    S.Find(S.LocalId)->Hp = 30; Put(*S.Find(Foe), 0, 6);
    const auto Leave = Bot();
    Check.Test(Rush && !Aside.Buttons && FMath::Abs(Aside.Mx) > .3f && !(Leave.Buttons & Key::Flask) &&
        Leave.Mx * Leave.Mx + Leave.Mz * Leave.Mz > .9f, TEXT("Bot checks the entire rush lane and leaves fire before healing"));

    Range(S, TEXT("melodos"), 5, TEXT("drowned_oarsman"), 3);
    auto& Singer = *S.Find(S.LocalId);
    auto& Nearby = S.Bodies[1];
    auto& Far = S.Bodies[2];
    Put(Nearby, 1.5f, 0); Put(Far, 8, 0);
    Nearby.Hp = .65f * Nearby.MaxHp; Far.Hp = .25f * Far.MaxHp;
    Singer.Fervour = 50;
    const bool Heal = Bot().Buttons == Key::SkillE;
    Singer.Cooldowns[1] = S.Tick + 300;
    const bool Reserve = !(Bot().Buttons & Key::SkillQ);
    Singer.Fervour = 65;
    const bool Spend = Bot().Buttons == Key::SkillQ;
    Singer.Cooldowns[1] = 0; Nearby.Hp = 0; Nearby.DownUntil = S.Tick + 300;
    S.Phase = TEXT("breath");
    Check.Test(Heal && Reserve && Spend && Bot().Buttons == Key::SkillE,
        TEXT("Melodos checks every nearby ally, saves 40 fervour and casts Vespers during breath"));

    Foe = Range(S, TEXT("spatharios"), 4, TEXT("echo"));
    auto& Echo = *S.Find(Foe);
    Echo.EchoOf = TEXT("alchemist");
    Put(Echo, 0, 0); Echo.Yaw = 0;
    Echo.Act(S.Tick - 73, TEXT("wildfire"), 69, 55);
    Put(*S.Find(S.LocalId), -1.2f, 3);
    const auto Between = Bot();
    Echo.Act(S.Tick - 77, TEXT("wildfire"), 69, 55);
    const auto Left = Bot();
    Put(*S.Find(S.LocalId), 1.2f, 3);
    const auto Right = Bot();
    Check.Test(!(Between.Buttons & Key::Dodge) && Between.Mx < -.5f && Left.Buttons == Key::Dodge &&
        Right.Buttons == Key::Dodge && Left.Mx < -.5f && Right.Mx > .5f,
        TEXT("Bot strafes between Wildfire pulses and dodges toward the nearer edge before impact"));
    Put(*S.Find(S.LocalId), 1.8f, 3);
    const bool NarrowSafe = !(Bot().Buttons & Key::Dodge);
    Echo.Build.Talents.Add(TEXT("sun_fountain"));
    const bool WideDanger = Bot().Buttons == Key::Dodge;
    Echo.Act(S.Tick - 118, TEXT("wildfire"), 69, 55);
    Check.Test(NarrowSafe && WideDanger && !(Bot().Buttons & Key::Dodge),
        TEXT("Bot reads the wider Sun Fountain cone and ignores its tail after the last pulse"));

    Foe = Range(S, TEXT("martim"), 3, TEXT("drowned_oarsman"));
    auto& Miner = *S.Find(S.LocalId);
    Miner.Build.WeaponSet = TEXT("mattock");
    Miner.Fervour = 25;
    const bool Drive = Bot().Buttons == Key::SkillQ;
    Put(*S.Find(Foe), 0, 5.2f);
    Check.Test(Drive && !(Bot().Buttons & (Key::SkillQ | Key::Light | Key::HeavyHold)),
        TEXT("Mattock closes before committing to the shorter shoulder drive"));

    Foe = Range(S, TEXT("toxotes"), 5, TEXT("drowned_oarsman"));
    auto& Gunner = *S.Find(S.LocalId);
    Gunner.Build.WeaponSet = TEXT("crossbow");
    Gunner.Fervour = 15;
    Gunner.Stamina = 30;
    Gunner.Build.Talents.Add(TEXT("light_roll"));
    Check.Test(Bot().Buttons == Key::SkillQ, TEXT("A tired crossbow fighter can escape with a discounted pinning roll"));

    Foe = Range(S, TEXT("kandelaptes"), 7, TEXT("drowned_oarsman"));
    S.Find(S.LocalId)->Build.WeaponSet = TEXT("codex");
    S.Find(S.LocalId)->Fervour = 25;
    S.Find(Foe)->Conditions |= Status::Oiled;
    Check.Test(Bot().Buttons == Key::SkillQ, TEXT("Illuminated Page can light a companion's oil"));

    Foe = Range(S, TEXT("martim"), 1.7f, TEXT("echo"));
    auto& Reader = *S.Find(Foe);
    Reader.EchoOf = TEXT("kandelaptes");
    Reader.Build.WeaponSet = TEXT("codex");
    Reader.Act(S.Tick - 66, TEXT("illuminate"), 66, 1, 36);
    const bool NoGhostHit = !(Bot().Buttons & Key::Dodge);
    auto& Page = S.Warnings.AddDefaulted_GetRef();
    Page.By = Foe; Page.Move = TEXT("illuminate"); Page.Shape = TEXT("ring");
    Page.Red = true; Page.Radius = 2.4f; Page.Lands = S.Tick + 4;
    Check.Test(NoGhostHit && Bot().Buttons == Key::Dodge, TEXT("Only the lit page threatens a distant ignition"));

    Foe = Range(S, TEXT("martim"), 3, TEXT("bellfounder"));
    auto& Founder = *S.Find(Foe);
    Put(Founder, 0, 0); Founder.Yaw = 0;
    Founder.Act(S.Tick - 61, TEXT("foundry_sweep"), 60, 21, 54);
    Put(*S.Find(S.LocalId), -3, 0);
    const bool Covered = Bot().Buttons == Key::Guard;
    Founder.Act(S.Tick - 74, TEXT("foundry_sweep"), 60, 21, 54);
    Put(*S.Find(S.LocalId), 2, 2);
    Check.Test(Covered && !(Bot().Buttons & (Key::Guard | Key::Dodge)),
        TEXT("Bot guards the passing mallet and leaves the Bellfounder's opposite shoulder clear"));

    Foe = Range(S, TEXT("martim"), 6, TEXT("sounder"));
    auto& Pilot = *S.Find(Foe);
    auto& Fighter = *S.Find(S.LocalId);
    Put(Pilot, 0, 0); Pilot.Yaw = 0;
    Put(Fighter, 0, 6);
    auto& Strip = S.Warnings.AddDefaulted_GetRef();
    Strip.By = Foe; Strip.Shape = TEXT("line"); Strip.Move = TEXT("sounder_port");
    Strip.X = -1.95f; Strip.Z = .85f; Strip.Width = 4.5f; Strip.Length = 14; Strip.Lands = S.Tick + 8;
    const auto Port = Bot();
    Strip.Move = TEXT("sounder_starboard");
    Strip.X = -3.35f; Strip.Width = 1.7f;
    const auto Starboard = Bot();
    Check.Test(!Port.Buttons && Port.Mx > .8f && !Starboard.Buttons && Starboard.Mx < -.8f,
        TEXT("Both wide and narrow wake warnings lead toward the raised oar before impact"));
    S.Warnings.Reset();
    auto& Wake = S.Fields.AddDefaulted_GetRef();
    Wake.Kind = TEXT("sounder_port"); Wake.By = Foe; Wake.Z = .85f; Wake.Tz = 14.85f;
    Wake.Start = S.Tick - 27; Wake.Until = Wake.Start + 84; Wake.R = 4.2f;
    const bool Centre = Bot().Buttons == Key::Guard;
    Put(Fighter, 1.4f, 6);
    const auto Gap = Bot();
    Put(Fighter, 0, 6);
    Wake.Kind = TEXT("sounder_breaker"); Wake.R = 1.6f;
    const bool Breaker = Bot().Buttons == Key::Dodge;
    Wake.Start = S.Tick - 36;
    const bool Passed = !(Bot().Buttons & (Key::Guard | Key::Dodge));
    Wake.Start = S.Tick - 27;
    auto& Shelter = S.Fields.AddDefaulted_GetRef();
    Shelter.Kind = TEXT("column"); Shelter.Z = 3; Shelter.R = .6f; Shelter.Until = S.Tick + 90;
    Check.Test(Centre && !Gap.Buttons && Gap.Mx == 0 && Gap.Mz == 0 && Breaker && Passed &&
        !(Bot().Buttons & (Key::Guard | Key::Dodge)),
        TEXT("Released wakes respect the opening, the moving front, red breakers and cover"));
    S.Fields.Reset();
    Pilot.Act(S.Tick - 76, TEXT("sounder_scull"), 63, 30, 72);
    Put(Fighter, 2.325f, .18f);
    const bool PortBlade = Bot().Buttons == Key::Guard;
    Put(Fighter, -2.325f, .18f);
    const bool StarboardBlade = Bot().Buttons == Key::Guard;
    Put(Fighter, 0, 2);
    Check.Test(PortBlade && StarboardBlade && !(Bot().Buttons & (Key::Guard | Key::Dodge)),
        TEXT("The two sculling arcs turn about separate pivots and keep the bow open"));
}

void Replay(FChecks& Check)
{
    // Independent worlds share only a seed. Match gameplay and event order
    // every tick, excluding unrelated session IDs and presentation clocks.
    FVigilSim A, B;
    Open(A, 4, 4, TEXT("drowned")); Open(B, 4, 4, TEXT("drowned"));
    bool Same = true;
    int32 Hits = 0;
    for (int32 Tick = 1; Tick <= 900 && Same; ++Tick)
    {
        for (auto* S : {&A, &B})
        {
            S->Events.Reset();
            for (const auto& P : S->Bodies)
                if (P.IsHero()) S->Input(P.Id, VigilBot::Command(*S, P.Id));
            S->Step();
        }
        Hits += CountEvents(A, TEXT("hit"));
        Same = A.Tick == Tick && A.Tick == B.Tick && A.Phase == B.Phase && A.Wave == B.Wave &&
            A.EnemiesLeft == B.EnemiesLeft && A.Bodies.Num() == B.Bodies.Num() && A.Events.Num() == B.Events.Num() &&
            A.Shots.Num() == B.Shots.Num() && A.Fields.Num() == B.Fields.Num() && A.Warnings.Num() == B.Warnings.Num();
        for (int32 I = 0; Same && I < A.Bodies.Num(); ++I)
        {
            const auto& L = A.Bodies[I];
            const auto& R = B.Bodies[I];
            Same = L.Id == R.Id && L.Kind == R.Kind && L.Action == R.Action && L.ActionTick == R.ActionTick &&
                L.X == R.X && L.Z == R.Z && L.Hp == R.Hp && L.Stamina == R.Stamina && L.Fervour == R.Fervour &&
                L.Experience == R.Experience && L.Conditions == R.Conditions && L.Input.Buttons == R.Input.Buttons;
        }
        for (int32 I = 0; Same && I < A.Events.Num(); ++I)
        {
            const auto& L = A.Events[I];
            const auto& R = B.Events[I];
            Same = L.Type == R.Type && L.By == R.By && L.Target == R.Target && L.Move == R.Move &&
                L.Damage == R.Damage && L.Power == R.Power;
        }
    }
    Check.Test(Same && Hits > 0, TEXT("Seeded four-player replay matches state and event order tick by tick"),
        FString::Printf(TEXT("seed=41  tick=%d  contacts=%d"), A.Tick, Hits));
}
