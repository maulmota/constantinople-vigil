namespace VigilActorArt
{
    // A rest phrase layered on the wearer's own breathing motion. Positions
    // are centimetres in rig space, before the selected body scale is applied.
    struct FRestPose
    {
        static void Rise(const FRig& R,TArray<FTransform>& Pose,float U,float Breath)
        {
            const FTransform Old=R.Joint(Pose,R.Pelvis);
            const FVector Centre=Old.GetLocation();
            const FTransform Sole[]={R.Joint(Pose,R.Foot[0]),R.Joint(Pose,R.Foot[1])};
            // Let the weight settle over both feet. Raise the hips as far
            // as the shorter reach allows, leaving both knees softly bent.
            FVector Shift=((Sole[0].GetLocation()+Sole[1].GetLocation())*.5-Centre)*.60;
            Shift.Z=0.;
            double Lift=11.;
            for (int32 I=0;I<2;++I)
            {
                const FVector Hip=R.Joint(Pose,R.Thigh[I]).GetLocation();
                const FVector Knee=R.Joint(Pose,R.Calf[I]).GetLocation();
                const FVector Foot=Sole[I].GetLocation();
                const double Length=(Hip-Knee).Size()+(Knee-Foot).Size()-.65;
                const FVector D=Hip+Shift-Foot;
                const double Reach=FMath::Sqrt(FMath::Max(0.,Length*Length-D.SizeSquared2D()));
                Lift=FMath::Min(Lift,Reach-D.Z);
            }
            Shift.Z=Lift-.055*(1.-Breath);
            Pose[R.Pelvis].AddToTranslation(R.Joint(Pose,R.Parents[R.Pelvis]).InverseTransformVector(Shift*U));
            for (int32 I=0;I<2;++I)
            {
                const int32 End=R.Foot[I];
                FEquipment::PlaceEnd(R,Pose,End,Sole[I].GetLocation()-R.Joint(Pose,End).GetLocation(),false);
                Pose[End].SetRotation((R.Joint(Pose,R.Calf[I]).GetRotation().Inverse()*Sole[I].GetRotation()).GetNormalized());
            }
        }

        struct FReach
        {
            int32 Joint;
            FVector Shoulder,Target;
            FQuat Rotation;
            double Radius;
            FReach(const FRig& R,const TArray<FTransform>& Pose,int32 Hand,const FVector& Origin,
                   const FVector& Goal,const FQuat& Swing) : Joint(Hand)
            {
                const int32 Fore=R.Parents[Hand];
                const FVector Elbow=R.Joint(Pose,Fore).GetLocation();
                const FTransform Wrist=R.Joint(Pose,Hand);
                Shoulder=R.Joint(Pose,R.Parents[Fore]).GetLocation();
                Radius=(Elbow-Shoulder).Size()+(Wrist.GetLocation()-Elbow).Size()-.16;
                Target=Goal+Swing.RotateVector(Wrist.GetLocation()-Origin);
                Rotation=(Swing*Wrist.GetRotation()).GetNormalized();
            }
            FVector Limit(const FVector& Shift,float Soft=0.f) const
            {
                const FVector D=Target+Shift-Shoulder;
                const double Length=D.Size();
                if (Length<Radius-Soft || Length<.01) return Shift;
                const double Max=Soft>.001?Radius-Soft*Soft/(Length-Radius+2.*Soft):Radius;
                return Shift+D*((Max-Length)/Length);
            }
            void Set(const FRig& R,TArray<FTransform>& Pose,const FVector& Shift,float U) const
            {
                FEquipment::PlaceEnd(R,Pose,Joint,Target+Shift-R.Joint(Pose,Joint).GetLocation(),false);
                const int32 Elbow=R.Parents[Joint];
                const FTransform Forearm=R.Joint(Pose,Elbow);
                const FVector Line=Target+Shift-Forearm.GetLocation();
                const FQuat Neutral=Rotation*R.Rest[Joint].GetRotation().Inverse();
                const FVector Along=Neutral.RotateVector(Pose[Joint].GetLocation());
                const FQuat Relaxed=FQuat::FindBetweenVectors(Along,Line)*Neutral;
                const FQuat Lower=FQuat::Slerp(Forearm.GetRotation(),Relaxed,U).GetNormalized();
                Pose[Elbow].SetRotation((R.Joint(Pose,R.Parents[Elbow]).GetRotation().Inverse()*Lower).GetNormalized());
                Pose[Joint].SetRotation((Lower.Inverse()*Rotation).GetNormalized());
            }
        };

        // A pair of hands on one haft always uses the same rotation and
        // translation. Pull back from either arm's reach limit as a unit.
        static void Carry(const FRig& R,TArray<FTransform>& Pose,int32 Hand,bool Pair,float U,
                          FVector Aim,const FVector& Axis=FVector::ZeroVector,
                          const FVector& To=FVector::ZeroVector,float Roll=0.f)
        {
            const FVector Grip=R.At(Pose,Hand==R.HandR?TEXT("handR"):TEXT("handL"));
            const FVector Goal=Grip+(Aim-Grip)*U;
            const FQuat Swing=Axis.IsNearlyZero()?FQuat::Identity:
                FQuat::Slerp(FQuat::Identity,FQuat(To.GetSafeNormal(),FMath::DegreesToRadians(Roll))*
                    FQuat::FindBetweenVectors(Axis,To),U).GetNormalized();
            const FReach Main(R,Pose,Hand,Grip,Goal,Swing);
            FVector Shift=Main.Limit(FVector::ZeroVector,3.8f*U);
            if (Pair)
            {
                const FReach Other(R,Pose,R.HandL,Grip,Goal,Swing);
                Shift=Other.Limit(Shift,3.8f*U);
                for (int32 I=0;I<6;++I)
                {
                    const FVector Next=Main.Limit(Other.Limit(Shift));
                    if ((Next-Shift).SizeSquared()<1.e-10) break;
                    Shift=Next;
                }
                Other.Set(R,Pose,Shift,U);
            }
            Main.Set(R,Pose,Shift,U);
        }

        static void FreeHand(const FRig& R,TArray<FTransform>& Pose,int32 Hand,float U,const FVector& Wrist)
        {
            const FVector Delta=Wrist-R.Joint(Pose,Hand).GetLocation();
            FEquipment::PlaceEnd(R,Pose,Hand,Delta*U,false);
            Pose[Hand].SetRotation(FQuat::Slerp(Pose[Hand].GetRotation(),R.Rest[Hand].GetRotation(),U*.87).GetNormalized());
        }

        static void Hands(const FRig& R,TArray<FTransform>& Pose,float U,float Breath)
        {
            const FName Kit=R.Bundle;
            const FVector Base=R.At(Pose,TEXT("weaponBase"));
            const FVector Shaft=R.At(Pose,TEXT("weaponTip"))-Base;
            const FVector Span=R.At(Pose,TEXT("handL"))-R.At(Pose,TEXT("handR"));
            const FVector Drift(.32*Breath,0,.54*Breath);
            if (Kit==TEXT("martim"))
            {
                Carry(R,Pose,R.HandR,false,U,FVector(24,42,83)+Drift,Shaft,FVector(.916,.19,-.32));
                Carry(R,Pose,R.HandL,false,U,FVector(22,-41,83)+Drift);
            }
            else if (Kit==TEXT("martim_mattock"))
                Carry(R,Pose,R.HandR,true,U,FVector(33.4,33,85.5)+Drift,Span,FVector(0.2241,-0.957,-0.1482),-28.9f);
            else if (Kit==TEXT("toxotes"))
            {
                Carry(R,Pose,R.HandL,false,U,FVector(49.4,-49.7,93.4)+Drift,Shaft,FVector(.7611,.2925,.5807),-27.7f);
                // Let the grip turn between the fingers as the shoulder
                // relaxes. The string passes outside the embroidered cuff.
                // The three fittings share the handle's axis and pivot.
                const FVector Axis=Pose[R.Primary].GetRotation().RotateVector(FVector::UpVector);
                const FQuat Turn(Axis,FMath::DegreesToRadians(37.f*U));
                for (const FProp& Part:R.Props)
                    if ((Part.Bone==R.Primary || Part.Slot==0) && R.Parents[Part.Bone]==R.HandL)
                        Pose[Part.Bone].SetRotation((Turn*Pose[Part.Bone].GetRotation()).GetNormalized());
                FreeHand(R,Pose,R.HandR,U,FVector(6,32,89)+Drift);
            }
            else if (Kit==TEXT("toxotes_crossbow"))
                Carry(R,Pose,R.HandR,true,U,FVector(33.5,24,90)+Drift,Span,FVector(.6347,-.283,-.7208),-33.7f);
            else if (Kit==TEXT("kandelaptes"))
            {
                // Plant the old staff ferrule at the right boot. As the
                // shoulder breathes, move the palm around the grounded end.
                const FVector Axis=FVector(.063+.008*Breath,-.029,1).GetSafeNormal();
                const FQuat Tilt=FQuat::FindBetweenVectors(Shaft,Axis);
                const FVector Pivot(24,42,.42);
                Carry(R,Pose,R.HandR,false,U,Pivot+Tilt.RotateVector(R.At(Pose,TEXT("handR"))-Base),Shaft,Axis);
                FreeHand(R,Pose,R.HandL,U,FVector(7,-33,84)+Drift);
            }
            else if (Kit==TEXT("kandelaptes_codex"))
            {
                Carry(R,Pose,R.HandL,false,U,FVector(36.5,-42,95)+Drift,FVector::UpVector,FVector(.78,-.17,.62),-4.f);
                FreeHand(R,Pose,R.HandR,U,FVector(8,35,85)+Drift);
            }
            else if (Kit==TEXT("varangian"))
                Carry(R,Pose,R.HandR,true,U,FVector(31.4,31.8,86.7)+Drift,Span,FVector(0.2269,-0.9511,-0.1236),-42.4f);
            else if (Kit==TEXT("alchemist"))
                Carry(R,Pose,R.HandR,true,U,FVector(33.7,34.7,92.5)+Drift,Span,FVector(.4297,-.902,-.25),-31.3f);
            else if (Kit==TEXT("melodos"))
            {
                Carry(R,Pose,R.HandR,false,U,FVector(16.7,45.2,78.4)+Drift,Shaft,FVector(0.8448,-0.3176,-0.4198),11.2f);
                Carry(R,Pose,R.HandL,false,U,FVector(23,-38,83)+Drift);
            }
            else if (Kit==TEXT("spatharios"))
            {
                Carry(R,Pose,R.HandR,false,U,FVector(14.7,43.9,78.8)+Drift,Shaft,FVector(0.9149,-0.1746,-0.3398),15.3f);
                Carry(R,Pose,R.HandL,false,U,FVector(25,-49,87)+Drift,
                    FVector(1,0,0),FVector(.94,-.42,.08));
            }
        }

        static void Apply(const FRig& R,TArray<FTransform>& Pose,const FVector& Focus,float Seconds,float Phase)
        {
            if (Seconds<=.5f || !R.HasLegs || R.HandR<0 || R.HandL<0 || R.Head<0 || R.Primary<0) return;
            const float T=Seconds-.5f, U=Smooth(T);
            const float Breath=FMath::Sin(Seconds*1.63f+Phase);
            Rise(R,Pose,Smooth(T/.86f),Breath);
            const double Bearing=FMath::Atan2(Focus.Y,Focus.X);
            const double Twist=FMath::Clamp(Bearing*.20,-.138,.138);
            const double Lift=(R.Kind==TEXT("martim") && R.WeaponSet.IsNone())?.096:.142;
            FBodyDynamics::Rotate(R,Pose,R.Bone(TEXT("spine_01")),FVector(0,-Lift*.58,Twist*.5)*U);
            FBodyDynamics::Rotate(R,Pose,R.Spine,FVector(0,-Lift*.42-.011*Breath,Twist*.5)*U);
            const float Arms=Smooth((T-.07f)/.93f);
            if (Arms>0.f) Hands(R,Pose,Arms,Breath);
            if (R.Bundle==TEXT("toxotes")) FBodyDynamics::Swivel(R,Pose,R.HandL,FMath::DegreesToRadians(-20.6f*Arms));
            if (R.WeaponSet==TEXT("crossbow")) FBodyDynamics::Swivel(R,Pose,R.HandR,FMath::DegreesToRadians(-6.4f*Arms));
            // Look towards the apse. The eyes lead the turn and the neck
            // finishes a little later than the weight shift through the hips.
            const FTransform Head=R.Joint(Pose,R.Head);
            const FVector Aim=(Focus-Head.GetLocation()).GetSafeNormal();
            const FVector Facing=Head.GetRotation().RotateVector(FVector(1,0,0));
            const double Side=FMath::UnwindRadians(FMath::Atan2(Aim.Y,Aim.X)-FMath::Atan2(Facing.Y,Facing.X));
            const double Pitch=FMath::Atan2(Aim.Z,FMath::Sqrt(Aim.SizeSquared2D()))-
                               FMath::Atan2(Facing.Z,FMath::Sqrt(Facing.SizeSquared2D()));
            const double Look=FMath::Clamp(Side*.91,-.77,.77);
            const double Up=FMath::Clamp(Pitch-.008*Breath,-.21,.29);
            const float Follow=Smooth((T-.14f)/.86f);
            const FVector Turn=FVector(0,-Up,Look)*Follow;
            FBodyDynamics::Rotate(R,Pose,R.Bone(TEXT("neck_01")),Turn*.39);
            FBodyDynamics::Rotate(R,Pose,R.Head,Turn*.61);
            const FVector Glance=FVector(0,-.014,FMath::Clamp(Side-Look,-.13,.13))*Smooth(T/.54f);
            for (int32 Eye:R.Eyes) FBodyDynamics::Rotate(R,Pose,Eye,Glance);
        }
    };
}
