// The actual game-thread director and audio-thread allocator are exercised
// together. Check both timing and the absence of sounds after cancellation.
namespace Armaments
{
void Grips()
{
    static constexpr FName Heroes[]={"martim","toxotes","kandelaptes"};
    static constexpr FName Sets[]={"mattock","crossbow","codex"};
    static constexpr FName Checks[]={"mattock_check","stock_strike","folio_check"};
    static constexpr const char* Edge[]={"mattock_haft","bolt_stock","codex_clasp"};
    static constexpr const char* Old[]={"spear_edge","arrow_wood","staff_wick"};
    for (int I=0; I<3; ++I)
    {
        for (int J=-1; J<3; ++J)
        {
            FVigilBody B;
            B.Kind=Heroes[I]; B.Build.WeaponSet=J<0 ? "" : Sets[J];
            const EGrip Expected=I==J ? static_cast<EGrip>(I+1) : EGrip::Original;
            Require(GripOf(&B)==Expected,"mismatched set changed a grip");
            B.Kind="echo"; B.EchoOf=Heroes[I];
            Require(GripOf(&B)==Expected,"Echo lost its borrowed grip");
        }
        for (bool Perfect : {false,true})
        {
            FScene S;
            Equip(S,Heroes[I],Sets[I],"bronze_sentinel",1.3f);
            auto& M=*S.M;
            S.Move(1,"guard"); S.Advance();
            Require(Playing(M,Edge[I]) && !Playing(M,"staff_tap") && !Playing(M,"nock"),"unchanged guard");
            for (int T=1; T<=6; ++T) S.Advance();
            Require(CopiesOf(M,Edge[I])<=1,"repeating guard");
            // A crossbow can brace but cannot guard. Its close action
            // still needs its own guarded-input contact.
            if (I!=1)
            {
                S.Hit("sweep","bronze",Perfect ? "perfect" : "guarded",2,1);
                S.Advance();
                auto* V=Playing(M,Perfect ? "perfect_guard" : I ? "hit_glass_heavy" : "guard");
                Require(V && (!Perfect || V->Cue.Accent==EAccent::Perfect),"parry or guard lost");
            }
            for (int T=0; T<32; ++T) S.Advance();
            S.Move(1,Checks[I],0,6,17); S.Swing(Checks[I]); S.Hit(Checks[I],"bronze"); S.Advance();
            Require(Playing(M,Edge[I]) && Playing(M,"contact_light") && Playing(M,"hit_bronze_light") &&
                    !Playing(M,Old[I]),"incorrect close check colour or surface");
            for (int T=0; T<32; ++T) S.Advance();
            S.Hit("execute","bronze","execution"); S.Advance();
            Require(Playing(M,"execution") && !Playing(M,Old[I]) &&
                    Playing(M,I==0 ? "mattock_toe" : I==1 ? "bolt_socket" : "codex_shatter"),"wrong execution");
        }
    }
    std::cout<<"Grips: 24 hero/Echo pairings, three close checks, two guards, perfects and executions passed\n";
}

void Slab()
{
    FScene S;
    Equip(S,"martim","mattock","practice_post",1.65f);
    S.Move(1,"mattock_heavy",7,7,31);
    auto& M=*S.M;
    S.F.Bodies[0].FrozenUntil=3;
    for (int T=0; T<7; ++T)
    {
        S.Advance();
        Require(bool(Playing(M,"mattock_arc"))==(T>=3) && !Playing(M,"mattock_bed"),"arc during freeze or early slab");
    }
    S.Swing("mattock_heavy","heavy"); Floor(S,1); Floor(S,1);
    S.F.Events[1].X=1.12f; S.F.Events[1].Z=-.26f;
    S.Advance();
    const auto* V=Playing(M,"mattock_bed");
    Require(V && V->Start==7*Quantum && V->Cue.At.X==1.12f && V->Cue.At.Z==-.26f &&
            CopiesOf(M,"mattock_arc")==1 && CopiesOf(M,"mattock_bed")==1 &&
            !Playing(M,"contact_heavy") && !Playing(M,"mattock_toe"),"invented body or wrong slab");
    for (int I=0; I<12; ++I) S.Advance();
    Require(!Playing(M,"miss"),"slab and miss doubled");
    S.Swing("mattock_2"); S.Hit("mattock_2","wood"); S.Advance();
    Require(Playing(M,"hit_wood_light") && Playing(M,"mattock_toe") && !Playing(M,"spear_edge"),"missing post layer");
    FScene Abort;
    Equip(Abort,"martim","mattock","practice_post",1.65f);
    Abort.Move(1,"mattock_heavy",30,7,31); Abort.Advance();
    Abort.Move(1,"hit"); for (int I=0; I<40; ++I) Abort.Advance();
    Require(!Playing(*Abort.M,"mattock_arc") && !Playing(*Abort.M,"mattock_bed"),"cancelled floor blow");
    std::cout<<"Mattock: freeze, seven-tick heavy, column-shortened contact, cancellation and independent post passed\n";
}

void Reload()
{
    struct FCycle { const char* Move; int W,A,R; };
    const FCycle Cases[]={{"bolt_1",12,2,34},{"bolt_2",11,2,33},{"bolt_3",15,2,36},
                          {"quarrel",24,3,42},{"quarrel",7,3,42},{"pinning_roll",27,2,34}};
    for (const auto& C : Cases)
    {
        FScene S;
        Equip(S,"toxotes","crossbow","practice_post",7);
        auto& M=*S.M;
        S.Move(1,C.Move,C.W,C.A,C.R);
        const int Catch=C.W+C.A+C.R/2;
        for (int T=0; T<=Catch+14; ++T)
        {
            if (T==C.W)
            {
                Launch(S,1,C.Move,"bolt",C.W==7 ? 1.f : 0.f);
                Launch(S,1,C.Move,"bolt"); // replayed release in one presentation packet
            }
            if (T==C.W+6) { S.Hit(C.Move,"wood"); Land(S,C.Move,"bolt","wood"); }
            if (T==Catch) { Latch(S); Latch(S); }
            S.Advance();
            if (T==C.W)
            {
                auto* V=Playing(M,"bolt_throw");
                Require(V && V->Cue.Accent==EAccent::Release && V->Start==C.W*Quantum &&
                        CopiesOf(M,"bolt_throw")==1 && !Playing(M,"bow_horn") && !Playing(M,"bow_release") &&
                        !Playing(M,"whoosh_light") && !Playing(M,"nock"),"double or mistimed bolt");
            }
            if (T==C.W+6)
                Require(Playing(M,"hit_wood_arrow") && CopiesOf(M,"bolt_socket")==1 &&
                        !Playing(M,"arrow_wood"),"bolt landed twice");
            auto Last=[&](const char* Key){return M.LastStart[M.Bank.Find(Key)];};
            const int Wind=C.W+C.A+2;
            Require(T<Wind ? Last("bolt_crank")<0 : Last("bolt_crank")==Wind*Quantum,"crank timing");
            Require(T<Catch ? Last("bolt_latch")<0 : Last("bolt_latch")==Catch*Quantum,"latch timing");
            if (T==Catch) Require(CopiesOf(M,"bolt_latch")==1,"duplicate latch");
        }
    }
    FScene Abort;
    Equip(Abort,"toxotes","crossbow","practice_post",5);
    Abort.Move(1,"bolt_1",0,2,34); Launch(Abort,1,"bolt_1","bolt"); Abort.Advance();
    Abort.Move(1,"dodge"); for (int I=0; I<25; ++I) Abort.Advance();
    auto& M=*Abort.M;
    Require(M.LastStart[M.Bank.Find("bolt_crank")]<0 && M.LastStart[M.Bank.Find("bolt_latch")]<0,
            "cancelled reload cocked itself");
    std::cout<<"Windlass: six releases and catches on actual ticks, duplicate packets, hits and cancellation passed\n";
}


void Leaves()
{
    FScene S;
    Equip(S,"kandelaptes","codex","marble_mourner",5);
    auto& M=*S.M;
    S.Move(1,"glyph_1",13,3,16);
    for (int T=0; T<13; ++T) S.Advance();
    Require(CopiesOf(M,"codex_trace")==1 && !Playing(M,"fire_gather") &&
            M.LastStart[M.Bank.Find("codex_turn")]==0,"trace lost its page");
    Launch(S,1,"glyph_1","glass_script"); S.Advance();
    auto* Cast=Playing(M,"codex_cast");
    Require(Cast && Cast->Start==13*Quantum && !Playing(M,"staff_wick") && !Playing(M,"whoosh_light"),"double cast");
    S.Move(1,"folio_check",0,6,17); S.Swing("folio_check"); S.Advance();
    S.Hit("glyph_1","marble"); Land(S,"glyph_1","glass_script","marble"); S.Advance();
    Require(CopiesOf(M,"codex_shatter")==1 && !Playing(M,"fleck_marble"),"script double-landed on the mourner");
    for (int T=0; T<8; ++T) S.Advance();
    Require(Playing(M,"miss") && !Playing(M,"codex_trace"),"old glyph confirmed a newer miss or sustained a trace");
    S.Move(1,"illuminate",14,1,23); S.Emit("skill",1).Move="illuminate"; S.Advance();
    S.Move(1,"hit"); for (int T=0; T<48; ++T) S.Advance();
    Require(M.LastStart[M.Bank.Find("codex_mark")]<0 && M.LastStart[M.Bank.Find("codex_ignite")]<0,
            "refunded page caught fire");
    const auto Before=M.Clock;
    Page(S,1,-4,-2);
    for (int T=0; T<30; ++T)
    {
        S.Advance();
        Require(M.LastStart[M.Bank.Find("codex_mark")]==Before && !Playing(M,"codex_ignite"),"page replay or early fire");
    }
    Ignite(S,1);
    for (int T=0; T<12; ++T) S.Hit("illuminate","wood","light",1,2,false,false,"fire");
    S.Advance();
    const auto* Fire=Playing(M,"codex_ignite");
    Require(Fire && Fire->Start==Before+24000 && Fire->Cue.At.X==-4 &&
            CopiesOf(M,"hit_wood_fire")==1 && !Playing(M,"staff_wick"),"bad fire clock or repeated burst");
    for (int Count : {5,8})
    {
        FScene Return;
        Equip(Return,"kandelaptes","codex","echo",2);
        auto& R=*Return.M;
        Fan(Return,Count); Fan(Return,3,"clear_pane"); Return.Hit("lunge","bronze","perfect",2,1);
        Return.Advance();
        auto* V=Playing(R,"codex_shatter");
        Require(V && V->Start==Frames(.076f) && CopiesOf(R,"codex_shatter")==1 &&
                Playing(R,"perfect_guard") && Playing(R,"perfect_guard")->Start==0 &&
                CopiesOf(R,"hit_glass_light")==2,"ward masked or duplicated Clear Pane");
    }
    std::cout<<"Codex: turn, trace, piercing shot, miss, refund, 24000-frame ignition, five/eight shards and Clear Pane passed\n";
}

void Company()
{
    FScene S;
    Equip(S,"toxotes","crossbow","echo",5);
    auto& E=S.F.Bodies[1];
    E.EchoOf="toxotes"; E.Build.WeaponSet="crossbow"; E.X=2.1f;
    auto& M=*S.M;
    S.Move(2,"bolt_1",51,2,42); S.Tell(2,"bolt_1");
    for (int T=0; T<51; ++T) S.Advance();
    Require(M.LastStart[M.Bank.Find("bolt_throw")]<0 && M.LastStart[M.Bank.Find("warn_echo")]>=0,
            "Echo shot arrived before warning ended");
    S.Move(1,"bolt_1",0,2,34); Launch(S,1,"bolt_1","bolt"); Launch(S,2,"bolt_1","bolt"); S.Advance();
    Require(CopiesOf(M,"bolt_throw")==2,"remote bolt masked local hands");
    bool Spatial=false,Local=false;
    for (int I=0; I<M.Live; ++I)
    {
        auto& V=M.Playing[I];
        if (V.Cue.Key!=M.Bank.Find("bolt_throw")) continue;
        if (V.Cue.At.Spatial) Spatial=V.Cue.At.X==2.1f && std::abs(V.Cue.At.Z+4.1f)<.001f;
        else Local=true;
    }
    Require(Spatial && Local,"remote muzzle or close release moved");
    for (int T=52; T<=74; ++T)
    {
        if (T==70) Latch(S);
        if (T==74) Latch(S,2);
        S.Advance();
    }
    Require(CopiesOf(M,"bolt_latch")==2,"Echo recovery borrowed the local clock");
    FScene Crowd;
    Equip(Crowd,"kandelaptes","codex","echo",2);
    auto& R=*Crowd.M;
    Crowd.F.Bodies[1].EchoOf="kandelaptes";
    Crowd.F.Bodies[1].Build.WeaponSet="codex";
    for (int T=0; T<MaxRequests; ++T) Crowd.Emit("dodge",1);
    Fan(Crowd,8); Crowd.Hit("lunge","bronze","perfect",2,1); Crowd.Tell(2,"illuminate",true);
    Crowd.Advance();
    Require(Playing(R,"danger") && Playing(R,"perfect_guard") && Playing(R,"warn_echo"),"crowd hid red page or parry");
    std::cout<<"Echo: warning, remote muzzle, independent catches, saturated frame, parry and red page passed\n";
}

void Quiet()
{
    FScene A,B;
    for (auto* S : {&A,&B})
    {
        Equip(*S,"kandelaptes","codex","echo",2);
        S->Add("toxotes",3,-3).Build.WeaponSet="crossbow";
        S->Add("martim",-5,-2).Build.WeaponSet="mattock";
        S->F.Effects=0;
    }
    for (int T=0; T<235; ++T)
    {
        if (T==5) { A.Move(1,"charge"); A.Move(3,"bolt_1",12,2,34); A.Move(4,"mattock_3",22,11,23); }
        if (T==17) Launch(A,3,"bolt_1","bolt");
        if (T==27) { A.Swing("mattock_3","heavy",4); A.Hit("mattock_3","glass","heavy",4,2); }
        if (T==36) Latch(A,3);
        if (T==62) { A.F.Bodies[0].Charge=1; A.Move(1,"palimpsest",7,4,30); }
        if (T==69) Launch(A,1,"palimpsest","glass_script",1);
        if (T==92) { Fan(A,8); A.Hit("lunge","bronze","perfect",2,1); }
        if (T==108) { Page(A,1,-3,-1); A.Tell(2,"illuminate",true); }
        if (T==138) Ignite(A,1);
        A.Advance(); B.Advance();
        Require(std::equal(A.Stereo,A.Stereo+2*Quantum,B.Stereo),"muted weapons changed the running score");
    }
    A.F.Effects=1; A.Advance();
    Require(!Playing(*A.M,"codex_ignite") && !Playing(*A.M,"bolt_latch"),"unmute replayed spent attacks");
    std::cout<<"Muted armaments matched music and room sample-exactly through 235 ticks, no replay on unmute\n";
}
}

void VerifyArmaments()
{
    Armaments::Grips();
    Armaments::Slab();
    Armaments::Reload();
    Armaments::Leaves();
    Armaments::Company();
    Armaments::Quiet();
}
