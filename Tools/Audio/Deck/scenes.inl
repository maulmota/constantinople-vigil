// All examples run the normal event path, including the 60 Hz serials.
namespace Arsenal
{
void Trigger(FScene& S, FName Move, FName Material, float Amount=0, int Target=0, int Owner=1)
{
    auto& E=S.Emit("impact",Owner,Target);
    E.Material=E.Element=Material;
    E.Move=Move; E.Amount=Amount;
    E.On=Move=="two_tanks" && Material=="water";
    E.Radius=Move=="call_response" ? 8.f : Move=="hot_wine" ? 3.5f : 0.f;
}

void Switch(FScene& S,bool Wet)
{
    S.F.Bodies[0].Combat.bBrine=Wet;
    Trigger(S,"two_tanks",Wet ? "water" : "fire");
    S.Emit("dodge",1);
}

void Jet(FScene& S,FName Move,bool Wet,float Power=0,int Fan=1)
{
    S.Swing(Move);
    S.F.Events.back().Element=Wet ? "water" : "fire";
    for (int I=0; I<Fan; ++I)
    {
        S.Loose(Wet ? "brine_jet" : "fire_jet",Power);
        auto& E=S.F.Events.back();
        E.Move=Move; E.Element=Wet ? "water" : "fire";
        E.Dx=(I-(Fan-1)*.5f)*.21f;
    }
}

void Land(FScene& S,FName Move,bool Wet,float X,float Power=0)
{
    auto& E=S.Emit("land",1);
    E.Kind=Wet ? "brine_jet" : "fire_jet";
    E.Move=Move; E.Element=Wet ? "water" : "fire";
    E.X=X; E.Z=-5.5f; E.Material="marble"; E.Power=Power;
}

void Standard(FScene& S,float Radius=4)
{
    auto& B=S.F.Bodies[0];
    auto& Z=S.F.Fields.emplace_back();
    Z.Kind="standard"; Z.Id=37; Z.By=B.Id; Z.Start=S.F.Tick; Z.Until=Z.Start+540;
    Z.X=B.X; Z.Z=B.Z; Z.R=Radius;
}

void FiveChords(FScene& S,int T)
{
    auto& F=S.F;
    if (!T) { F.Phase="boon"; F.Music=.49f; F.Ambience=.5f; }
    if (T<24 || (T-24)%149) return;
    const int I=(T-24)/149;
    if (I>4) return;
    const auto& C=VigilDeck::Cards[15+I];
    F.Bodies[0].Boons={VigilDeck::Cards[I*3].Id,VigilDeck::Cards[I*3+1].Id,C.Id};
    S.Emit("boon",1).Move=C.Id;
}

void TwinTanks(FScene& S,int T)
{
    auto& F=S.F;
    auto& A=F.Bodies[0];
    if (!T)
    {
        A.Kind="alchemist"; A.Boons={"two_tanks"};
        F.Online=true; F.State="drowned"; F.Music=.34f;
        S.Add("bronze_sentinel",1,-3.2f);
    }
    if (T==27) Jet(S,"jet_1",false);
    if (T==49) Land(S,"jet_1",false,3);
    if (T==97) Switch(S,true);
    if (T==158) Jet(S,"jet_1",true,1);
    if (T==180) Land(S,"jet_1",true,-3,1);
    if (T==202) Jet(S,"jet_2",true);
    if (T==224) Land(S,"jet_2",true,-2);
    if (T==250) Jet(S,"jet_3",true,0,3);
    if (T==263) Switch(S,false);
    if (T==272) Land(S,"jet_3",true,3);
    if (T==336) Jet(S,"jet_1",false,1);
    if (T==354) S.Hit("jet_1","bronze","light",1,2,false,false,"fire");
    if (T==358) Land(S,"jet_1",false,2,1);
    if (T==411) Switch(S,true);
    if (T==452) Jet(S,"jet_2",true,1);
    if (T==463) S.Tell(2,"heavy",true);
    if (T==474) Land(S,"jet_2",true,-1,1);
    if (T==508) S.Hit("heavy","bronze","perfect",2,1);
    if (T==557) Switch(S,false);
}

void Signatures(FScene& S,int T)
{
    auto& A=S.F.Bodies[0];
    auto& F=S.F;
    if (!T)
    {
        F.Online=true; F.Music=.32f; F.Ambience=.55f;
        S.Add("bronze_sentinel",.8f,-1.6f);
        A.Boons={"carry_standard"};
    }
    if (T==22) S.Emit("skill",1).Move="plant_standard";
    if (T==51) Standard(S);
    if (T>=51 && T<103)
    {
        A.X+=.045f; A.Vx=2.7f;
        F.Fields[0].X=A.X;
    }
    if (T==103)
    {
        A.Vx=A.X=0; A.Kind="toxotes"; A.Boons={"open_eye"};
        F.Fields.clear();
    }
    if (T==127) { S.Loose("arrow",1); S.F.Events.back().Move="loose"; }
    if (T==133) { S.Hit("loose","bronze","heavy"); Trigger(S,"open_eye","glass",0,2); }
    if (T==185)
    {
        A.Kind="kandelaptes"; A.Boons={"spare_oil"};
        A.Combat.OilCharges=1; A.Combat.OilRecharge=255;
    }
    if (T==211)
    {
        S.Emit("skill",1).Move="spill_oil"; A.Combat.OilCharges=0;
    }
    if (T==232)
    {
        FVigilField& Z=F.Fields.emplace_back();
        Z.Kind="oil"; Z.Id=38; Z.By=1; Z.Start=T; Z.Until=T+600; Z.Z=-2;
    }
    if (T==255) { A.Combat.OilCharges=1; A.Combat.OilRecharge=615; }
    if (T==315)
    {
        A.Kind="varangian"; A.Boons={"paid_back"}; F.Fields.clear();
        S.Swing("cleave_1");
    }
    if (T==326) { S.Hit("cleave_1","bronze"); Trigger(S,"paid_back","bronze",9); }
    if (T==400)
    {
        A.Kind="spatharios"; A.Boons={"borrowed_blow"};
        S.Hit("heavy","bronze","perfect",2,1);
    }
    if (T==440) { S.Hit("riposte","bronze","heavy"); Trigger(S,"borrowed_blow","glass",26,2); }
    if (T==520) { A.Kind="melodos"; A.Boons={"call_response"}; S.Swing("peal"); }
    if (T==540) Trigger(S,"call_response","bronze",10);
    if (T==635) { A.Kind="alchemist"; A.Boons={"two_tanks"}; Switch(S,true); }
    if (T==693) Jet(S,"jet_1",true,1);
    if (T==715) Land(S,"jet_1",true,-2,1);
}

void ThreeTerms(FScene& S,int T)
{
    if (!T)
    {
        S.F.Phase="choice"; S.F.Online=true; S.F.Music=.48f;
        S.Add("martim",-3,-5);
    }
    if (T==26) S.Emit("oath",2).Move="honour_guard";
    if (T==223) S.Emit("oath",1).Move="all_at_once";
    if (T==420) S.Emit("oath",2).Move="narrow_choice";
}
}

void DeckAuditions()
{
    Take("FiveChords",780,Arsenal::FiveChords);
    Take("TwinTanks",649,Arsenal::TwinTanks);
    Take("Signatures",790,Arsenal::Signatures);
    Take("ThreeTerms",633,Arsenal::ThreeTerms);
}
