namespace VigilActorArt
{
    struct FGait
    {
        float Phase=0.f, Clock=0.f, LastSpeed=0.f, Turn=0.f, PreviousDirection=0.f;
        float CueAge=0.f, CueLimit=0.f, LastCombat=0.f;
        bool Moving=false;
        const FClip* Cue=nullptr;
        const FClip* Named=nullptr;
        const FClip* LastCue=nullptr;

        static float StartingPhase(int32 Id)
        {
            // Consecutive body IDs advance by a golden-ratio fraction of a
            // stride. Fixed-point multiplication gives every client the same
            // starting foot without consuming any simulation randomness.
            const uint32 Circle=uint32(Id)*0x9E3779B9u;
            return float(Circle>>8)*(1.f/16777216.f);
        }

        void Start(const FRig& R, FName Id, float Duration)
        {
            if (const FClip* Clip=R.Clip(Id))
            {
                Cue=Clip; CueAge=0.f; CueLimit=FMath::Min(Duration,Clip->Seconds);
            }
        }
        bool Sample(const FRig& R, const FVigilBody& B, TArray<FTransform>& Pose, float Delta, float Yaw, float DeltaYaw, bool Running, bool Menu)
        {
            // Align foot contact, not absolute clip time, across diagonal blends.
            static const FName Walk[] = {TEXT("walk_f"),TEXT("walk_fl"),TEXT("walk_l"),TEXT("walk_bl"),TEXT("walk_b"),TEXT("walk_br"),TEXT("walk_r"),TEXT("walk_fr")};
            static const FName Run[] = {TEXT("run_f"),TEXT("run_fl"),TEXT("run_l"),TEXT("run_bl"),TEXT("run_b"),TEXT("run_br"),TEXT("run_r"),TEXT("run_fr")};
            const float Speed = FMath::Sqrt(B.Vx*B.Vx+B.Vz*B.Vz);
            const float Side = B.Vx*FMath::Cos(Yaw)-B.Vz*FMath::Sin(Yaw);
            const float Forward = B.Vx*FMath::Sin(Yaw)+B.Vz*FMath::Cos(Yaw);
            const bool WasMoving=Moving;
            const bool First=Clock==0.f;
            if (First && !Menu && !B.IsHero() && !B.IsBoss()) Phase=StartingPhase(B.Id);
            Moving=Running && Speed>(Moving?.10f:.21f);
            const bool Heavy=B.Kind==TEXT("chain_warden") || B.Kind==TEXT("bronze_sentinel");
            Clock+=Delta;
            CueAge+=Delta;
            LastCombat=B.Action==TEXT("locomotion") ? FMath::Max(0.f,LastCombat-Delta) : 3.f;
            if (CueAge>=CueLimit || !Running) Cue=nullptr;
            if (!Running)
            {
                Moving=false; LastSpeed=0; LastCue=nullptr;
                return false;
            }

            const float Angle=FMath::Atan2(Side,Forward);
            const float Difference=FMath::UnwindRadians(Angle-PreviousDirection);
            const bool Reverse=Moving && WasMoving && FMath::Abs(Difference)>2.34f && Speed>.44f;
            if (Moving) PreviousDirection=(WasMoving&&!Reverse)?PreviousDirection+Difference*Ease(20,Delta):Angle;
            Turn=Moving?0.f:Turn+DeltaYaw;
            if (!First && !Menu)
            {
                if (Reverse) Start(R,Difference>0?TEXT("pivot_l"):TEXT("pivot_r"),Heavy?.38f:.22f);
                else if (!WasMoving && Moving)
                {
                    const FName Id = FMath::Abs(Side)>FMath::Abs(Forward) ?
                        (Side>0?TEXT("start_l"):TEXT("start_r")) : (Forward>0?TEXT("start_f"):TEXT("start_b"));
                    Start(R,Id,Heavy?.32f:.18f);
                }
                else if (WasMoving && !Moving) Start(R,Phase<.5f?TEXT("stop_l"):TEXT("stop_r"),Heavy?.38f:.21f);
                else if (!Moving && FMath::Abs(Turn)>1.f)
                {
                    Start(R,Turn>0?TEXT("turn_l"):TEXT("turn_r"),Heavy?.55f:.29f);
                    Turn=0;
                }
            }
            LastSpeed=Speed;
            const bool Changed=Cue!=LastCue || WasMoving!=Moving;
            LastCue=Cue;
            if (Cue)
            {
                Named=Cue;
                R.Sample(*Cue,Cue->Seconds*Unit(CueAge/FMath::Max(.001f,CueLimit)),Pose);
                return Changed;
            }
            if (!Moving)
            {
                Named=LastCombat>0.f && !Menu ? R.Any({TEXT("idle_combat"),TEXT("idle")}) : R.Any({TEXT("idle"),TEXT("idle_combat")});
                if (Named)
                {
                    const float T=FMath::Fmod(Clock+(Menu?0.f:float(B.Id%11)*.179f),Named->Seconds);
                    R.Sample(*Named,T,Pose);
                }
                return Changed;
            }
            const float Sector=FMath::Fmod(FMath::UnwindRadians(PreviousDirection)*(4.f/PI)+8.f,8.f);
            const int32 A=FMath::FloorToInt(Sector)&7;
            const int32 Next=(A+1)&7;
            const float Axis=Sector-FMath::FloorToFloat(Sector);
            const FClip* WalkF=R.Any({Walk[0],TEXT("walk"),TEXT("idle")});
            const FClip* RunF=R.Any({Run[0],TEXT("run")});
            const FClip* Sprint=R.Clip(TEXT("sprint"));
            const float Pace=(WalkF && WalkF->Speed>.15f)?WalkF->Speed:2.1f;
            const float Fast=(RunF && RunF->Speed>.15f)?RunF->Speed:5.1f;
            const float Rush=RunF ? Smooth((Speed-Pace)/FMath::Max(.4f,Fast-Pace)) : 0.f;
            const float Maxed=Sprint ? Smooth((Speed-Fast)/FMath::Max(.4f,Sprint->Speed-Fast))*Unit(Forward/FMath::Max(.1f,Speed)) : 0.f;
            struct FSample { const FClip* Clip; float Weight; };
            FSample Samples[5] = {
                {R.Clip(Walk[A]),(1-Axis)*(1-Rush)*(1-Maxed)},
                {R.Clip(Walk[Next]),Axis*(1-Rush)*(1-Maxed)},
                {R.Clip(Run[A]),(1-Axis)*Rush*(1-Maxed)},
                {R.Clip(Run[Next]),Axis*Rush*(1-Maxed)},
                {Sprint,Maxed}
            };
            float Stride=0.f, Weight=0.f, Best=-1.f;
            for (int32 I=0; I<5; ++I)
            {
                FSample& S=Samples[I];
                if (!S.Clip) S.Clip=I>1 && RunF?RunF:WalkF;
                if (!S.Clip || S.Weight<.0005f) continue;
                if (S.Weight>Best) { Named=S.Clip; Best=S.Weight; }
                const float Reference=S.Clip->Speed>.1f ? S.Clip->Speed : (I>1 ? Fast : Pace);
                Stride+=S.Weight*Reference*S.Clip->Seconds;
            }
            const float Cadence=FMath::Clamp(Speed/FMath::Max(.35f,Stride*R.Scale),.54f,2.8f);
            Phase=FMath::Fmod(Phase+Delta*Cadence,1.f);
            for (const FSample& S:Samples)
            {
                if (!S.Clip || S.Weight<.0005f) continue;
                Weight+=S.Weight;
                R.Sample(*S.Clip,S.Clip->StrideTime(Phase),Pose,S.Weight/Weight);
            }
            return Changed;
        }
    };

    struct FFoot
    {
        FVector Anchor = FVector::ZeroVector;
        bool Planted = false;
        float Blend = 0.f;

        // Use the captured knee plane as pole, stopping a foot on the floor
        // during its support interval. Release it early on sharp turns.
        void Place(const FRig& R, TArray<FTransform>& Pose, const FTransform& Actor, int32 Side,
            float Phase, float Speed, bool Stand, bool Enabled, float Delta)
        {
            if (!Enabled && Blend==0.f) { Planted=false; return; }
            const int32 Hip=R.Thigh[Side], Knee=R.Calf[Side], Foot=R.Foot[Side];
            const FTransform Top=R.Joint(Pose,Hip), Mid=R.Joint(Pose,Knee), End=R.Joint(Pose,Foot);
            const FVector A=Top.GetLocation(), B=Mid.GetLocation(), C=End.GetLocation();
            const double L1=(B-A).Size(), L2=(C-B).Size();
            if (L1<1 || L2<1) return;
            const double Ground=R.Joint(R.Rest,Foot).GetLocation().Z;
            const float Swing=FMath::Fmod(Phase+.5f*Side,1.f);
            const float Duty=FMath::Clamp(.52f-.04f*Speed,.225f,.49f);
            const bool Support=Enabled && (Stand || Swing<Duty);
            FVector Target=C;
            if (Support)
            {
                if (!Planted || (Actor.InverseTransformPosition(Anchor)-C).Size2D()>(L1+L2)*.24)
                {
                    FVector Plant=C;
                    Plant.Z=Ground;
                    Anchor=Actor.TransformPosition(Plant);
                }
                Target=Actor.InverseTransformPosition(Anchor);
                Planted=true;
            }
            else
            {
                if (Blend>.01f) Target=Actor.InverseTransformPosition(Anchor);
                Planted=false;
            }
            Blend=FMath::FInterpConstantTo(Blend,Support?1.f:0.f,Delta,Support?18.f:15.f);
            if (!Enabled && Blend==0.f) return;
            const float Weight=Blend*Blend;
            FVector Goal=FMath::Lerp(C,Target,Weight);
            if (Enabled) Goal.Z=FMath::Max(Goal.Z,Ground-1.25);
            const FVector Axis=(Goal-A).GetSafeNormal();
            if (Axis.IsNearlyZero()) return;
            const double D=FMath::Clamp((Goal-A).Size(),FMath::Abs(L1-L2)+.05,L1+L2-.06);
            const double Along=(L1*L1-L2*L2+D*D)/(2*D);
            const FVector CurrentPlane=(B-A)-Axis*FVector::DotProduct(B-A,Axis);
            const FVector Fallback=FVector(1,Side==0?-.16:.16,0).GetSafeNormal();
            const FVector Bend=CurrentPlane.SizeSquared()<1 ? Fallback : CurrentPlane.GetSafeNormal();
            const FVector Pole=(Bend-Axis*FVector::DotProduct(Bend,Axis)).GetSafeNormal();
            const FVector NewKnee=A+Axis*Along+Pole*FMath::Sqrt(FMath::Max(0.,L1*L1-Along*Along));
            const FVector NewAnkle=A+Axis*D;
            const FQuat NewTop=FQuat::FindBetweenVectors(B-A,NewKnee-A)*Top.GetRotation();
            const FQuat NewMid=FQuat::FindBetweenVectors(C-B,NewAnkle-NewKnee)*Mid.GetRotation();
            const FQuat Parent=R.Joint(Pose,R.Parents[Hip]).GetRotation();
            Pose[Hip].SetRotation((Parent.Inverse()*NewTop).GetNormalized());
            Pose[Knee].SetRotation((NewTop.Inverse()*NewMid).GetNormalized());
            Pose[Foot].SetRotation((NewMid.Inverse()*End.GetRotation()).GetNormalized());
        }
    };

    static void DrapeHem(const FRig& R, TArray<FTransform>& Pose)
    {
        if (!R.HasLegs || R.Hem[0][0]<0) return;
        const FTransform Waist=R.Joint(Pose,R.Pelvis);
        const auto Point = [&](int32 I) { return Waist.InverseTransformPosition(R.Joint(Pose,I).GetLocation()); };
        const FVector L=Point(R.Foot[0]), Right=Point(R.Foot[1]), KL=Point(R.Calf[0]), KR=Point(R.Calf[1]);
        const FVector ToeL=Point(R.Bone(TEXT("ball_l"))), ToeR=Point(R.Bone(TEXT("ball_r")));
        const FVector Diff=L-Right;
        const double Lift=FMath::Max(0.,FMath::Min(L.Z,Right.Z)+81.);
        const float Stride=Unit(float((Diff+FVector(0,39,0)).Size()*.037));
        for (int32 I=0; I<8; ++I)
        {
            const int32 A=R.Hem[I][0], B=R.Hem[I][1];
            if (A<0 || B<0) continue;
            const FVector Norm(FMath::Cos(I*PI/4.f),-FMath::Sin(I*PI/4.f),0);
            const float Pick=Unit(float(.5+.032*(Diff|Norm)));
            const FVector F=FMath::Lerp(Right,L,Pick);
            const FVector K=FMath::Lerp(KR,KL,Unit(float(.5+.029*((KL-KR)|Norm))));
            const double Toe=FMath::Max(0.,FMath::Lerp(ToeR.X-Right.X,ToeL.X-L.X,Pick));
            const FVector Bottom((F.X+4.8*Norm.X-.5+.41*Toe)*Stride,(F.Y-9.8*Norm.Y)*Stride,Lift);
            const FVector Knee((K.X-2.6)*Stride,(K.Y-11.4*Norm.Y)*Stride,FMath::Max(0.,FMath::Max(KL.Z,KR.Z)+37.)*.55);
            const FVector Middle=Bottom*.57+Knee*.43;
            Pose[A].SetTranslation(R.Rest[A].GetLocation()+Middle);
            Pose[B].SetTranslation(R.Rest[B].GetLocation()+Bottom-Middle);
        }
    }
}
