namespace Sunrise
{
void Victory(FScene& S,float Seconds=0)
{
    auto& F=S.F;
    F.Watch=12; F.Phase="over"; F.Result="dawn"; F.DawnSeconds=Seconds;
}

void CloseNight(FScene& S,int T,bool Return=false,bool Music=true,int Skip=-1)
{
    auto& F=S.F;
    if (!T)
    {
        F.Watch=12; F.Boss=true;
        if (!Music) F.Music=0;
        S.Add("echo",.54f,-1.8f).EchoOf="martim";
    }
    if (T==42) S.Tell(2,"heavy",false);
    if (T==67) S.Swing("thrust_2");
    if (T==78) S.Hit("thrust_2","glass");
    if (T==105) S.Swing("heavy","heavy");
    if (T==120)
    {
        F.Bodies[1].Hp=0;
        S.Hit("heavy","glass","heavy",1,2,true,true);
        Victory(S);
        S.Emit("watchClear"); S.Emit("loot",1); S.Emit("over").Result="dawn";
    }
    if (T>=120 && F.Phase=="over")
    {
        // The simulation clock has stopped. The audio clock has not.
        F.Tick=120;
        F.DawnSeconds=Skip>=0 && T-120>=Skip ? 5.f : std::min((T-120)/60.f,5.f);
    }
    if (Return && T==448)
    {
        S.Director.UI("confirm");
        F.Phase="hub"; F.Bodies.resize(1); F.Boss=false; F.Watch=0;
        F.Result={}; F.DawnSeconds=-1;
    }
}
}

void DawnAuditions()
{
    Take("Rosette",882,[](FScene& S,int T){ Sunrise::CloseNight(S,T); });
    Take("OpenDoors",595,[](FScene& S,int T){ Sunrise::CloseNight(S,T,false,false); });
    Take("LeaveTheApse",644,[](FScene& S,int T){ Sunrise::CloseNight(S,T,true); });
}
