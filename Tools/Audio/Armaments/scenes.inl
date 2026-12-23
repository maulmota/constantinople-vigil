// Physical weapon studies. The native director sees ordinary presentation
// frames. All event times in these fixtures are measured in 60 Hz ticks.
namespace Armaments
{
void Equip(FScene& S, FName Kind, FName Set, FName Target, float Distance)
{
    auto& F=S.F;
    F.Volume=.85f; F.Watch=3;
    F.Bodies[0].Kind=Kind; F.Bodies[0].Build.WeaponSet=Set;
    S.Add(Target,0,-Distance);
}


// A full page has a field identity and expiry. The cast can be refunded
// before either exists. Hostile and friendly pages share one dry vocabulary.
void Page(FScene& S,int Who,float X,float Z)
{
    S.Swing("illuminate","light",Who);
    auto& Zone=S.F.Fields.emplace_back();
    Zone.Id=100+Who; Zone.Kind="illuminate"; Zone.X=X; Zone.Z=Z;
    Zone.Start=S.F.Tick; Zone.Until=Zone.Start+30;
}

void Ignite(FScene& S,int Who)
{
    auto& E=S.Emit("impact",Who);
    const auto& F=S.F.Fields.back();
    E.Id=F.Id; E.X=F.X; E.Z=F.Z; E.Element="fire";
    E.Material="glass"; E.Move="illuminate"; E.Radius=2.4f;
    S.F.Fields.clear();
}

void Fan(FScene& S,int Count,FName Move="glass_shard")
{
    for (int I=0; I<Count; ++I)
    {
        S.Loose("glass_shard",0);
        S.F.Events.back().Move=Move;
    }
}

void Hold(FScene& S, int T, int Start, int End)
{
    if (T==Start) S.Move(1,"charge",0,0,0);
    if (T>=Start && T<=End) S.F.Bodies[0].Charge=Unit((T-Start-11)/43.f);
}

void Floor(FScene& S,float Power)
{
    auto& E=S.Emit("impact",1);
    E.Move="mattock_heavy"; E.Material="marble"; E.Element="bronze";
    E.Z-=1.65f; E.Power=Power; E.Radius=2.2f+.6f*Power; E.Amount=14+8*Power;
}

void MattockStudy(FScene& S,int T)
{
    if (!T) Equip(S,"martim","mattock","practice_post",1.61f);
    auto& P=S.F.Bodies[0];
    auto& B=S.F.Bodies[1];
    if (T==12) S.Move(1,"mattock_1",18,9,18);
    if (T==30) S.Swing("mattock_1");
    if (T==33) S.Hit("mattock_1","wood");
    if (T==57) S.Move(1,"mattock_2",17,9,18);
    if (T==74) S.Swing("mattock_2");
    if (T==77) S.Hit("mattock_2","wood");
    if (T==101) S.Move(1,"mattock_3",22,11,23);
    if (T==123) S.Swing("mattock_3","heavy");
    if (T==127) S.Hit("mattock_3","wood","heavy");
    if (T==162) { B.Kind="bronze_sentinel"; B.Z=-1.12f; S.Move(1,"guard"); }
    if (T==173) { S.Hit("sweep","bronze","guarded",2,1); S.Move(1,"guard_hit"); }
    if (T==185) S.Move(1,"mattock_check",12,6,17);
    if (T==197) { S.Swing("mattock_check"); S.Hit("mattock_check","bronze"); }
    if (T==229) S.Move(1,"guard");
    if (T==235) { S.Hit("sweep","bronze","perfect",2,1); S.Move(1,"perfect_guard"); }
    if (T==254)
    {
        B.Kind="drowned_oarsman"; B.Z=-2.7f;
        S.Move(1,"shoulder_break",12,16,20); S.Emit("skill",1).Move="shoulder_break";
    }
    if (T==266) S.Swing("shoulder_break","heavy");
    if (T>=266 && T<=281) P.Z-=3.5f/16;
    if (T==274) S.Hit("shoulder_break","water","heavy");
    if (T>=274 && T<=298)
    {
        const float H=(T-274)/24.f;
        B.Y=2.6f*H*(1-H); B.Z=-2.7f-3*H;
    }
    S.F.Camera.X=430+100*P.Z;
    if (T==329) { B.Z=-9; S.Move(1,"mattock_heavy",30,7,31); }
    if (T==359) { S.Swing("mattock_heavy","heavy"); Floor(S,0); }
    Hold(S,T,411,482);
    if (T==482) { B.Z=P.Z-1.52f; S.Move(1,"mattock_heavy",7,7,31); }
    if (T==489)
    {
        S.Swing("mattock_heavy","heavy"); Floor(S,1);
        S.Hit("mattock_heavy","water","heavy",1,2,true);
    }
}

void Latch(FScene& S,int Who=1)
{
    auto& E=S.Emit("impact",Who);
    E.Move="windlass"; E.Element="bronze"; E.Material="wood"; E.Z+=Who==1 ? -.42f : .42f;
}

void Launch(FScene& S,int Who,FName Move,FName Kind,float Power=0)
{
    S.Swing(Move, Power ? "heavy" : "light",Who);
    S.Loose(Kind,Power,Who);
    auto& E=S.F.Events.back();
    E.Move=Move; E.Z+=E.Dz*(Kind=="bolt" ? .9f : .62f);
    if (Kind=="glass_script" || Move=="quarrel") E.Element="glass";
}

void Land(FScene& S,FName Move,FName Kind,FName Material,int Who=1)
{
    auto& E=S.Emit("land",Who);
    E.Move=Move; E.Kind=Kind; E.Material=Material;
    E.Z=Material=="marble" ? -11.4f : S.F.Bodies[Who==1 ? 1 : 0].Z;
}

void WindlassStudy(FScene& S,int T)
{
    if (!T) Equip(S,"toxotes","crossbow","practice_post",8.1f);
    auto& P=S.F.Bodies[0]; auto& B=S.F.Bodies[1];
    if (T==12) S.Move(1,"bolt_1",12,2,34);
    if (T==24) Launch(S,1,"bolt_1","bolt");
    if (T==32) { S.Hit("bolt_1","wood"); Land(S,"bolt_1","bolt","wood"); }
    if (T==43 || T==89 || T==141 || T==270 || T==401 || T==487) Latch(S);
    if (T==60) S.Move(1,"bolt_2",11,2,33);
    if (T==71) Launch(S,1,"bolt_2","bolt");
    if (T==79) { S.Hit("bolt_2","wood"); Land(S,"bolt_2","bolt","wood"); }
    if (T==106) S.Move(1,"bolt_3",15,2,36);
    if (T==121) Launch(S,1,"bolt_3","bolt");
    if (T==128) { S.Hit("bolt_3","wood","heavy"); Land(S,"bolt_3","bolt","wood"); }
    if (T==163) { B.Kind="bronze_sentinel"; B.Z=-1.04f; S.Move(1,"guard"); }
    if (T==182) S.Move(1,"stock_strike",10,6,18);
    if (T==192) { S.Swing("stock_strike"); S.Hit("stock_strike","bronze"); }
    if (T==222) { B.Z=-12; S.Move(1,"quarrel",24,3,42); }
    if (T==246) Launch(S,1,"quarrel","bolt");
    if (T==256) Land(S,"quarrel","bolt","marble");
    Hold(S,T,300,370);
    if (T==370)
    {
        B.Kind="drowned_oarsman"; B.Z=-6.7f;
        S.Add("cinder_archer",0,-14.3f); S.Move(1,"quarrel",7,3,42);
    }
    if (T==377) Launch(S,1,"quarrel","bolt",1);
    if (T==381) S.Hit("quarrel","water","heavy",1,2,false,false,"glass");
    if (T==387) S.Hit("quarrel","ash","heavy",1,3,true,false,"glass");
    if (T==441)
    {
        B.Z=-10.7f;
        S.Move(1,"pinning_roll",27,2,34); S.Emit("skill",1).Move="pinning_roll";
    }
    if (T>=441 && T<468) P.Z-=4.f/27;
    S.F.Camera.X=430+100*P.Z;
    if (T==468) Launch(S,1,"pinning_roll","bolt");
    if (T==475) { S.Hit("pinning_roll","water"); Land(S,"pinning_roll","bolt","water"); }
}


void PageStudy(FScene& S,int T)
{
    if (!T) Equip(S,"kandelaptes","codex","marble_mourner",6.2f);
    auto& B=S.F.Bodies[1];
    if (T==12) S.Move(1,"glyph_1",13,3,16);
    if (T==25) Launch(S,1,"glyph_1","glass_script");
    if (T==37)
    {
        S.Hit("glyph_1","marble","light",1,2,false,false,"glass");
        Land(S,"glyph_1","glass_script","marble");
    }
    if (T==44) S.Move(1,"glyph_2",12,3,16);
    if (T==56) Launch(S,1,"glyph_2","glass_script");
    if (T==68) { S.Hit("glyph_2","marble"); Land(S,"glyph_2","glass_script","marble"); }
    if (T==75) S.Move(1,"glyph_3",18,3,20);
    if (T==93) Launch(S,1,"glyph_3","glass_script");
    if (T==104) S.Hit("glyph_3","marble","heavy",1,2,false,false,"glass");
    if (T==115) Land(S,"glyph_3","glass_script","marble");
    if (T==124) { B.Z=-1.2f; S.Move(1,"guard"); }
    if (T==130)
    {
        Fan(S,5); S.Hit("lunge","bronze","perfect",2,1); S.Move(1,"perfect_guard");
    }
    if (T==133) for (int K=0; K<5; ++K) S.Hit("glass_shard","marble","light",1,2,false,false,"glass");
    if (T==149) S.Move(1,"folio_check",13,6,17);
    if (T==162) { S.Swing("folio_check"); S.Hit("folio_check","marble","light",1,2,false,false,"glass"); }
    if (T==195)
    {
        B.X=-2.3f; B.Z=-4.35f;
        S.Move(1,"illuminate",14,1,23); S.Emit("skill",1).Move="illuminate";
    }
    if (T==209) Page(S,1,B.X,B.Z);
    if (T==239)
    {
        Ignite(S,1); S.Hit("illuminate","marble","light",1,2,false,false,"fire");
    }
    Hold(S,T,258,329);
    if (T==329) { B.X=0; B.Z=-6.4f; S.Move(1,"palimpsest",7,4,30); }
    if (T==336) Launch(S,1,"palimpsest","glass_script",1);
    if (T==347) S.Hit("palimpsest","marble","heavy",1,2,true,false,"glass");
    if (T==356) Land(S,"palimpsest","glass_script","marble");
    if (T==392) { B.Z=-1.52f; S.Move(1,"guard"); }
    if (T==411) { S.Hit("lunge","bronze","guarded",2,1); S.Move(1,"guard_hit"); }
    if (T==429) S.Move(1,"guard");
    if (T==434)
    {
        Fan(S,8); S.Hit("lunge","bronze","perfect",2,1); S.Move(1,"perfect_guard");
    }
}

void MirrorStudy(FScene& S,int T)
{
    if (!T)
    {
        Equip(S,"martim","mattock","echo",1.7f);
        S.F.Boss=true; S.F.Watch=12; S.F.Wave=3;
        S.F.Bodies[1].EchoOf="martim"; S.F.Bodies[1].Build.WeaponSet="mattock";
    }
    auto& B=S.F.Bodies[1];
    if (T==20) { S.Move(2,"mattock_1",39,9,18); S.Tell(2,"mattock_1"); }
    if (T==52) S.Move(1,"guard");
    if (T==59) { S.Swing("mattock_1","light",2); S.Hit("mattock_1","bronze","perfect",2,1); }
    if (T==85) { S.Move(2,"locomotion"); S.Move(1,"locomotion"); }
    if (T==110)
    {
        B.EchoOf="toxotes"; B.Build.WeaponSet="crossbow"; B.X=-1.17f; B.Z=-7.73f;
        S.Move(2,"bolt_1",51,2,42); S.Tell(2,"bolt_1");
    }
    if (T==161) Launch(S,2,"bolt_1","bolt");
    if (T==174) { S.Move(1,"dodge"); S.Emit("dodge",1); }
    if (T==184) Latch(S,2);
    if (T==205) { S.Move(2,"locomotion"); S.Move(1,"locomotion"); }
    if (T==241)
    {
        B.EchoOf="kandelaptes"; B.Build.WeaponSet="codex"; B.X=2.37f; B.Z=-3.87f;
        S.Move(2,"glyph_1",45,3,36); S.Tell(2,"glyph_1");
    }
    if (T==286) Launch(S,2,"glyph_1","glass_script");
    if (T==299) S.Hit("glyph_1","flesh","light",2,1,false,false,"glass");
    if (T==348)
    {
        S.Move(2,"illuminate",66,1,51); S.Tell(2,"illuminate",true);
        auto& W=S.F.Warnings.back();
        W.Shape="ring"; W.X=.3f; W.Z=-.35f; W.Radius=2.4f; W.Lands=444;
    }
    if (T==414) { Page(S,2,.3f,-.35f); S.Emit("skill",2).Move="illuminate"; }
    if (T==435) { S.Move(1,"dodge"); S.Emit("dodge",1); }
    if (T==444) Ignite(S,2);
}
}

void ArmamentAuditions()
{
    Take("WarMattock",564,Armaments::MattockStudy);
    Take("Windlass",555,Armaments::WindlassStudy);
    Take("IlluminatedPage",510,Armaments::PageStudy);
    Take("InTheMirror",522,Armaments::MirrorStudy);
}
