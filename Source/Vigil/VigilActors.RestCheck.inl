namespace VigilActorArt
{
    // Test the serialized rig in each hand configuration, including the
    // simultaneous short reach of two arms carrying one long weapon.
    static bool CheckRest(const FRig& R)
    {
        if (!Vigil::Hero(R.Kind)) return true;
        const FClip* Idle=R.Clip(TEXT("idle"));
        if (!Idle || Idle->Seconds<=0.f || !R.HasLegs || R.Head<0 || R.Primary<0 || R.HandR<0 || R.HandL<0)
            return false;
        const bool Coupled=R.Sockets.Contains(TEXT("support")) || R.WeaponSet==TEXT("crossbow");
        const FVector Marks[]={FVector(1236,-1551,600),FVector(1600,277,600),FVector(1300,0,265)};
        int32 Samples=0;
        double Ankle=0.,Pair=0.,Wrist=0.,Floor=1000.,Look=1.,Reach=1.;
        for (int32 Mark=0;Mark<UE_ARRAY_COUNT(Marks);++Mark)
        {
            for (int32 Tick=0;Tick<=150;++Tick)
            {
                const float Seconds=Tick/30.f;
                TArray<FTransform> Raw=R.Rest;
                R.Sample(*Idle,FMath::Fmod(Seconds+.179f*(Mark+1),Idle->Seconds),Raw);
                TArray<FTransform> AtRest=Raw;
                FRestPose::Apply(R,AtRest,Marks[Mark],Seconds,1.13f*(Mark+1));
                ++Samples;
                for (int32 K=0;K<AtRest.Num();++K)
                    if (!AtRest[K].IsValid() || (Tick<=15 && !Raw[K].Equals(AtRest[K],1.e-6))) return false;
                for (int32 Foot:R.Foot)
                    Ankle=FMath::Max(Ankle,FVector::Dist(R.Joint(Raw,Foot).GetLocation(),R.Joint(AtRest,Foot).GetLocation()));
                for (int32 Hand:{R.HandR,R.HandL})
                    Wrist=FMath::Max(Wrist,FMath::RadiansToDegrees(
                        R.Rest[Hand].GetRotation().AngularDistance(AtRest[Hand].GetRotation())));
                if (Coupled)
                {
                    auto Hold=[&](const TArray<FTransform>& Pose)
                    {
                        return R.Joint(Pose,R.HandR).InverseTransformPosition(R.Joint(Pose,R.HandL).GetLocation());
                    };
                    Pair=FMath::Max(Pair,FVector::Dist(Hold(Raw),Hold(AtRest)));
                }
                if (R.Bundle==TEXT("toxotes"))
                {
                    const FTransform& Bow=AtRest[R.Primary];
                    if (!Bow.GetLocation().Equals(Raw[R.Primary].GetLocation(),.001)) return false;
                    const FQuat Turn=Bow.GetRotation()*Raw[R.Primary].GetRotation().Inverse();
                    int32 Grades=0;
                    for (const FProp& Part:R.Props)
                    {
                        if (Part.Slot!=0) continue;
                        const int32 I=Part.Bone;
                        if (R.Parents[I]!=R.HandL || !AtRest[I].GetLocation().Equals(Bow.GetLocation(),.01) ||
                            AtRest[I].GetRotation().AngularDistance(Turn*Raw[I].GetRotation())>.001) return false;
                        ++Grades;
                    }
                    if (Grades!=3) return false;
                }
                const FVector Tip=R.At(AtRest,TEXT("weaponTip")),Base=R.At(AtRest,TEXT("weaponBase"));
                Floor=FMath::Min(Floor,FMath::Min(Tip.Z,Base.Z));
                if (Tick<45) continue;
                const FTransform Head=R.Joint(AtRest,R.Head);
                const FVector Eye=Head.GetRotation().RotateVector(FVector(1,0,0));
                Look=FMath::Min(Look,Eye|(Marks[Mark]-Head.GetLocation()).GetSafeNormal());
                if (R.Bundle==TEXT("kandelaptes")) Reach=FMath::Min(Reach,.2-FMath::Abs(Base.Z-.42));
                else Reach=FMath::Min(Reach,R.At(Raw,TEXT("weaponTip")).Z-Tip.Z);
            }
        }
        UE_LOG(LogTemp,Display,TEXT("VIGIL_REST_CHECK %s samples=%d ankle=%.4fmm pair=%.4fmm wrist=%.2f floor=%.3fcm facing=%.5f"),
            *R.Bundle.ToString(),Samples,10.*Ankle,10.*Pair,Wrist,Floor,Look);
        return Ankle<.01 && Pair<.01 && Wrist<78. && Floor>0. && Look>.96 && Reach>0.;
    }
}
