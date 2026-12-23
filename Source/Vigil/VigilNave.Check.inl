// Run on the same path as the other headless Vigil checks. Exercise the data
// actually staged for this build, including the conversion into UE vertices.
bool FVigilNave::Check(FString& Error)
{
    using namespace VigilNavePrivate;
    Error.Reset();
    auto Fail=[&Error](const TCHAR* Reason) { Error=Reason; return false; };
    {
        TArray<uint8> File;
        if (!OpenNave(File)) return Fail(TEXT("Missing or invalid NVG2 room"));
        TConstArrayView<uint8> Data(File.GetData()+8,File.Num()-8);
        FVector Centers[12];
        for (FVector& Center : Centers) Center=FVector::ZeroVector;
        int32 Counts[12]={};
        for (uint32 Part=0; Part<5; ++Part)
        {
            FProcMeshSection Section;
            if (!ReadSection(Data,Part,Section)) return Fail(TEXT("Invalid masonry section"));
            if (Part==2 && !FMath::IsNearlyEqual(Section.SectionLocalBox.Max.Z,5500.,.01))
                return Fail(TEXT("Incorrect calotte height"));
            for (const FProcMeshVertex& Vertex : Section.ProcVertexBuffer)
            {
                const int32 Ring=int32(Vertex.UV1.X)-7;
                if (Ring<0 || Ring>=12) continue;
                ++Counts[Ring];
                Centers[Ring]+=Vertex.Position;
            }
        }
        if (!Data.IsEmpty()) return Fail(TEXT("Unexpected trailing room data"));
        for (int32 I=0; I<12; ++I)
            if (Counts[I]!=640 || !(Centers[I]/640.).Equals(LampPositions[I]+FVector(0,0,23.125),.02))
                return Fail(TEXT("A ring of twenty wicks is displaced from its light"));
    }

    {
        FVigilFrame Study;
        Study.Phase=TEXT("hub"); Study.Camera=FVector(3214,18,165);
        Study.HeroPreview=true;
        if (PortraitShade(Study)!=0.f) return Fail(TEXT("Full figure muted the lamps"));
        float Last=0.f;
        for (int32 Step=0;Step<=120;++Step)
        {
            Study.FaceStudy=Step/120.f;
            const float Shade=PortraitShade(Study);
            if (Shade<Last || Shade>1.f) return Fail(TEXT("Portrait lamp fade reversed"));
            Last=Shade;
        }
        if (Last!=1.f) return Fail(TEXT("Face inspection did not settle"));
        Study.HeroPreview=false;
        if (PortraitShade(Study)!=0.f) return Fail(TEXT("Portrait dimmed the title"));
        Study.HeroPreview=true; Study.Phase=TEXT("wave");
        if (PortraitShade(Study)!=0.f) return Fail(TEXT("Portrait dimmed a fight"));
        Study.Phase=TEXT("hub"); Study.Camera=FVector::ZeroVector;
        if (PortraitShade(Study)!=0.f) return Fail(TEXT("Portrait dimmed the nave"));
    }
    FVigilFrame F;
    if (SurfaceCm(F)!=0) return Fail(TEXT("Gilded floor submerged"));
    F.State=TEXT("drowned");
    if (SurfaceCm(F)!=9) return Fail(TEXT("Incorrect low tide"));
    F.Flood=.14f;
    const float Half=TideHeight(9.f,SurfaceCm(F),.6f);
    if (SurfaceCm(F)!=22 || !FMath::IsNearlyEqual(Half,15.5f,.0001f) ||
        !FMath::IsNearlyEqual(TideHeight(Half,SurfaceCm(F),.6f),22.f,.0001f) ||
        TideHeight(Half,22.f,0.f)!=Half || TideHeight(22.f,9.f,2.f)!=9.f)
        return Fail(TEXT("Tide did not follow the 1.2-second interval"));
    {
        // Bound the projected side vector in AtmospherePosition.ush. A ray
        // ending below the mirror shows up as a hard seam in the reflection.
        FProcMeshSection Rays;
        Air(Rays);
        const FVector Axis(.425,1,-.75);
        const double MaxSideZ=Axis.Size2D()/Axis.Size();
        int32 Count=0;
        for (const FProcMeshVertex& V : Rays.ProcVertexBuffer)
        {
            if (V.UV2.X!=1.) continue;
            ++Count;
            const double Lowest=V.Position.Z+3400.*V.UV0.Y*Axis.Z-
                100.*V.UV1.X*(1.+V.UV0.Y)*MaxSideZ;
            if (Lowest<=SurfaceCm(F)) return Fail(TEXT("Sun shaft intersected high tide"));
        }
        if (!Count) return Fail(TEXT("Missing clerestory shafts"));
    }
    {
        // Only a played Watch earns the night sky. The scene clock is
        // supplied locally and only XII gets the wave of extinguished lamps.
        FVigilFrame Hour;
        Hour.Phase=TEXT("wave");
        Hour.NightId=TEXT("glass");
        Hour.Bodies.AddDefaulted();
        for (const TCHAR* NaveState : {TEXT("gilded"),TEXT("drowned"),TEXT("burning")})
        {
            Hour.State=NaveState;
            float PreviousNight=0.f;
            for (int32 WatchNo=1;WatchNo<=12;++WatchNo)
            {
                Hour.Watch=WatchNo;
                Hour.DawnSeconds=-1.f;
                const float Darkness=NightGlass(Hour);
                if (Darkness<PreviousNight || Darkness>1.f ||
                    (WatchNo==12 && Darkness!=1.f) || FDawn::Scene(Hour,false,5.f).Time>=0.f)
                    return Fail(TEXT("Watch glass is out of order"));
                PreviousNight=Darkness;
                Hour.DawnSeconds=5.f;
                const auto EndLight=FDawn::Scene(Hour,false,5.f);
                if ((EndLight.Time>=0.f)!=(WatchNo>=9) || EndLight.Lamp(0.f)!=(WatchNo==12 ? 0.f : 1.f) ||
                    FDawn::Scene(Hour,true,5.f).Time>=0.f)
                    return Fail(TEXT("Wrong sunrise or lamp ending for this Watch"));
            }
        }
        Hour.Practice=TEXT("rehearsal");
        if (NightGlass(Hour)!=0.f || FDawn::Scene(Hour,false,5.f).Time>=0.f)
            return Fail(TEXT("Practice inherited the night sky"));
        Hour.Practice=NAME_None;
        Hour.Bodies.Reset();
        if (NightGlass(Hour)!=0.f) return Fail(TEXT("The empty hall reference received a Watch sky"));
    }
    {
        // A skip and a normal finish must use the same eastern light.
        const auto First=FDawn::At(0.f), Last=FDawn::At(5.f), Held=FDawn::At(900.f);
        const auto Hold=FDawn::At(3.5f);
        if (Hold.Light!=Last.Light || Hold.Gold!=Last.Gold || Hold.Petals!=Last.Petals ||
            Hold.Slope!=Last.Slope || First.Lamp(-15.f)!=1.f ||
            Hold.Lamp(15.f)>.0001f || FDawn::At(2.85f).Lamp(-15.f)>=FDawn::At(2.85f).Lamp(15.f))
            return Fail(TEXT("Morning light failed to hold after the lamps went out"));
        if (FDawn::At(-1.f).Time>=0.f || First.Light!=0.f || Last.Light!=1.f ||
            Last.Gold!=1.f || Last.Petals!=1.f || Last.Slope!=Held.Slope || Held.Time!=5.f)
            return Fail(TEXT("Dawn start, hold or skip differs"));
        float Prev=0.f;
        for (int32 Step=0;Step<=300;++Step)
        {
            const auto D=FDawn::At(Step/60.f);
            if (D.Slope<Prev || D.Slope>LastSlope+.00001f)
                return Fail(TEXT("The sun reversed through the eastern window"));
            Prev=D.Slope;
        }
        const float SunZ=143.f+4461.f*Last.Slope;
        if (SunZ<1005.f || SunZ>1016.f || FMath::Abs(320.f-4461.f*MorningAzimuth)>3.f)
            return Fail(TEXT("The final sun missed the central pane"));
        FProcMeshSection Light;
        EastLight(Light);
        if (Light.ProcVertexBuffer.Num()!=4*7*(16+11) || Light.ProcIndexBuffer.Num()!=6*7*(16+11))
            return Fail(TEXT("Missing dawn light samples"));
        for (int32 I=0;I<Light.ProcVertexBuffer.Num();I+=4)
        {
            const auto& A=Light.ProcVertexBuffer[I];
            const auto& B=Light.ProcVertexBuffer[I+3];
            const double Angle=A.UV1.X*UE_PI/7.;
            const FVector Center=(A.Position+B.Position)*.5-
                FVector(1.,MorningAzimuth,-LastSlope)*(A.UV1.Y*100.);
            const FVector Pane(-2800.-676.*FMath::Cos(Angle),-676.*FMath::Sin(Angle),A.UV2.X==6. ? 855. : 1625.);
            if (!Center.Equals(Pane,.005))
                return Fail(TEXT("Morning light detached from the sanctuary"));
        }
    }
    {
        FVigilFrame Night;
        Night.Phase=TEXT("wave"); Night.Watch=12; Night.Tick=300;
        auto& Owner=Night.Bodies.AddDefaulted_GetRef();
        Owner.Kind=TEXT("keeper"); Owner.Hp=4; Owner.Variant=11;
        Owner.Act(192,TEXT("keeper_snuff"));
        if (NameLight(Night)!=1.f) return Fail(TEXT("Ambient drift anticipated a snuff"));
        Owner.Variant|=1<<8;
        if (NameLight(Night)!=1.f) return Fail(TEXT("Ambient fade did not begin at the pendant"));
        Night.Tick=311;
        if (NameLight(Night)<.45f || NameLight(Night)>.65f)
            return Fail(TEXT("Snuffed lamp did not dim the drifting lights"));
        Night.Tick=372;
        auto& Flame=Night.Fields.AddDefaulted_GetRef();
        Flame.Kind=TEXT("lost_name"); Flame.Warn=372; Flame.Start=420; Flame.Until=627;
        if (NameLight(Night)>.15f) return Fail(TEXT("Loose name competed with dust"));
        Night.State=TEXT("drowned");
        if (NameLight(Night)>.009f) return Fail(TEXT("Floating lights concealed a loose name"));
        Night.State=TEXT("burning"); Night.Tick=464; Flame.Kind=TEXT("carried_name");
        if (NameLight(Night)>.018f) return Fail(TEXT("Sparks concealed the returning name"));
        Flame.Warn=Flame.Start=Flame.End=464; Flame.Kind=TEXT("lost_name");
        if (NameLight(Night)>.018f) return Fail(TEXT("A dropped name revived the drifting embers"));
        Owner.Variant=0;
        if (NameLight(Night)!=1.f) return Fail(TEXT("Resolved snuff left ambient drift muted"));
        Owner.Variant=11|(1<<8); Night.Phase=TEXT("over");
        if (NameLight(Night)!=1.f) return Fail(TEXT("Keeper lighting leaked into the summary"));
    }
    F.Camera=FVector(3404,-26,122);
    if (SurfaceCm(F)!=0) return Fail(TEXT("Flood entered the narthex"));
    F.Camera=FVector::ZeroVector;
    F.State=TEXT("burning");
    FVigilField& Lane=F.Fields.AddDefaulted_GetRef();
    Lane.Kind=TEXT("burning_river"); Lane.Z=-5.f; Lane.Start=10; Lane.End=50; Lane.Until=120;
    F.Tick=9;
    if (ActiveRiver(F)>-100.f) return Fail(TEXT("River ignited during warning"));
    F.Tick=10;
    if (ActiveRiver(F)!=-5.f) return Fail(TEXT("Damaging river not lit"));
    F.Tick=50;
    if (ActiveRiver(F)>-100.f) return Fail(TEXT("River remained lit after damage"));

    // Check the real CPU wave field without allocating a GPU texture.
    F=FVigilFrame();
    F.State=TEXT("drowned");
    FWater Pool;
    auto Peak=[&Pool]()
    {
        float Max=0;
        for (float Height : Pool.Now)
        {
            if (!FMath::IsFinite(Height)) return 1.e10f;
            Max=FMath::Max(Max,FMath::Abs(Height));
        }
        return Max;
    };
    FVigilBody& Queen=F.Bodies.AddDefaulted_GetRef();
    Queen.Id=1; Queen.Kind=TEXT("porphyry_empress"); Queen.Variant=1; Queen.Vx=3.f;
    FVigilEvent& Spawn=F.Events.AddDefaulted_GetRef();
    Spawn.Type=TEXT("spawn"); Spawn.By=Queen.Id; Spawn.Kind=Queen.Kind;
    if (!Pool.Advance(F,.09f) || Peak()!=0.f) return Fail(TEXT("False Empress displaced water"));
    Queen.Variant=0;
    F.Tick=2;
    if (!Pool.Advance(F,.09f) || Peak()<.001f) return Fail(TEXT("True Empress made no wake"));
    F.Bodies.Reset();
    F.Events.Reset();
    if (Pool.Advance(F,.09f)) return Fail(TEXT("Replayed snapshot advanced water twice"));
    F.Tick=4;
    F.Paused=true;
    if (Pool.Advance(F,.09f)) return Fail(TEXT("Local pause advanced the wave field"));
    F.Online=true;
    if (!Pool.Advance(F,.09f)) return Fail(TEXT("Local menu halted a networked wave"));
    F.Paused=false;
    F.Online=false;
    for (F.Tick=6; F.Tick<=362; F.Tick+=2) Pool.Advance(F,.09f);
    if (Peak()>.0002f) return Fail(TEXT("Wave did not dissipate"));
    F.Tick=0;
    if (!Pool.Advance(F,.09f) || Peak()!=0.f) return Fail(TEXT("A new night inherited wakes"));
    Pool.Disturb(14.6f,2.2f,.21f,.01f);
    Pool.Disturb(15.2f,11.5f,.6f,.01f);
    if (Peak()!=0.f) return Fail(TEXT("Water leaked into a column or pier"));
    {
        // Orient the pilot toward +Z. A port opening then lies at positive X.
        F=FVigilFrame(); F.State=TEXT("drowned"); F.Quality=0;
        auto& Pilot=F.Bodies.AddDefaulted_GetRef();
        Pilot.Id=2; Pilot.Kind=TEXT("sounder"); Pilot.Vz=2.4f; Pilot.Radius=1.05f;
        Pilot.Action=TEXT("sounder_port");
        Pool.StepBody(Pilot,6,0.f,.22f);
        if (Peak()!=0.f) return Fail(TEXT("Planted oars left a walking trail"));
        Pilot.Action=TEXT("locomotion");
        Pool.StepBody(Pilot,6,0.f,.09f);
        if (Peak()<=.001f) return Fail(TEXT("The pilot did not displace water at the bow"));
        TArray<FColor> Pixels;
        auto& Wake=F.Fields.AddDefaulted_GetRef();
        Wake.Z=-7.f; Wake.Tz=7.f; Wake.Start=60; Wake.Until=144;
        F.Tick=102;
        const auto Touches=[&](int32 Offset)
        {
            const int32 I=(FWater::Depth/2+1)*FWater::Width+FWater::Width/2+Offset;
            return Pixels[I].R!=128 || Pixels[I].G!=128;
        };
        const auto Paint=[&]()
        {
            Pixels.Init(FColor(128,128,0),FWater::Count);
            Pool.SounderPressure(F,Pixels.GetData());
        };
        Wake.Kind=TEXT("sounder_port"); Wake.R=4.2f;
        Paint();
        if (Touches(9) || !Touches(-10) || !Touches(20))
            return Fail(TEXT("Pressure crossed the port opening"));
        Wake.Kind=TEXT("sounder_starboard");
        Paint();
        if (!Touches(9) || Touches(-10) || !Touches(-21))
            return Fail(TEXT("Pressure crossed the starboard opening"));
        Wake.Kind=TEXT("sounder_breaker"); Wake.R=1.6f;
        Paint();
        if (!Touches(0) || Touches(-12) || Touches(11))
            return Fail(TEXT("Breaker exceeded its danger strip"));
        auto& Shelter=F.Fields.AddDefaulted_GetRef();
        Shelter.Kind=TEXT("column"); Shelter.Z=-3; Shelter.R=.62f; Shelter.Until=200;
        Paint();
        if (Touches(0) || !Touches(6)) return Fail(TEXT("Sounder wake ignored hard cover"));
        F.Tick=144;
        Paint();
        if (Pixels.ContainsByPredicate([](const FColor& C){return C.R!=128 || C.G!=128;}))
            return Fail(TEXT("Expired Sounder pressure remained visible"));
    }
    {
        F=FVigilFrame(); F.State=TEXT("drowned"); F.Quality=0; F.Tick=120;
        auto& Pitch=F.Fields.AddDefaulted_GetRef();
        Pitch.Kind=TEXT("oil"); Pitch.R=3.f; Pitch.Start=90; Pitch.Until=300;
        TArray<FColor> Pixels;
        const auto Underlight=[&]()
        {
            Pixels.Init(FColor(87,146,0),FWater::Count);
            Pool.Firelight(F,Pixels.GetData());
            return Pixels[(FWater::Depth/2)*FWater::Width+FWater::Width/2].B;
        };
        if (Underlight()!=0) return Fail(TEXT("Unlit oil warmed the water"));
        Pitch.Lit=F.Tick;
        if (Underlight()!=0) return Fail(TEXT("Underlight anticipated ignition"));
        F.Tick+=9;
        const uint8 AtMidpoint=Underlight();
        F.Tick+=9;
        if (AtMidpoint<123 || AtMidpoint>130 || Underlight()<250) return Fail(TEXT("Pitch caught too early or late"));
        if (Pixels.ContainsByPredicate([](const FColor& C){return C.R!=87 || C.G!=146;}))
            return Fail(TEXT("Fire changed the wake slopes"));
        Pitch.Kind=TEXT("fire"); Pitch.Lit=0;
        if (Underlight()<250) return Fail(TEXT("Fire did not reach the water"));
        F.State=TEXT("gilded");
        if (Underlight()!=0) return Fail(TEXT("Firelight leaked into the dry grid"));
        F.State=TEXT("drowned"); F.Tick=Pitch.Until;
        if (Underlight()!=0) return Fail(TEXT("An expired pool left warm water"));
    }
    return true;
}
