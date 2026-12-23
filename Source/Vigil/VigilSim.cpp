#include "VigilSim.h"
#include "VigilArena.h"
#include "VigilCombat.h"
#include "VigilEnemies.h"

bool FVigilSim::Blocked(float AX,float AZ,float BX,float BZ) const
{
    return VigilArena::Blocked(*this,AX,AZ,BX,BZ);
}
bool FVigilSim::Place(float& X,float& Z,float R) const
{
    return VigilArena::Place(*this,X,Z,R);
}
bool FVigilSim::Move(FVigilBody& Body,float Dx,float Dz) const
{
    // The timber base is bolted down. Keep normal player separation and
    // obstacle collision, even when a dash or shove reaches the post.
    if (!Practice.IsNone() && Body.Kind==TEXT("practice_post")) return true;
    // Subdivide displacements so a strong knockback cannot skip a column.
    const int32 N=FMath::Clamp(FMath::CeilToInt(FMath::Sqrt(Dx*Dx+Dz*Dz)/.3f),1,160);
    bool Hit=false;
    for (int32 I=0;I<N;++I)
    {
        // Only the original floor geometry is safe for the pier shortcut.
        // Keep general collision for the chariot and temporary columns.
        float X=Body.X,Z=Body.Z;
        if (Body.Radius<=1.25f && VigilArena::SlidePier(X,Z,Body.Radius,Dx/N,Dz/N) &&
            !Fields.ContainsByPredicate([this](const FVigilField& F){return F.Kind==TEXT("column") && Tick<F.Until;}))
        {
            Body.X=X; Body.Z=Z;
            Hit=true;
            continue;
        }
        Body.X+=Dx/N; Body.Z+=Dz/N;
        Hit|=Place(Body.X,Body.Z,Body.Radius);
    }
    return Hit;
}

FVigilEvent& FVigilSim::Emit(FName Type,int32 By,int32 Target)
{
    FVigilEvent& E=Events.AddDefaulted_GetRef();
    E.Tick=Tick; E.Type=Type; E.By=By; E.Target=Target;
    E.Watch=Watch; E.Wave=Wave; E.Boss=Boss;
    if (const FVigilBody* B=Find(Target ? Target : By))
    {
        E.X=B->X; E.Z=B->Z; E.Y=B->Y; E.Yaw=B->Yaw; E.Kind=B->Kind; E.Id=B->Id;
    }
    return E;
}

void FVigilSim::Reset(int32 Seed,FName NewState,FName NewDifficulty,bool IsOnline)
{
    *this=FVigilSim();
    Rng.Initialize(Seed);
    OriginalSeed=uint32(Seed);
    Bodies.Reserve(128); Events.Reserve(128); Shots.Reserve(64); Fields.Reserve(64); Warnings.Reserve(48);
    Phase=TEXT("waiting"); Online=IsOnline;
    State=(NewState==TEXT("drowned") || NewState==TEXT("burning")) ? NewState : FName(TEXT("gilded"));
    Difficulty=(NewDifficulty==TEXT("dusk") || NewDifficulty==TEXT("midnight") || NewDifficulty==TEXT("eclipse"))
        ? NewDifficulty : FName(TEXT("lamplight"));
    NightId=FGuid::NewGuid().ToString(EGuidFormats::Digits);
    UpdateRewards();
}

int32 FVigilSim::Party() const
{
    int32 Count=0;
    for (const FVigilBody& B:Bodies) if (B.IsHero() && !B.Out && !B.RungOut) ++Count;
    return Count;
}

float FVigilSim::HealthScale(bool IsBoss) const
{
    const float Base=Difficulty==TEXT("eclipse") ? 1.5f : Difficulty==TEXT("midnight") ? 1.25f :
        Difficulty==TEXT("dusk") ? 1.f : .85f;
    return Base*(1.f+FMath::Max(Playing-1,0)*(IsBoss ? 1.2f : .12f));
}

float FVigilSim::SpawnHealth(float Base,bool IsBoss) const
{
    if (!Original) return FMath::RoundToFloat(Base*HealthScale(IsBoss));
    // The order and precision matter at half points. Midnight with four
    // players, for example, gives an oarsman 93 HP in the first build.
    const double Scale=Difficulty==TEXT("eclipse") ? 1.5 : Difficulty==TEXT("midnight") ? 1.25 :
        Difficulty==TEXT("dusk") ? 1.0 : .85;
    return float(int32(Base*Scale*(1.0+(Playing-1)*(IsBoss ? 1.2 : .12))+.5));
}

float FVigilSim::DamageScale() const
{
    return Difficulty==TEXT("eclipse") ? 1.4f : Difficulty==TEXT("midnight") ? 1.2f :
           Difficulty==TEXT("dusk") ? 1.f : .75f;
}

FVigilBody& FVigilSim::AddHero(const FVigilBuild& Build,const FString& Name)
{
    const int32 Count=Party();
    static constexpr float Xs[]={0.f,1.4f,-1.4f,2.8f};
    FVigilBody& P=Bodies.AddDefaulted_GetRef();
    P.Id=Next++; P.Kind=Vigil::Hero(Build.Hero) ? Build.Hero : FName(TEXT("martim"));
    P.Build=Build; P.Build.Hero=P.Kind; P.Name=Name.Left(24);
    // A night borrows the original weapon at the equipped grade. The host
    // never changes a local profile or asks a guest to buy the old weapon.
    if (Original) P.Build.WeaponSet=NAME_None;
    P.Gear=Build.Gear; P.Tier=Build.Tier;
    VigilCombat::InitHero(P);
    P.PrevYaw=P.Yaw=P.Input.Aim=UE_PI;
    P.PrevX=P.X=Original ? Count*1.4f : Xs[Count%4]; P.PrevZ=P.Z=16;
    if (!Host) Host=P.Id;
    if (!LocalId) LocalId=P.Id;
    if (Phase==TEXT("choice") || Phase==TEXT("boon")) P.Picked=TEXT("joined");
    const int32 NewId=P.Id;
    // An early invitation must not grant a free wave or duplicate its XP.
    if (Watch==1 && WaveIndex==1 && Phase==TEXT("wave") && Count+1>Playing)
    {
        int32 Joined=Count+1;
        if (Original) for (const auto& Hero:Bodies) if (Hero.IsHero() && Hero.DownUntil) --Joined;
        if (Joined<=Playing) return *Find(NewId);
        const int32 More=Budget(1,Joined)-Budget(1,Playing);
        Playing=Joined;
        for (auto& Other:Bodies) if (Other.Live() && Other.Kind==TEXT("drowned_oarsman"))
        {
            const float Updated=SpawnHealth(55.f,false);
            Other.Hp+=Updated-Other.MaxHp; Other.MaxHp=Updated;
        }
        Pools[1].Cost+=More;
        for (int32 I=0;I<More;++I) Queue.Add(FEntry{TEXT("drowned_oarsman"),1});
        Fill();
    }
    return *Find(NewId);
}

void FVigilSim::RemoveHero(int32 Id)
{
    Bodies.RemoveAll([Id](const FVigilBody& B){return B.IsHero() && B.Id==Id;});
    if (Host==Id)
    {
        Host=0;
        for (const auto& B:Bodies) if (B.IsHero() && !B.RungOut && !B.Out) { Host=B.Id; break; }
    }
}

FVigilBody& FVigilSim::Spawn(FName Kind,float X,float Z,int32 Variant)
{
    FVigilBody& B=Bodies.AddDefaulted_GetRef();
    B.Kind=Kind; B.Id=Next++; B.SpawnWave=Wave; B.SpawnTick=Tick; B.Variant=Variant;
    VigilEnemies::Init(B);
    B.Hp=B.MaxHp=SpawnHealth(B.MaxHp,B.IsBoss());
    if (B.IsBoss())
    {
        B.MaxStagger*=1.f+.5f*(Playing-1);
        if (!Original && Difficulty==TEXT("eclipse")) B.Phases=3;
    }
    else if (Oaths.Contains(TEXT("stone_nerves")) && Kind!=TEXT("practice_post")) B.MaxStagger*=1.2f;
    if (!Original && Kind==TEXT("bronze_sentinel") && (Difficulty==TEXT("midnight") || Difficulty==TEXT("eclipse")))
    {
        const FName Traits[]={TEXT("oiled"),TEXT("hollow"),TEXT("twinned")};
        B.Trait=Traits[Rng.RandRange(0,2)];
    }
    Place(X,Z,B.Radius);
    B.PrevX=B.X=X; B.PrevZ=B.Z=Z;
    for (const auto& P:Bodies) if (P.IsHero() && P.Live())
    {
        B.Yaw=FMath::Atan2(P.X-X,P.Z-Z); break;
    }
    B.Act(Tick,TEXT("spawn"),State==TEXT("drowned") ? 120 : 60);
    B.Enemy.Ready=Tick+B.Duration()+(Kind==TEXT("gilt_hound") ? 63 : 0);
    Emit(TEXT("spawn"),B.Id);
    return B;
}

void FVigilSim::Input(int32 Id,const FVigilInput& Command)
{
    if (!Fighting() || Paused) return;
    FVigilBody* P=Find(Id);
    if (!P || !P->IsHero() || !P->Live()) return;
    VigilCombat::Input(*this,*P,Command);
}

void FVigilSim::Start(int32 FirstWatch,bool BossOnly)
{
    if (Phase!=TEXT("waiting") || Party()<1) return;
    if (Original) Bellfounder=Sounding=Hour=Keeper=false;
    Watch=FMath::Clamp(FirstWatch,1,Original ? 9 : 12);
    TestBoss=BossOnly && (Watch%3)==0;
    BeginWatch();
}

void FVigilSim::BeginWatch()
{
    Queue.Reset(); Fields.Reset(); Shots.Reset(); Warnings.Reset();
    if (!Original || TestBoss) Playing=FMath::Max(1,Party());
    for (auto& P:Pools) P=FPool();
    WaveIndex=TestBoss ? 1 : 0;
    Earned=0; HazardTicks=0; Flood=0; EnemiesLeft=0;
    Waves=(Watch%3==0 ? 2 : 3);
    OathOffers.Reset();
    if (Oaths.Contains(TEXT("short_wick"))) Lamps&=~0x249;
    for (auto& P:Bodies) if (P.IsHero())
    {
        P.Flasks=FMath::Min(P.Flasks,Oaths.Contains(TEXT("dry_throat"))?2:3);
        if (!P.Out && !P.RungOut && Oaths.Contains(TEXT("lamp_tithe")))
            P.Fervour=FMath::Max(0.f,P.Fervour-(LegacyDraft ? 15.f : 20.f));
        P.Vote=P.Picked=NAME_None; P.Offers.Reset(); P.Input=FVigilInput(); P.Input.Aim=P.Yaw;
    }
    Breath();
    UpdateRewards();
    Emit(TEXT("watchStart")).Boss=(Watch%3==0);
}

void FVigilSim::Breath()
{
    Phase=TEXT("breath"); Until=Tick+180; NextWave=0;
    Wave=WaveIndex+1; Boss=(Waves==2 && Wave==2);
    VigilCombat::Calm(*this);
}

int32 FVigilSim::Budget(int32 Index,int32 Members) const
{
    const int32 Base=6+(Watch-1)*3+(Index-1)*2;
    if (Original)
        return int32(Base*(1.0+.55*(Members-1))*(State==TEXT("drowned") ? 1.1 : 1.0)*
            (Oaths.Contains(TEXT("full_benches")) ? 1.3 : 1.0)+.5);
    const float Scale=(1.f+.55f*FMath::Max(Members-1,0))*(State==TEXT("drowned")?1.1f:1.f)*
        (Oaths.Contains(TEXT("full_benches"))?1.3f:1.f);
    return FMath::RoundToInt(Base*Scale);
}

void FVigilSim::BeginWave()
{
    if (!WaveIndex)
    {
        Playing=Party();
        if (Original) for (const auto& P:Bodies) if (P.IsHero() && P.DownUntil) --Playing;
        Playing=FMath::Max(1,Playing);
    }
    Phase=TEXT("wave"); Wave=++WaveIndex; WaveStart=Tick; Until=NextWave=0;
    // Overlap is only applied to ordinary Watches. Keep the full 180-tick
    // warning in Step and never drop a boss on top of the preceding wave.
    Deadline=Tick+(Oaths.Contains(TEXT("quickening")) ? (LegacyDraft ? 2700 : 1800) : 3600);
    Boss=(Waves==2 && Wave==2);
    Emit(TEXT("waveStart"));
    FPool& Pool=Pools[Wave];
    if (Boss)
    {
        const FName Kind=Original ? TEXT("chain_warden") :
            Watch==3 ? (Bellfounder ? TEXT("bellfounder") : TEXT("chain_warden")) :
            Watch==6 ? (Sounding ? TEXT("sounder") : TEXT("porphyry_empress")) :
            Watch==9 ? (Hour ? TEXT("horologist") : TEXT("quadriga")) : (Keeper ? TEXT("keeper") : TEXT("echo"));
        if (Kind==TEXT("echo"))
        {
            for (const auto& P:Bodies)
                if (P.IsHero() && !P.RungOut && !P.Out) Queue.Add(FEntry{Kind,Wave,P.Id});
        }
        else Queue.Add(FEntry{Kind,Wave});
        Pool.Cost=Queue.Num();
        // A single escort of four for the whole encounter, even when four
        // individual reflections answer. Share the existing boss XP pool.
        if (Practice.IsNone() && Oaths.Contains(TEXT("honour_guard")))
        {
            for (int32 I=1;I<=4;++I)
                Queue.Add(FEntry{TEXT("drowned_oarsman"),Wave,0,I});
            Pool.Cost+=4*VigilEnemies::Cost(TEXT("drowned_oarsman"));
        }
        if (Practice.IsNone()) { Pool.XP=400; Earned+=120; }
    }
    else
    {
        const bool Captain=(Wave==1 && Oaths.Contains(TEXT("two_captains")));
        const int32 Extra=Captain ? VigilEnemies::Cost(TEXT("bronze_sentinel")) : 0;
        int32 Remaining=Budget(Wave,Playing);
        const int32 Base=Budget(Wave,1)+Extra;
        Earned+=Base*4;
        Pool.Cost=Remaining+Extra; Pool.XP=Base*10;
        Pool.Rise=Oaths.Contains(TEXT("second_breath"));
        if (Captain) Queue.Add(FEntry{TEXT("bronze_sentinel"),Wave});
        // Reinforcements share the existing XP and loot budget. Count their
        // cost in the divisor so the last ordinary kill still pays its share.
        if (Wave==1 && Oaths.Contains(TEXT("twin_hounds")))
        {
            for (int32 I=0;I<2;++I) Queue.Add(FEntry{TEXT("gilt_hound"),Wave});
            Pool.Cost+=2*VigilEnemies::Cost(TEXT("gilt_hound"));
        }
        if (Wave==1 && Oaths.Contains(TEXT("long_draw")))
        {
            Queue.Add(FEntry{TEXT("cinder_archer"),Wave});
            Pool.Cost+=VigilEnemies::Cost(TEXT("cinder_archer"));
        }
        TArray<FName,TInlineAllocator<12>> Kinds;
        Kinds.Add(TEXT("drowned_oarsman"));
        if (Wave>1 || Watch>1)
        {
            Kinds.Add(TEXT("cinder_archer")); Kinds.Add(TEXT("gilt_hound")); Kinds.Add(TEXT("drowned_oarsman"));
        }
        if (Wave==3 || Watch>1) Kinds.Add(TEXT("bronze_sentinel"));
        if (!Original && Watch>=2) Kinds.Add(TEXT("lamp_moth"));
        if (!Original && Watch>=4) Kinds.Add(TEXT("marble_mourner"));
        int32 Archers=0, Moths=0, Mourners=0;
        while (Remaining>0)
        {
            FName Kind=Kinds[Original ? int32(Roll()*Kinds.Num()) : Rng.RandRange(0,Kinds.Num()-1)];
            if (VigilEnemies::Cost(Kind)>Remaining ||
                (Kind==TEXT("cinder_archer") && Archers>=2) || (Kind==TEXT("lamp_moth") && Moths>=1) ||
                (Kind==TEXT("marble_mourner") && Mourners>=2))
                Kind=TEXT("drowned_oarsman");
            Archers+=Kind==TEXT("cinder_archer"); Moths+=Kind==TEXT("lamp_moth"); Mourners+=Kind==TEXT("marble_mourner");
            Queue.Add(FEntry{Kind,Wave});
            Remaining-=FMath::Max(1,VigilEnemies::Cost(Kind));
        }
    }
    Fill();
}

// Each boss enters first, with the same place and health as an unguarded
// encounter. Place the escort on its flanks without consuming random draws.
static bool EscortPoint(const FVigilSim& S, int32 Slot, float Radius, float& X, float& Z)
{
    TArray<const FVigilBody*,TInlineAllocator<4>> Leaders;
    for (const auto& B:S.Bodies)
        if (B.Live() && B.IsBoss() && B.SpawnWave==S.Wave) Leaders.Add(&B);
    if (Leaders.IsEmpty()) return false;
    const int32 Leader=(Slot-1)%Leaders.Num();
    const auto& Lead=*Leaders[Leader];
    const int32 Row=(Slot-1)/Leaders.Num();
    const float Side=(Row+Leader)%2 ? 1.f : -1.f;
    // Rise on the same green river in two pairs. Leave room for the
    // Quadriga's wheels and muzzles, which extend well beyond its axle.
    const float Base=(Lead.Kind==TEXT("quadriga") ? 5.4f : 2.8f) + (Row/2)*1.9f;
    const float Flank=Lead.X+Side*Base;
    float Best=BIG_NUMBER;
    // A reflection may rise against a pier with a fighter blocking the
    // opposite bank. Prefer the nearest clear spot on any of the rivers.
    for (float River:VigilArena::Rivers)
        for (int32 I=-1;I<=56;++I)
        {
            float PX=I<0 ? Flank : .5f*I-14.f, PZ=River;
            const float D2=FMath::Square(PX-Lead.X)+FMath::Square(PZ-Lead.Z);
            // On a crowded bank stay near the leader instead of taking a
            // nominal flank on the far side of the player formation.
            const float Error=FMath::Square(PX-Flank)+FMath::Square(PZ-Lead.Z)+
                8.f*FMath::Max(0.f,D2-81.f);
            if (Error>=Best) continue;
            if (S.Place(PX,PZ,Radius+.1f) || S.Blocked(Lead.X,Lead.Z,PX,PZ)) continue;
            bool Clear=true;
            for (const auto& Other:S.Bodies)
            {
                if (!Other.Live() && !Other.DownUntil) continue;
                const float Margin=Other.IsHero() ? 4.f : Other.Kind==TEXT("quadriga") ? 2.8f : .65f;
                if (FMath::Square(PX-Other.X)+FMath::Square(PZ-Other.Z) <
                    FMath::Square(Radius+Other.Radius+Margin)) { Clear=false; break; }
            }
            if (Clear)
            {
                X=PX; Z=PZ; Best=Error;
                if (Best==0.f) return true;
            }
        }
    return Best<BIG_NUMBER;
}

void FVigilSim::SpawnNext()
{
    const FEntry Entry=Queue[0];
    Queue.RemoveAt(0,1,EAllowShrinking::No);
    if (Practice==TEXT("keeper") && Entry.Kind==Practice)
    {
        // Face the low lamp over the west aisle, with the full retreat clear.
        FVigilBody& B=Spawn(Entry.Kind,-8.9f,-5);
        B.Yaw=-UE_PI*.5f;
        B.SpawnWave=Entry.Wave;
        return;
    }
    if ((Practice==TEXT("bellfounder") || Practice==TEXT("sounder") || Practice==TEXT("horologist")) && Entry.Kind==Practice)
    {
        // Show the full warning down the centre aisle.
        Spawn(Entry.Kind,0,-5).SpawnWave=Entry.Wave;
        return;
    }
    FVigilBody Template; Template.Kind=Entry.Kind;
    VigilEnemies::Init(Template);
    float X=0,Z=0,Best=-BIG_NUMBER;
    if (Entry.Escort && EscortPoint(*this,Entry.Escort,Template.Radius,X,Z))
    {
        Spawn(Entry.Kind,X,Z).SpawnWave=Entry.Wave;
        return;
    }
    // Choose a clear river. After a crowded roll, keep the safest candidate.
    for (int32 Attempt=0;Attempt<64;++Attempt)
    {
        float PX=Template.IsBoss() && !Entry.Mirror ? 0.f :
            Original ? float((Roll()*2.-1.)*10.) : Rng.FRandRange(-10.f,10.f);
        float PZ=VigilArena::Rivers[Original ? int32(Roll()*4) : Rng.RandRange(0,3)];
        Place(PX,PZ,Template.Radius);
        float Margin=100.f;
        for (const auto& Other:Bodies) if (Other.Live())
            Margin=FMath::Min(Margin,FMath::Sqrt(FMath::Square(PX-Other.X)+FMath::Square(PZ-Other.Z))
                -Template.Radius-Other.Radius-(Other.IsHero()?4.f:.1f));
        if (Original || Margin>Best) { Best=Margin; X=PX; Z=PZ; }
        if (Best>0.f) break;
    }
    FVigilBody& B=Spawn(Entry.Kind,X,Z);
    B.SpawnWave=Entry.Wave;
    if (Entry.Mirror) if (const auto* P=Find(Entry.Mirror))
    {
        B.Enemy.Owner=P->Id; B.EchoOf=P->Kind; B.Boons=P->Boons;
        B.Gear=P->Gear; B.Tier=P->Tier; B.Build=P->Build;
        B.Hp=B.MaxHp=FMath::RoundToFloat(B.MaxHp/FMath::Max(1,Playing));
        B.MaxStagger/=1.f+.5f*(Playing-1);
    }
}

void FVigilSim::Fill()
{
    int32 Living=0;
    for (const auto& B:Bodies) Living+=!B.IsHero() && B.Live();
    while (!Queue.IsEmpty() && Living<18 && Bodies.Num()<120)
    {
        SpawnNext(); ++Living;
    }
    EnemiesLeft=Living+Queue.Num();
}

bool FVigilSim::HasEnemyFrom(int32 Index) const
{
    for (const auto& B:Bodies) if (!B.IsHero() && B.SpawnWave==Index && B.Live()) return true;
    for (const auto& Q:Queue) if (Q.Wave==Index) return true;
    return false;
}

void FVigilSim::PayEnemy(FVigilBody& B)
{
    if (B.IsHero() || B.Hp>0 || B.Paid) return;
    B.Paid=true;
    if (!B.DeathTick) B.DeathTick=Tick;
    if ((B.Kind==TEXT("porphyry_empress") && B.Variant!=0) || B.SpawnWave<1 || B.SpawnWave>3) return;
    FPool& Pool=Pools[B.SpawnWave]; Pool.Last=B.Kind;
    const int32 Cost=B.IsBoss() ? 1 : VigilEnemies::Cost(B.Kind);
    const int32 XP=Pool.Cost>0 ? FMath::Min(Pool.XP,Pool.XP*Cost/Pool.Cost) : 0;
    Pool.Cost=FMath::Max(0,Pool.Cost-Cost); Pool.XP-=XP;
    for (auto& P:Bodies) if (P.IsHero() && !P.Out && !P.RungOut) P.Experience+=XP;
}

void FVigilSim::PayDeaths()
{
    for (auto& B:Bodies) PayEnemy(B);
    for (int32 I=1;I<=WaveIndex;++I)
    {
        auto& P=Pools[I];
        if (!P.Rise || P.Last.IsNone() || HasEnemyFrom(I)) continue;
        if (Original)
        {
            // JS findLast chooses the newest body still present in the
            // enemies array. This can differ from the final killing blow.
            P.Last=NAME_None;
            for (const auto& B:Bodies) if (!B.IsHero() && B.SpawnWave==I) P.Last=B.Kind;
            if (P.Last.IsNone()) continue;
        }
        P.Rise=false;
        Queue.Add(FEntry{P.Last,I});
    }
}

void FVigilSim::Step()
{
    if (Paused || Phase==TEXT("over") || Phase==TEXT("hub")) return;
    ++Tick;
    if (Phase==TEXT("waiting")) return;
    Bodies.RemoveAll([this](const FVigilBody& B){return !B.IsHero() && B.Hp<=0 && B.Paid &&
        (Original ? Tick-B.ActionTick>=72 : Tick-B.DeathTick>=82);});
    if (Phase==TEXT("boon")) { BoonPhase(); return; }
    if (Phase==TEXT("choice")) { ChoicePhase(); return; }
    Bodies.Reserve(128);
    for (auto& B:Bodies) { B.PrevX=B.X; B.PrevZ=B.Z; B.PrevYaw=B.Yaw; }
    VigilCombat::Fields(*this);
    for (auto& B:Bodies) VigilCombat::Status(*this,B);
    // In the first night each hero acted before enemy knockback. Oil and
    // Rain therefore target the same position the player had just seen.
    for (auto& P:Bodies) if (P.IsHero() && P.Live() && P.FrozenUntil<=Tick)
    {
        if (Original) VigilCombat::ApplyPush(*this,P);
        VigilCombat::Player(*this,P);
    }
    VigilEnemies::FPendingAttacks Pending;
    if (Phase==TEXT("wave") && Practice!=TEXT("practice_post")) VigilEnemies::Step(*this,&Pending);
    for (auto& P:Bodies) if (P.IsHero() && P.Live() && P.FrozenUntil<=Tick) VigilCombat::Attack(*this,P);
    VigilEnemies::Contacts(*this,Pending);
    VigilCombat::Shots(*this);
    VigilEnemies::Separate(*this);
    bool StillStanding=false;
    for (auto& B:Bodies)
    {
        B.Vx=(B.X-B.PrevX)*Vigil::Rate; B.Vz=(B.Z-B.PrevZ)*Vigil::Rate;
        if (!B.IsHero() || B.Out || B.RungOut) continue;
        if (B.DownUntil>0)
        {
            if (Playing==1 && B.SecondWind)
            {
                if (Tick-B.DeathTick>=108) { B.SecondWind=false; VigilCombat::Revive(*this,B); }
                StillStanding=true;
            }
            else if (Tick>=B.DownUntil)
            {
                B.RungWatch=Watch;
                if (Original) B.BaseLoot=B.Banked=0;
                B.Out=true; B.DownUntil=0; B.Act(Tick,TEXT("death")); Emit(TEXT("death"),B.Id);
            }
        }
        StillStanding|=B.Live();
    }
    PayDeaths();
    if (!StillStanding)
    {
        if (Keeper)
        {
            // There is no following field step to retire a suspended
            // objective or a drop of oil after the terminal defeat.
            for (auto& B:Bodies) if (B.Kind==TEXT("keeper")) VigilEnemies::Interrupt(*this,B);
            Fields.RemoveAll([](const FVigilField& F){return F.Kind==TEXT("lost_name") ||
                F.Kind==TEXT("carried_name") || F.Kind==TEXT("keeper_oil");});
            Warnings.RemoveAll([](const FVigilWarning& W){return W.Move==TEXT("keeper_oil");});
        }
        End(TEXT("fell"));
        return;
    }
    if (Phase==TEXT("breath"))
    {
        if (Tick>=Until) BeginWave();
        return;
    }
    if (Practice==TEXT("practice_post")) return;
    Fill();
    if (!EnemiesLeft)
    {
        if (Wave==Waves) ClearWatch();
        else Breath();
    }
    else if (Waves==3 && Wave<Waves)
    {
        if (Tick>=Deadline) BeginWave();
        else if (Tick>=Deadline-180) NextWave=Deadline;
    }
}
