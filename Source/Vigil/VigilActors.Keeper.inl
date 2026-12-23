namespace VigilActorArt
{
    namespace KeeperArt
    {
        // The shoulder follows the animated skeleton, including a roll. The
        // light floats just behind the free shoulder, clear of the shield,
        // upper arms and the archer's longbow as they pass behind the body.
        // Evaluate only when a name is actually carried.
        bool Carrier(const FRig& R,const TArray<FTransform>& Joints,FName Name,FVector& Out)
        {
            if (!Vigil::Hero(R.Kind)) return false;
            const int32 L=R.Bone(TEXT("upperarm_l")), H=R.Bone(TEXT("upperarm_r"));
            if (!Joints.IsValidIndex(L) || !Joints.IsValidIndex(H)) return false;
            const FVector Left=Joints[L].GetLocation(), Right=Joints[H].GetLocation();
            if (Name!=TEXT("nameFlame"))
            {
                Out=Name==TEXT("shoulderR")?Right:Left;
                return true;
            }

            const bool FreeRight=R.Bundle==TEXT("toxotes") || R.WeaponSet==TEXT("codex");
            const double Cm=1./R.Scale;
            Out=FMath::Lerp((Left+Right)*.5,FreeRight?Right:Left,.75)
                +FVector(-32,FreeRight?45:-45,-5)*Cm;
            Out.Z=FMath::Max(41.*Cm,Out.Z);
            const auto Clear=[&](FVector A,FVector B,double Radius)
            {
                const FVector Line=B-A;
                const double T=FMath::Clamp(((Out-A)|Line)/FMath::Max(.0001,Line.SizeSquared()),0.,1.);
                FVector Away=Out-A-Line*T;
                const double Move=Radius*Cm-Away.Size();
                if (Move<=0.) return;
                Away.Z=FMath::Max(0.,Away.Z);
                Out+=Away.GetSafeNormal()*Move;
            };
            const int32 EL=R.Bone(TEXT("lowerarm_l")), ER=R.Bone(TEXT("lowerarm_r"));
            if (Joints.IsValidIndex(EL)) Clear(Left,Joints[EL].GetLocation(),25.);
            if (Joints.IsValidIndex(ER)) Clear(Right,Joints[ER].GetLocation(),25.);

            const auto Point=[&](FName Key,FVector& P)
            {
                const FPoint* Tag=R.Sockets.Find(Key);
                if (!Tag || !Joints.IsValidIndex(Tag->Bone)) return false;
                P=Joints[Tag->Bone].TransformPosition(Tag->Local);
                return true;
            };
            const double Shield=R.Bundle==TEXT("martim")?49.:R.Bundle==TEXT("spatharios")?35.:
                R.Bundle==TEXT("melodos")?27.:0.;
            FVector A,B;
            if (Shield>0. && Point(TEXT("shield"),A)) Clear(A,A,Shield);
            if (R.Bundle==TEXT("toxotes") && Point(TEXT("weaponBase"),A) && Point(TEXT("weaponTip"),B))
                Clear(A,B,24.);
            return !Out.ContainsNaN();
        }

        // Add the opening to this frame's sampled fold positions. These offsets
        // never enter the next transition's source pose. Death closes the coat
        // with its own keyed motion and leaves the snuffer in the hand.
        void Apply(const FRig& R,TArray<FTransform>& Pose,const FVigilFrame& Frame,
            const FVigilBody& B,const FTransform& Actor)
        {
            if (B.Action==TEXT("death") || B.Action==TEXT("executed")) return;
            const double Gap=12.*(VigilKeeper::Slit(B,Frame.Tick)-.10f);
            for (FName Name:{FName(TEXT("shutterR")),FName(TEXT("sashR")),FName(TEXT("hemR"))})
            {
                const int32 Index=R.Bone(Name);
                if (Pose.IsValidIndex(Index)) Pose[Index].AddToTranslation(FVector(0,Gap,0));
            }
            for (FName Name:{FName(TEXT("shutterL")),FName(TEXT("sashL")),FName(TEXT("hemL"))})
            {
                const int32 Index=R.Bone(Name);
                if (Pose.IsValidIndex(Index)) Pose[Index].AddToTranslation(FVector(0,-Gap,0));
            }

            float X=0.f,Z=0.f,Y=0.f;
            if (!VigilKeeper::GazePoint(Frame,B,X,Z,Y)) return;
            const int32 Neck=R.Bone(TEXT("gaze"));
            if (!Pose.IsValidIndex(Neck)) return;
            const FVector Aim=Actor.InverseTransformPosition(Vigil::World(X,Z,Y))-R.Joint(Pose,Neck).GetLocation();
            if (Aim.SizeSquared2D()<.01) return;
            const double Limit=FMath::DegreesToRadians(65.);
            const double Angle=FMath::Clamp(FMath::Atan2(Aim.Y,Aim.X),-Limit,Limit);
            Pose[Neck].SetRotation((FQuat(FVector::UpVector,Angle)*Pose[Neck].GetRotation()).GetNormalized());
        }

#if WITH_EDITOR
        // Exercise the same post-blend channels used by the rendered mesh.
        // A panel shift may not disturb the tool, the grip or any parent bone.
        bool CheckControls(const FRig& R)
        {
            const FName Parts[]={TEXT("shutterR"),TEXT("shutterL"),TEXT("sashR"),TEXT("sashL"),TEXT("hemR"),TEXT("hemL")};
            for (FName Name:Parts) if (R.Bone(Name)==INDEX_NONE) return false;
            const int32 Neck=R.Bone(TEXT("gaze"));
            if (Neck==INDEX_NONE) return false;
            FVigilFrame Frame;
            FVigilBody B;
            B.Kind=TEXT("keeper");
            B.Action=TEXT("keeper_loss");
            TArray<FTransform> Base=R.Rest;
            R.Sample(*R.Clip(TEXT("idle")),0.f,Base);
            const FTransform Actor(Vigil::Rotation(.71f),FVector(310.,-280.,0.));
            for (int32 I=0;I<=15;++I)
            {
                B.Variant=I<<12;
                B.Phase=1+I%3;
                Frame.Tick=I*5;
                TArray<FTransform> Test=Base;
                Apply(R,Test,Frame,B,Actor);
                const double Gap=12.*(VigilKeeper::Slit(B,Frame.Tick)-.10f);
                for (int32 J=0;J<int32(UE_ARRAY_COUNT(Parts));++J)
                {
                    const int32 K=R.Bone(Parts[J]);
                    FTransform Expected=Base[K];
                    Expected.AddToTranslation(FVector(0,J%2?-Gap:Gap,0));
                    if (!Expected.Equals(Test[K],.0001)) return false;
                }
                if (!Base[Neck].Equals(Test[Neck],.0001) ||
                    !R.At(Base,TEXT("snuffTip")).Equals(R.At(Test,TEXT("snuffTip")),.0001)) return false;
            }
            B.Action=TEXT("keeper_draw");
            B.Variant=0;
            B.Phase=1;
            FVigilField& Field=Frame.Fields.AddDefaulted_GetRef();
            Field.Kind=TEXT("lost_name");
            Field.Until=Frame.Tick+1;
            const FVector Head=R.Joint(Base,Neck).GetLocation();
            for (const int32 Angle:{-130,-40,0,40,130})
            {
                const FVector P=Actor.TransformPosition(Head+FRotator(0,Angle,0).Vector()*400.);
                Field.X=float(-P.Y*.01);
                Field.Z=float(P.X*.01);
                TArray<FTransform> Test=Base;
                Apply(R,Test,Frame,B,Actor);
                const FQuat Turn=Test[Neck].GetRotation()*Base[Neck].GetRotation().Inverse();
                if (FMath::Abs(Turn.Rotator().Yaw-FMath::Clamp(Angle,-65,65))>.01) return false;
            }
            for (FName Action:{FName(TEXT("death")),FName(TEXT("executed"))})
            {
                B.Action=Action;
                B.Phase=3;
                TArray<FTransform> Test=Base;
                Apply(R,Test,Frame,B,Actor);
                for (int32 I=0;I<Test.Num();++I) if (!Test[I].Equals(Base[I],.0001)) return false;
            }
            return true;
        }

        // Compare the native motion sample at every damaging tick with the
        // actual collision helper. These positions include the tangent bias.
        bool CheckContacts(const FRig& R,double& Error)
        {
            const FName Marks[]={TEXT("head"),TEXT("chest"),TEXT("face"),TEXT("glint"),TEXT("gaze"),TEXT("slit"),
                TEXT("handR"),TEXT("handL"),TEXT("snuffGrip"),TEXT("snuffSupport"),TEXT("snuffButt"),
                TEXT("snuffRim"),TEXT("snuffTip"),TEXT("footR"),TEXT("footL")};
            for (const FName Name:Marks) if (!R.Sockets.Contains(Name)) return false;
            const FClip* Draw=R.Clip(TEXT("keeper_draw"));
            const FClip* Jam=R.Clip(TEXT("staggered"));
            if (!Draw || !Draw->Loop || FMath::Abs(Draw->Seconds-2.f)>.0001f ||
                !Jam || FMath::Abs(Jam->Seconds*60.f-VigilKeeper::Jam)>.01f) return false;
            const FName Actions[]={TEXT("keeper_sweep"),TEXT("keeper_tamp"),TEXT("keeper_oil"),
                TEXT("keeper_snuff"),TEXT("keeper_open"),TEXT("keeper_loss")};
            const int32 Windup[]={72,78,84,VigilKeeper::Snuff,60,75};
            const int32 Active[]={VigilKeeper::SweepTicks,8,25,1,18,6};
            const int32 End[]={166,162,193,VigilKeeper::Landing,114,159};
            for (int32 I=0;I<int32(UE_ARRAY_COUNT(Actions));++I)
            {
                FVigilBody B;
                B.Kind=TEXT("keeper");
                B.Act(0,Actions[I],Windup[I],Active[I],End[I]-Windup[I]-Active[I]);
                const FClip* C=R.Clip(B.Action);
                if (!C || C->Loop || FMath::Abs(C->Contact*60.f-B.Windup)>.01f ||
                    FMath::Abs(C->ActiveEnd*60.f-B.Windup-B.Active)>.01f ||
                    FMath::Abs(C->Seconds*60.f-End[I])>.01f) return false;
                if (I>=4) continue;
                const int32 Count=I==3?8:B.Active;
                for (int32 Step=0;Step<Count;++Step)
                {
                    if (I==2 && Step%12!=0) continue;
                    TArray<FTransform> Pose=R.Rest;
                    R.Sample(*C,C->TimeFor(B,B.Windup+Step),Pose);
                    if (I<2)
                    {
                        const auto Target=VigilKeeper::Tool(I==1,float(Step));
                        const auto Palm=VigilKeeper::Tool(I==1,float(Step),0.f);
                        Error=FMath::Max(Error,FVector::Dist(R.At(Pose,TEXT("snuffTip")),Vigil::World(Target.X,Target.Z,Target.Y)));
                        Error=FMath::Max(Error,FVector::Dist(R.At(Pose,TEXT("handR")),Vigil::World(Palm.X,Palm.Z,Palm.Y)));
                        Error=FMath::Max(Error,FVector::Dist(R.At(Pose,TEXT("handL")),R.At(Pose,TEXT("snuffSupport"))));
                    }
                    else if (I==2)
                        Error=FMath::Max(Error,FVector::Dist(R.At(Pose,TEXT("snuffRim")),FVector(99.4,116.2,349.8724)));
                    else
                        Error=FMath::Max(Error,FVector::Dist(R.At(Pose,TEXT("snuffTip")),Vigil::World(0,1.6f,VigilKeeper::Pendant)));
                }
            }
            return Error<.15;
        }
#endif
    }
}
