namespace VigilActorArt
{
    // Link positions are in world centimetres. A grip is a pin, not an emitter.
    // The portion which has struck the floor stays behind when the boss turns.
    struct FChain
    {
        static constexpr int32 DragCount=15, Total=44;
        static constexpr double Pitch=36.2, Floor=17.75;
        FVector P[DragCount+1], Old[DragCount+1];
        FVector Across=FVector::UpVector;
        bool Started=false;
        float LastStep=1.f/120.f;
        int32 Used=0;
        FVector Start=FVector::ZeroVector, End=FVector::ZeroVector;

        void Link(const FRig& R,TArray<FTransform>& Pose,const FVector& A,const FVector& B,float Twist=0.f)
        {
            if (Used>=Total || !Pose.IsValidIndex(R.Chain+Used)) return;
            const FVector D=B-A;
            const double Length=D.Size();
            if (Length<.05) return;
            const FVector Dir=D/Length;
            if (!Used || FMath::Abs(Dir|Across)>.989) Across=FVector::UpVector;
            if (FMath::Abs(Dir|Across)>.989) Across=FVector::ForwardVector;
            // Parallel-transport the transverse axis to avoid flipping oval links
            // at vertical tangents. Adjacent irons bear on alternate faces.
            Across=(Across-Dir*(Dir|Across)).GetSafeNormal();
            const double Roll=(Used&1)*UE_HALF_PI+.32+.12*FMath::Sin(Used*4.)+Twist;
            const FQuat Facing=FRotationMatrix::MakeFromYZ(Dir,Across).ToQuat();
            const FQuat Rotation=FQuat(Dir,Roll)*Facing;
            Pose[R.Chain+Used]=FTransform(Rotation,(A+B)*.5,FVector(1,(Length+11.4)/47.6,1));
            ++Used;
        }

        void String(const FRig& R,TArray<FTransform>& Pose,const FVector& A,const FVector& B,
                    int32 Capacity,double Sag,double Roll)
        {
            const int32 N=FMath::Clamp(FMath::CeilToInt((A-B).Size()/35.5),1,Capacity);
            FVector Prior=A;
            for (int32 I=1;I<=N;++I)
            {
                const double T=double(I)/N;
                FVector Next=FMath::Lerp(A,B,T);
                if (I<N) Next.Z=FMath::Max(Floor,Next.Z-Sag*FMath::Sin(T*UE_PI));
                Link(R,Pose,Prior,Next,float(Roll*FMath::Sin(1.42*(I-.5))));
                Prior=Next;
            }
        }

        void Drag(const FRig& R,TArray<FTransform>& Pose,const FTransform& Actor,bool Released,float Delta)
        {
            const FVector Grip=Actor.TransformPosition(Start);
            if (!Started || (!Released && (P[0]-Grip).SizeSquared()>400.*400.))
            {
                for (int32 I=0;I<=DragCount;++I)
                {
                    P[I]=Grip+Actor.TransformVectorNoScale(FVector(-Pitch*.72*I,Pitch*.37*I,-Pitch*.8*I));
                    P[I].Z=FMath::Max(Floor,P[I].Z);
                    Old[I]=P[I];
                }
                Started=true;
            }
            const int32 Steps=FMath::Max(1,FMath::CeilToInt(Delta*120.f));
            const float H=Delta/Steps;
            for (int32 K=0; K<Steps && H>0; ++K)
            {
                if (!Released) { Old[0]=P[0]; P[0]=Grip; }
                for (int32 I=Released?0:1;I<=DragCount;++I)
                {
                    const FVector Speed=((P[I]-Old[I])*(H/LastStep)*FMath::Exp(-H*(P[I].Z<=Floor+.1?16.f:1.7f))).GetClampedToMaxSize(3000*H);
                    Old[I]=P[I]; P[I]+=Speed; P[I].Z-=1700*H*H;
                }
                LastStep=H;
                for (int32 Pass=0;Pass<12;++Pass)
                {
                    for (int32 J=0;J<DragCount;++J)
                    {
                        const int32 I=(Pass&1)?J:DragCount-1-J;
                        const bool Free=I>0 || Released;
                        const FVector D=P[I+1]-P[I];
                        const FVector Correction=D*((1-Pitch/FMath::Max(.001,D.Size()))*(Free?.5:1.));
                        if (Free) { P[I]+=Correction; P[I].Z=FMath::Max(Floor,P[I].Z); }
                        P[I+1]-=Correction; P[I+1].Z=FMath::Max(Floor,P[I+1].Z);
                    }
                }
            }
            End=Actor.InverseTransformPosition(P[DragCount]);
            for (int32 I=0;I<DragCount;++I)
                Link(R,Pose,Actor.InverseTransformPosition(P[I]),Actor.InverseTransformPosition(P[I+1]));
        }

        void Step(const FRig& R,TArray<FTransform>& Pose,const FVigilBody& B,int32 Tick,const FTransform& Actor,float Delta,float Fraction)
        {
            Start=R.At(Pose,TEXT("handR"));
            const FVector Other=R.At(Pose,TEXT("handL"));
            const FName A=B.Action;
            const bool Low=A==TEXT("sweep_low"), High=A==TEXT("sweep_high");
            const bool Anchor=A==TEXT("anchor") || A==TEXT("anchor_loop");
            const bool Guided=Low || High || A==TEXT("slam") || A==TEXT("hook") || Anchor;
            Used=0;
            if (!Guided) Drag(R,Pose,Actor,A==TEXT("death")||A==TEXT("anchor_break")||A==TEXT("executed"),Delta);
            else
            {
                const float Age=float(FMath::Max(0,Tick-B.ActionTick))+Fraction;
                const float U=Unit(float(Age-B.Windup)/FMath::Max(1,B.Active));
                const float Feed=Smooth((float(Age)/FMath::Max(1,B.Windup)-.29f)/.71f);
                const float Reel=Smooth(float(Age-B.Windup-B.Active)/FMath::Max(1,B.Recovery));
                const float Extended=A==TEXT("anchor_loop")?1.f:Feed*(1.f-Reel);
                const float Angle=(Low?1.f:-1.f)*(U-.5f)*FMath::DegreesToRadians(200.f);
                FVector Target(400.,0,18.);
                if (Low || High) Target=FVector(680*FMath::Cos(Angle),-680*FMath::Sin(Angle),(Low?36:158)+11*FMath::Sin(UE_PI*U));
                else if (A==TEXT("slam")) Target=FVector(1100.,0,18.+440.*FMath::Sin(Feed*UE_PI));
                else if (A==TEXT("hook")) Target=FVector(1300.,0,105.-35.*U);
                End=FMath::Lerp(FVector(Start.X-55.,Start.Y+116.,Floor),Target,Extended);
                const FVector Root=Anchor?FMath::Lerp(Start,FVector(0,0,18),Extended):Start;
                String(R,Pose,Other,Start,7,34.,.2);
                if (Anchor) String(R,Pose,Start,Root,9,14.,.16);
                String(R,Pose,Root,End,Total-Used,32.*(1.-Extended),.14+Extended*.26);
                // The tail inherits its last laid-out positions on release.
                for (int32 I=0;I<=DragCount;++I)
                    Old[I]=P[I]=Actor.TransformPosition(FMath::Lerp(Start,End,double(I)/DragCount));
                Started=true;
            }
            for (int32 I=Used;I<Total && Pose.IsValidIndex(R.Chain+I);++I)
                Pose[R.Chain+I]=FTransform(FQuat::Identity,Start,FVector(.00001));
        }
    };

    struct FEquipment
    {
        float Slide=0.f, Fold=0.f;
        bool Nocked=false;
        FVector StringPoint=FVector::ZeroVector;
        FVector Tip=FVector::ZeroVector, Base=FVector::ZeroVector;
        TUniquePtr<FChain> Chain;

        static float TargetFace(const FVigilFrame& Frame,const FVigilBody& B)
        {
            float Surface=10000.f;
            const float Sin=FMath::Sin(B.Yaw), Cos=FMath::Cos(B.Yaw);
            for (const auto& T:Frame.Bodies)
            {
                if (!T.Live() || T.IsHero()==B.IsHero()) continue;
                const float Ahead=(T.X-B.X)*Sin+(T.Z-B.Z)*Cos;
                const float Side=(T.X-B.X)*Cos-(T.Z-B.Z)*Sin;
                if (Ahead<=0.f || Ahead>T.Radius+3.6f || FMath::Abs(Side)>T.Radius+.32f) continue;
                const float Front=Ahead-FMath::Sqrt(FMath::Max(0.f,T.Radius*T.Radius-Side*Side));
                Surface=FMath::Min(Surface,Front*100.f);
            }
            return Surface;
        }

        // Move a wrist or ankle with a two-bone solve. Keep the end rotation
        // and preserve the bend plane except when retracting the spear.
        static void PlaceEnd(const FRig& R,TArray<FTransform>& Pose,int32 Hand,const FVector& OffsetCm,bool Retract)
        {
            if (Hand<0 || OffsetCm.SizeSquared()<.000001) return;
            const int32 Lower=R.Parents[Hand];
            const int32 Upper=Lower<0 ? INDEX_NONE : R.Parents[Lower];
            if (Upper<1) return;
            const FTransform Arm=R.Joint(Pose,Upper), Elbow=R.Joint(Pose,Lower), Palm=R.Joint(Pose,Hand);
            const FVector A=Arm.GetLocation(), B=Elbow.GetLocation(), C=Palm.GetLocation();
            const double L1=(B-A).Size(), L2=(C-B).Size();
            if (L1<.5 || L2<.5) return;
            const FVector Goal=C+OffsetCm;
            const FVector Line=(Goal-A).GetSafeNormal();
            const FVector Side=Retract?FVector(0,1,-.62):B-A;
            const FVector Pole=(Side-Line*(Side|Line)).GetSafeNormal();
            if (Line.IsNearlyZero() || Pole.IsNearlyZero()) return;
            const double D=FMath::Clamp((Goal-A).Size(),FMath::Abs(L1-L2)+.02,L1+L2-.02);
            const double Along=(L1*L1-L2*L2+D*D)/(2*D);
            const FVector Offset=A+Line*Along+Pole*FMath::Sqrt(FMath::Max(0.,L1*L1-Along*Along));
            const FQuat NewUpper=FQuat::FindBetweenVectors(B-A,Offset-A)*Arm.GetRotation();
            const FQuat NewLower=FQuat::FindBetweenVectors(C-B,A+Line*D-Offset)*Elbow.GetRotation();
            const float Alpha=Retract?Smooth(float(OffsetCm.Size())/9.f):1.f;
            const FQuat InSpace=FQuat::Slerp(Arm.GetRotation(),NewUpper,Alpha);
            const FQuat OutSpace=FQuat::Slerp(Elbow.GetRotation(),NewLower,Alpha);
            Pose[Upper].SetRotation((R.Joint(Pose,R.Parents[Upper]).GetRotation().Inverse()*InSpace).GetNormalized());
            Pose[Lower].SetRotation((InSpace.Inverse()*OutSpace).GetNormalized());
            Pose[Hand].SetRotation((OutSpace.Inverse()*Palm.GetRotation()).GetNormalized());
        }

        // Key poses already grip the same object. Interpolating two independent
        // arms during a hard cut, however, can pull one hand off its handle.
        // Keep the authored slide along the shaft, correcting only radial error.
        static void Support(const FRig& R,TArray<FTransform>& Pose,const FVigilBody& B)
        {
            if (!R.Sockets.Contains(TEXT("support")) || R.HandL<0 || B.Action==TEXT("down") ||
                B.Action==TEXT("revive") || B.Action==TEXT("death") || B.Action==TEXT("executed")) return;
            const FVector Rear=R.At(Pose,TEXT("handR"));
            const FVector Front=R.At(Pose,TEXT("handL"));
            const FVector Axis=(R.At(Pose,TEXT("support"))-Rear).GetSafeNormal();
            if (Axis.IsNearlyZero()) return;
            const bool Axe=R.Kind==TEXT("varangian"), Mattock=R.WeaponSet==TEXT("mattock");
            const double Low=(Mattock?30.:Axe?31.2:35.4)/R.Scale, High=(Mattock?52.5:Axe?54.8:55.8)/R.Scale;
            double Span=FMath::Clamp((Front-Rear)|Axis,Low,High);
            const int32 Fore=R.Parents[R.HandL], Arm=Fore<0?INDEX_NONE:R.Parents[Fore];
            if (Arm<1) return;
            const FVector Shoulder=R.Joint(Pose,Arm).GetLocation();
            const FVector Elbow=R.Joint(Pose,Fore).GetLocation();
            const FVector Wrist=R.Joint(Pose,R.HandL).GetLocation();
            const double Reach=(Elbow-Shoulder).Size()+(Wrist-Elbow).Size()-.04;
            const FVector ToGrip=Rear+(Wrist-Front)-Shoulder;
            const double Centre=-(ToGrip|Axis);
            const double RadiusSq=Reach*Reach-ToGrip.SizeSquared()+Centre*Centre;
            if (RadiusSq>0)
            {
                const double Radius=FMath::Sqrt(RadiusSq);
                const double Min=FMath::Max(Low,Centre-Radius), Max=FMath::Min(High,Centre+Radius);
                if (Max>Min) Span=FMath::Clamp(Span,Min,Max);
            }
            const FVector Correction=Rear+Axis*Span-Front;
            if (Correction.SizeSquared()<45.*45.) PlaceEnd(R,Pose,R.HandL,Correction,false);
        }

        static void Crossbow(const FRig& R,TArray<FTransform>& Pose)
        {
            // The foregrip is also the cocking lever. Its animated child
            // socket carries the palm through the draw and back under the rail.
            const FName Handle=R.Sockets.Contains(TEXT("leverGrip"))?TEXT("leverGrip"):TEXT("support");
            if (!R.Sockets.Contains(Handle)) return;
            const FVector Delta=R.At(Pose,Handle)-R.At(Pose,TEXT("handL"));
            if (Delta.SizeSquared()<45.*45.) PlaceEnd(R,Pose,R.HandL,Delta,false);
        }

        static void WiderTurn(const FRig& R,TArray<FTransform>& Pose,const FVigilBody& B,float Since)
        {
            // Only the player has the talent. His mirror keeps the ordinary
            // arc. Swivel hips, shield and shaft together around the fighter's
            // stance, restoring each ankle to its animated contact point.
            if (B.Kind!=TEXT("martim") || B.Active<=1 || !B.Build.Talents.Contains(TEXT("wide"))) return;
            const float U=Since-B.Windup,Last=float(B.Active-1);
            const float Width=U<0.f?-Smooth(1.f+U/10.f):
                U>Last?1.f-Smooth((U-Last)/10.f):2.f*U/Last-1.f;
            if (FMath::Abs(Width)<.00001f || R.Pelvis<1 || !R.HasLegs) return;
            FTransform Saved[2];
            for (int32 I=0; I<2; ++I) Saved[I]=R.Joint(Pose,R.Foot[I]);
            const FQuat Turn(FVector::UpVector,FMath::DegreesToRadians(-12.75f*Width));
            const FTransform Parent=R.Joint(Pose,R.Parents[R.Pelvis]);
            const FTransform Hip=R.Joint(Pose,R.Pelvis);
            Pose[R.Pelvis].SetRotation((Parent.GetRotation().Inverse()*Turn*Hip.GetRotation()).GetNormalized());
            Pose[R.Pelvis].SetTranslation(Parent.InverseTransformPosition(Turn.RotateVector(Hip.GetLocation())));
            for (int32 I=0; I<2; ++I)
            {
                const int32 End=R.Foot[I];
                PlaceEnd(R,Pose,End,Saved[I].GetLocation()-R.Joint(Pose,End).GetLocation(),false);
                Pose[End].SetRotation((R.Joint(Pose,R.Parents[End]).GetRotation().Inverse()*Saved[I].GetRotation()).GetNormalized());
            }
        }

        void Spear(const FRig& R,TArray<FTransform>& Pose,const FVigilBody& B,int32 Tick,float Surface,float Delta,float Fraction=0.f)
        {
            const bool Thrust=B.Action==TEXT("thrust_1") || B.Action==TEXT("thrust_2") || B.Action==TEXT("heavy")
                || B.Action==TEXT("guard_thrust") || B.Action==TEXT("execute");
            const float Age=float(FMath::Max(Tick,B.FrozenUntil)-B.ActionTick-B.Windup)+Fraction;
            const bool Contact=Thrust && Age>=-1 && Age<=B.Active;
            float Want=0.f;
            const FVector Authored=Pose[R.Primary].GetLocation()-R.Rest[R.Primary].GetLocation();
            if (Surface>400.f && FMath::Abs(Slide)<.1f && Fold<.02f && Authored.IsNearlyZero()) return;
            FVector Point=R.At(Pose,TEXT("weaponTip"));
            const FVector Butt=R.At(Pose,TEXT("weaponBase"));
            FVector Axis=(Point-Butt).GetSafeNormal();
            const bool Near=Axis.X>.5 && Surface<310.f && (Thrust || B.Action==TEXT("locomotion") || B.Action==TEXT("guard"));
            const float Align=Thrust?Smooth((Age+5.f)/5.f)*Smooth((B.Active+6.f-Age)/6.f):0.f;
            const float Clear=Thrust?Align:1.f;
            const float Depth=5.f+12.f*Align;
            const float Keyed=float(R.Joint(Pose,R.Parents[R.Primary]).TransformVector(Authored)|Axis);
            const float Available=FMath::Max(0.f,110.f+Keyed);
            const bool Carry=B.Action==TEXT("locomotion");
            const float Shorten=Near?Clear*FMath::Clamp(float(Point.X-Surface-Depth-FMath::Min(96.f,Available-2.f)*Axis.X),0.f,Carry?12.f:52.f):0.f;
            if (Delta>0.f) Fold=Contact?Shorten:FMath::Lerp(Fold,Shorten,Ease(Shorten>Fold?28.f:18.f,Delta));
            if (Fold>.02f)
            {
                // A low carry folds beside the ribs, away from the sleeve.
                PlaceEnd(R,Pose,R.HandR,FVector(-Fold,Carry?Fold:0.f,0),!Carry);
                Point=R.At(Pose,TEXT("weaponTip"));
            }
            if (Near)
            {
                const float WithinReach=Smooth(float(Point.X-Surface+35.)/25.f);
                if (Align*WithinReach>0.f && R.HandR>=0)
                {
                    // Pulling a tilted shaft along its own axis can displace
                    // the point sideways at close range. Turn the fist with
                    // the weapon about the real wrist. The grip has a small
                    // radial offset from that pivot, so account for it before
                    // solving for the available front length.
                    const FTransform Hand=R.Joint(Pose,R.HandR);
                    const FVector Palm=R.At(Pose,TEXT("handR"))-Hand.GetLocation();
                    // Keep the point on the weapon side of the raised shield
                    // and leave space for the tunic at the tucked wrist.
                    const float Lateral=B.Action==TEXT("guard_thrust")?16.f:
                        B.Action==TEXT("heavy")?14.5f:0.f;
                    const FVector Target=FVector(Surface+Depth,Lateral*Smooth((180.f-Surface)/70.f),115)-Hand.GetLocation();
                    const double Axial=Palm|Axis;
                    const double Span=FMath::Sqrt(FMath::Max(0.,Target.SizeSquared()-Palm.SizeSquared()+Axial*Axial))-Axial;
                    const FQuat Aim=FQuat::FindBetweenVectors(Palm+Axis*FMath::Max(64.,Span),Target);
                    const double Angle=Aim.AngularDistance(FQuat::Identity);
                    const double Weight=Align*WithinReach*FMath::Min(1.,.39/FMath::Max(.001,Angle));
                    const FQuat Turn=FQuat::Slerp(FQuat::Identity,Aim,Weight);
                    const FQuat Parent=R.Joint(Pose,R.Parents[R.HandR]).GetRotation();
                    Pose[R.HandR].SetRotation((Parent.Inverse()*Turn*Hand.GetRotation()).GetNormalized());
                    Point=R.At(Pose,TEXT("weaponTip"));
                    Axis=(Point-R.At(Pose,TEXT("weaponBase"))).GetSafeNormal();
                }
                Want=Clear*FMath::Clamp(float((Point.X-Surface-Depth)/FMath::Max(.35,Axis.X)),0.f,Available);
            }
            if (Delta>0.f) Slide=(Contact || Want>Slide)?Want:FMath::Lerp(Slide,Want,Ease(14.f,Delta));
            // The close poses already draw up to 59 cm through the grip.
            // Allow only the remaining room in front of the tier bindings.
            Slide=FMath::Min(Slide,Available);
            if (FMath::Abs(Slide)<.1f) Slide=0;
            for (const FProp& P:R.Props) if (P.Key==TEXT("primary") || P.Slot==0)
            {
                const FTransform Parent=R.Joint(Pose,R.Parents[P.Bone]);
                Pose[P.Bone].AddToTranslation(Parent.InverseTransformVector(-Axis*Slide));
                if (P.Bone!=R.Primary) Pose[P.Bone].AddToTranslation(Authored);
            }
        }

        void Bow(const FRig& R,TArray<FTransform>& Pose,const FClip* C,float Time)
        {
            Nocked=C && C->Nock>=0 && Time>=C->Nock && (C->Release<0 || Time<C->Release);
            float Draw=0.f;
            if (Nocked)
            {
                const float Pull=C->DrawFull>C->DrawStart?Smooth((Time-C->DrawStart)/(C->DrawFull-C->DrawStart)):1.f;
                Draw=Unit(FMath::Lerp(C->StartDraw,C->Draw,Pull));
                if (C->Name==TEXT("guard")) Draw=.25f;
            }
            else if (C && C->Release>=0 && Time>C->Release)
                Draw=C->Draw*(1.f-Smooth((Time-C->Release)/.043f));
            for (const FPoint& Flex:R.Flex) Pose[Flex.Bone].AddToTranslation(Flex.Local*Draw);
            const FTransform BowFrame=R.Joint(Pose,R.Primary);
            const FVector Nock=Nocked?BowFrame.InverseTransformPosition(R.At(Pose,TEXT("handR"))):FVector(-13.125,0,3.3);
            StringPoint=BowFrame.TransformPosition(Nock);
            for (int32 I=0;I<2;++I)
            {
                const double Sign=I==1?1.:-1.;
                const FVector Target(-13.125-17.9*Draw,0,Sign*(67.5-7.9*Draw));
                const FVector Axis=Target-Nock;
                const FQuat Rot=FQuat::FindBetweenNormals(FVector(0,0,Sign),Axis.GetSafeNormal());
                const FVector Scale(1,1,Axis.Size()/67.5);
                const FVector Center(-13.125,0,Sign*33.75);
                const FVector Offset=(Target+Nock)*.5-Rot.RotateVector(Center*Scale);
                Pose[R.Cord[I]]=FTransform(Rot,Offset,Scale);
                (I==1?Tip:Base)=BowFrame.TransformPosition(Target);
            }
        }

        void Apply(const FRig& R,TArray<FTransform>& Pose,const FVigilBody& B,int32 Tick,const FTransform& Actor,
                   const FClip* C,float Time,float Surface,float Delta,float Fraction=0.f)
        {
            if (R.Kind==TEXT("sounder"))
            {
                // The two shafts pivot at the rowlocks. Resolve the small
                // mismatch between interpolated arm and oar rotations with
                // the existing two-bone solve, keeping the wrists oriented.
                PlaceEnd(R,Pose,R.Bone(TEXT("handR")),R.At(Pose,TEXT("gripR"))-R.At(Pose,TEXT("handR")),false);
                PlaceEnd(R,Pose,R.Bone(TEXT("handL")),R.At(Pose,TEXT("gripL"))-R.At(Pose,TEXT("handL")),false);
            }
            if (R.Chain>=0)
            {
                if (!Chain) Chain=MakeUnique<FChain>();
                Chain->Step(R,Pose,B,Tick,Actor,Delta,Fraction);
                Tip=Chain->End; Base=Chain->Start;
            }
            if (R.Primary>=0 && B.Action!=TEXT("flask"))
            {
                if (R.Bundle!=TEXT("toxotes"))
                    for (const auto& P:R.Grip) Pose[P.Key].SetRotation(P.Value);
                if (R.Kind==TEXT("varangian") || R.Kind==TEXT("alchemist") || R.WeaponSet==TEXT("mattock")) Support(R,Pose,B);
                if (R.WeaponSet==TEXT("crossbow")) Crossbow(R,Pose);
                if (R.Bundle==TEXT("martim")) Spear(R,Pose,B,Tick,Surface,Delta,Fraction);
                if (R.Cord[0]>=0 && R.Cord[1]>=0) Bow(R,Pose,C,Time);
            }
            for (const FProp& P:R.Props) if (!P.Visible(B)) Pose[P.Bone].SetScale3D(FVector(.00001));
            if (B.Kind==TEXT("quadriga"))
            {
                const bool LastHorse=FMath::CountBits(uint32(B.Variant&15))==3;
                for (int32 I=0;I<4;++I)
                {
                    const int32 Bone=R.Horse[I];
                    if (Bone<0) continue;
                    if (B.Variant&(1<<I)) Pose[Bone].SetScale3D(FVector(.00001));
                    else if (LastHorse)
                    {
                        const double Sign=(I&1)?1.:-1.;
                        const double Angle=FMath::DegreesToRadians(I<2?30.:5.)*Sign;
                        const double Lateral=(I<2?42.:16.)*Sign;
                        const FTransform Parent=R.Joint(Pose,R.Parents[Bone]);
                        Pose[Bone].AddToTranslation(Parent.InverseTransformVector(FVector(0,Lateral,0)));
                        const FQuat Converge(Parent.InverseTransformVectorNoScale(FVector::UpVector),Angle);
                        Pose[Bone].SetRotation((Converge*Pose[Bone].GetRotation()).GetNormalized());
                    }
                }
                if (LastHorse && R.Chariot>=0) Pose[R.Chariot].SetScale3D(FVector(.00001));
            }
        }

        bool Get(const FRig& R,FName Name,FVector& Local) const
        {
            if (Name==TEXT("string") && R.Cord[0]>=0) { Local=StringPoint; return true; }
            if (Name==TEXT("arrowNock") && R.Cord[0]>=0 && Nocked) { Local=StringPoint; return true; }
            if (Chain || R.Cord[0]>=0)
            {
                if (Name==TEXT("weaponTip")) { Local=Tip; return true; }
                if (Name==TEXT("weaponBase")) { Local=Base; return true; }
            }
            return false;
        }
    };
}
