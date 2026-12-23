namespace VigilActorArt
{
    // Editor-only comparisons use the imported rig, the gameplay clock and
    // the exact motion and IK code used when a body is visible in the nave.
    static bool CheckReactions(const FRig& R)
    {
        FVigilBody B;
        B.Kind=R.Kind; B.Height=R.Height; B.Id=5;
        FBodyDynamics Trial;
        Trial.Init(R,B);
        if (!Trial.Enabled) return !B.IsHero();
        int32 Poses=0,Contacts=0;
        double MaxHand=0.,MaxMark=0.,MaxAnkle=0.;
        FVigilEvent Event;
        Event.Weight=TEXT("heavy"); Event.Dx=.7f; Event.Dz=-.7141428f; Event.Y=.72f*B.Height; Event.X=.2f;
        for (const auto& Entry:R.Clips)
        {
            const FClip& C=Entry.Value;
            const bool Rest=C.Name==TEXT("guard") || C.Name==TEXT("idle");
            if (!Rest && (C.Loop || C.Contact<=0.f)) continue;
            B.Action=C.Name;
            B.ActionTick=100000000;
            B.Windup=FMath::Max(0,FMath::RoundToInt(C.Contact*60.f));
            B.Active=FMath::Max(1,FMath::RoundToInt((C.ActiveEnd-C.Contact)*60.f));
            B.Recovery=30;
            if (B.Windup)
            {
                const int32 At=B.ActionTick+B.Windup;
                if (FMath::Abs(C.TimeFor(B,At)-C.Contact)>.0001f ||
                    C.TimeFor(B,At-1,.5f)<=C.TimeFor(B,At-1) || C.TimeFor(B,At-1,.5f)>=C.Contact) return false;
                B.FrozenUntil=At;
                if (FMath::Abs(C.TimeFor(B,At-5,.7f)-C.Contact)>.0001f) return false;
                B.FrozenUntil=0;
                ++Contacts;
            }
            FBodyDynamics Body=Trial;
            Body.Hit(B,Event,0.f);
            const int32 Start=FMath::Max(0,B.Windup-12)*2;
            for (int32 K=Start; K<2*(B.Windup+B.Active+8); ++K)
            {
                const float Age=K*.5f;
                const float Time=C.TimeFor(B,B.ActionTick+K/2,(K%2)*.5f);
                auto Original=R.Rest;
                R.Sample(C,Time,Original);
                auto Hit=Original;
                Body.Apply(R,Hit,B,Age,0,0,.5f*Vigil::Dt,Rest,false);
                for (const auto& Joint:Hit) if (!Joint.IsValid()) return false;
                if (Body.Coupled && R.HandR>=0 && R.HandL>=0)
                {
                    const FVector Plain=R.Joint(Original,R.HandL).InverseTransformPosition(R.Joint(Original,R.HandR).GetLocation());
                    const FVector Struck=R.Joint(Hit,R.HandL).InverseTransformPosition(R.Joint(Hit,R.HandR).GetLocation());
                    MaxHand=FMath::Max(MaxHand,FVector::Dist(Plain,Struck));
                }
                for (int32 Foot:Body.Feet) if (Foot>=0)
                    MaxAnkle=FMath::Max(MaxAnkle,FVector::Dist(R.Joint(Original,Foot).GetLocation(),R.Joint(Hit,Foot).GetLocation()));
                if (B.Windup && Age>=B.Windup && Age<B.Windup+B.Active)
                {
                    const FName Marks[]={TEXT("handR"),TEXT("handL"),TEXT("weaponTip"),TEXT("weaponBase"),TEXT("muzzle"),
                        TEXT("boltNock"),TEXT("leverGrip"),TEXT("arrowRest"),TEXT("pageL"),TEXT("pageR"),TEXT("support")};
                    for (FName Name:Marks) if (R.Sockets.Contains(Name))
                        MaxMark=FMath::Max(MaxMark,FVector::Dist(R.At(Hit,Name),R.At(Original,Name)));
                }
                ++Poses;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("VIGIL_POSE_CHECK %s samples=%d contacts=%d grip=%.4fmm mark=%.4fmm ankle=%.4fmm"),
            *R.Bundle.ToString(),Poses,Contacts,10.*MaxHand,10.*MaxMark,10.*MaxAnkle);
        if (!Poses || MaxHand>.01 || MaxMark>.01 || MaxAnkle>1.) return false;
        if (R.Kind!=TEXT("drowned_oarsman")) return true;

        // Same wind-up and exact timestamp in each lane. Only the impact
        // event differs. No movement state changes or reaction clips.
        const FClip* Overhead=R.Clip(TEXT("overhead"));
        if (!Overhead || R.Head<0) return false;
        B.Action=Overhead->Name; B.ActionTick=0; B.Windup=45; B.Active=7; B.Recovery=42;
        Event.X=Event.Dx=0.f; Event.Dz=-1.f;
        const FName Weights[]={TEXT("light"),TEXT("heavy"),TEXT("guarded"),TEXT("perfect")};
        double Amplitude[4]={},Spine=0.;
        for (int32 W=0;W<4;++W)
        {
            FBodyDynamics Body=Trial;
            Event.Weight=Weights[W]; Body.Hit(B,Event,0.f);
            for (int32 K=1;K<=12;++K)
            {
                const int32 Age=16+K;
                auto Plain=R.Rest;
                R.Sample(*Overhead,Overhead->TimeFor(B,Age),Plain);
                auto Bent=Plain;
                Body.Apply(R,Bent,B,float(Age),0.f,0.f,Vigil::Dt,false,false);
                const auto Difference=[&](int32 Bone)
                {
                    const FQuat A=R.Joint(Plain,Bone).GetRotation();
                    const FQuat Z=R.Joint(Bent,Bone).GetRotation();
                    return FMath::RadiansToDegrees(A.AngularDistance(Z));
                };
                Amplitude[W]=FMath::Max(Amplitude[W],Difference(R.Head));
                if (!W) Spine=FMath::Max(Spine,Difference(Body.Links[FBodyDynamics::Chest].Bone));
                if (K==5)
                {
                    auto Paused=Plain;
                    Body.Apply(R,Paused,B,float(Age),0,0,0,false,false);
                    for (int32 J=0;J<Paused.Num();++J) if (!Paused[J].Equals(Bent[J],1.e-6)) return false;
                }
            }
        }
        UE_LOG(LogTemp,Display,TEXT("VIGIL_DYNAMICS_CHECK ticks=12 light=%.3f heavy=%.3f guarded=%.3f perfect=%.3f spine=%.3f"),
            Amplitude[0],Amplitude[1],Amplitude[2],Amplitude[3],Spine);
        return Amplitude[0]>21. && Amplitude[0]<26. && Amplitude[1]>47. && Amplitude[1]<55. &&
            Amplitude[2]>3. && Amplitude[2]<Amplitude[3] && Amplitude[3]<8. && Spine>15. && Spine<20.;
    }

    static bool CheckLongSpear(const FRig& R)
    {
        if (R.Bundle!=TEXT("martim")) return true;
        struct FProbe { FName Name; int32 W,A; double Reach; };
        const FProbe Cases[]={
            {TEXT("thrust_1"),11,5,270.},{TEXT("thrust_2"),10,5,280.},{TEXT("guard_thrust"),11,5,270.},
            {TEXT("heavy"),25,7,320.},{TEXT("heavy"),7,7,320.},{TEXT("execute"),7,1,320.},
            {TEXT("sweep_3"),16,7,270.},{TEXT("sweep_3"),40,13,270.}
        };
        double Tip=0.,Grip=0.,Tiers=0.,Near=0.;
        int32 Samples=0;
        for (const auto& Test:Cases)
        {
            const bool Sweep=Test.Name==TEXT("sweep_3");
            const FClip* C=R.Clip(Test.Name);
            const FClip* Close=Sweep?nullptr:R.Clip(FName(*(Test.Name.ToString()+TEXT("_close"))));
            if (!C || (!Sweep && !Close)) return false;
            for (int32 Pass=0;Pass<2;++Pass)
            {
                FVigilBody B;
                B.Kind=Test.A==13?TEXT("echo"):TEXT("martim");
                B.Action=Test.Name; B.Windup=Test.W; B.Active=Test.A; B.Recovery=25;
                if (Sweep && Pass) B.Build.Talents.Add(TEXT("wide"));
                const float Span=B.Kind==TEXT("martim") && Pass?195.5f:170.f;
                const bool Short=!Sweep && Pass;
                const FClip* Move=Short?Close:C;
                FEquipment Gear;
                for (int32 I=0;I<Test.A;++I)
                {
                    const int32 Age=B.Windup+I;
                    auto Pose=R.Rest;
                    R.Sample(*Move,Move->TimeFor(B,Age),Pose);
                    if (Sweep) FEquipment::WiderTurn(R,Pose,B,float(Age));
                    Gear.Spear(R,Pose,B,Age,Short?53.f:10000.f,Vigil::Dt);
                    const FVector Point=R.At(Pose,TEXT("weaponTip"));
                    const FVector Butt=R.At(Pose,TEXT("weaponBase"));
                    const FVector Shaft=(Point-Butt).GetSafeNormal();
                    const FVector Hand=R.At(Pose,TEXT("handR"))-Butt;
                    const double Along=Hand|Shaft;
                    if (Along<38. || Along>196.02) return false;
                    Grip=FMath::Max(Grip,(Hand-Along*Shaft).Size());
                    const FVector Slide=Pose[R.Primary].GetLocation()-R.Rest[R.Primary].GetLocation();
                    for (const FProp& Prop:R.Props) if (Prop.Slot==0)
                        Tiers=FMath::Max(Tiers,(Pose[Prop.Bone].GetLocation()-R.Rest[Prop.Bone].GetLocation()-Slide).Size());
                    if (Short) Near=FMath::Max(Near,FMath::Abs(Point.X-70.));
                    else
                    {
                        const double A=Sweep?FMath::DegreesToRadians(double(Span)*(double(I)/(Test.A-1)-.5)):0.;
                        Tip=FMath::Max(Tip,FVector::Dist(Point,FVector(Test.Reach*FMath::Cos(A),-Test.Reach*FMath::Sin(A),Sweep?105.:115.)));
                    }
                    ++Samples;
                }
            }
        }
        UE_LOG(LogTemp,Display,TEXT("VIGIL_SPEAR_CHECK samples=%d marker=%.4fmm radial=%.4fmm tiers=%.4fmm close=%.2fmm"),
            Samples,10.*Tip,10.*Grip,10.*Tiers,10.*Near);
        return Tip<.05 && Grip<.025 && Tiers<.01 && Near<10.;
    }
}
