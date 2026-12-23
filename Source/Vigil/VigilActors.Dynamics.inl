namespace VigilActorArt
{
    // All offsets are visual. Each evaluation starts from the current blended
    // animation, never the spring-adjusted pose published on the previous frame.
    struct FBodyDynamics
    {
        enum ELink { Hip, Lower, Middle, Chest, Neck, Head, UpperL, UpperR, ForeL, ForeR, KneeL, KneeR, Count };
        struct FLink
        {
            int32 Bone=INDEX_NONE;
            float Height=0, Share=0, Rate=0, Side=0;
            FVector P=FVector::ZeroVector,V=FVector::ZeroVector;

            void Advance(float Dt)
            {
                if (Dt<=0.f || (P.SizeSquared()+V.SizeSquared())<1.e-12) return;
                // Analytic damped oscillator. A pair of half-frame steps has
                // the same result as one full step, including the overshoot.
                const float D=.565f*Rate, W=.8250909f*Rate;
                const float Decay=FMath::Exp(-D*Dt), K=Decay*FMath::Sin(W*Dt)/W;
                const float C=Decay*FMath::Cos(W*Dt);
                const FVector Next=P*(C+D*K)+V*K;
                V=V*(C-D*K)-P*(Rate*Rate*K);
                P=Next.GetClampedToMaxSize(.42);
            }
        };
        FLink Links[Count];
        int32 Feet[4]={INDEX_NONE,INDEX_NONE,INDEX_NONE,INDEX_NONE};
        int32 Wrists[2]={INDEX_NONE,INDEX_NONE};
        float Mass=1.f,Time=0.f,SinceHit=2.f;
        float LastX=0.f,LastZ=0.f,LastY=0.f,Pitch=0.f,Bank=0.f,Twist=0.f,Lead=0.f,Drag=0.f,Dip=0.f;
        int32 Hits=0;
        bool Enabled=false,Hound=false,Flying=false,Coupled=false,Moving=false;

        void Init(const FRig& R,const FVigilBody& B)
        {
            const FName K=B.Kind;
            Hound=K==TEXT("gilt_hound");
            Flying=K==TEXT("lamp_moth");
            const bool Shield=K==TEXT("bronze_sentinel"), Stone=K==TEXT("marble_mourner");
            Enabled=B.IsHero() || K==TEXT("drowned_oarsman") || K==TEXT("cinder_archer") || Hound || Flying || Shield || Stone;
            if (!Enabled) return;
            Mass=K==TEXT("toxotes")?.83f:K==TEXT("kandelaptes")?1.05f:K==TEXT("varangian")?1.2f:
                K==TEXT("alchemist")?1.07f:K==TEXT("drowned_oarsman")?1.14f:K==TEXT("cinder_archer")?.74f:
                Shield?1.6f:Hound?.80f:Flying?.68f:Stone?1.45f:1.f;
            Coupled=K==TEXT("toxotes") || K==TEXT("varangian") || K==TEXT("alchemist") ||
                K==TEXT("drowned_oarsman") || K==TEXT("cinder_archer") || !R.WeaponSet.IsNone();
            Time=B.Id*.72f;
            LastX=B.Vx; LastZ=B.Vz; LastY=B.Y;
            auto Add=[&](int32 I,float Height,float Share,float Rate,float Side,std::initializer_list<FName> Names)
            {
                for (FName Name:Names)
                {
                    const int32 Joint=R.Bone(Name);
                    if (Joint>0) { Links[I]={Joint,Height,Share,Rate,Side}; break; }
                }
            };
            Add(Hip,.50f,.24f,16,0,{TEXT("pelvis"),TEXT("hips"),TEXT("hip"),TEXT("body"),TEXT("thorax")});
            Add(Lower,.61f,.24f,17,0,{TEXT("spine_01"),TEXT("back")});
            Add(Middle,.71f,.34f,19,0,{TEXT("spine_02")});
            Add(Chest,.78f,R.Bone(TEXT("spine_03"))>=0?.42f:1.f,20,0,{TEXT("spine_03"),TEXT("chest"),TEXT("abdomen")});
            Add(Neck,.87f,.28f,22,0,{TEXT("neck_01"),TEXT("neck")});
            Add(Head,.94f,.38f,23,0,{TEXT("head")});
            Add(UpperL,.76f,.72f,18,1,{TEXT("upperarm_l"),TEXT("armL"),TEXT("wingL")});
            Add(UpperR,.76f,.72f,18,-1,{TEXT("upperarm_r"),TEXT("armR"),TEXT("wingR")});
            Add(ForeL,.63f,.44f,22,1,{TEXT("lowerarm_l"),TEXT("elbowL"),TEXT("shieldL")});
            Add(ForeR,.63f,.44f,22,-1,{TEXT("lowerarm_r"),TEXT("elbowR"),TEXT("shieldR")});
            Add(KneeL,.28f,.52f,17,1,{TEXT("calf_l"),TEXT("shinL"),TEXT("knee1")});
            Add(KneeR,.28f,.52f,17,-1,{TEXT("calf_r"),TEXT("shinR"),TEXT("knee-1")});
            Wrists[0]=R.Bone(TEXT("hand_l")); Wrists[1]=R.Bone(TEXT("hand_r"));
            Feet[0]=R.Bone(Hound?TEXT("hock1"):Shield?TEXT("footL"):TEXT("foot_l"));
            Feet[1]=R.Bone(Hound?TEXT("hock-1"):Shield?TEXT("footR"):TEXT("foot_r"));
            if (Hound) { Feet[2]=R.Bone(TEXT("wrist1")); Feet[3]=R.Bone(TEXT("wrist-1")); }
        }

        void Hit(const FVigilBody& B,const FVigilEvent& E,float Yaw)
        {
            if (!Enabled || E.Killed) return;
            const float C=FMath::Cos(Yaw),S=FMath::Sin(Yaw);
            const float X=C*E.Dx-S*E.Dz,Z=S*E.Dx+C*E.Dz;
            const float DX=E.X-B.X,DZ=E.Z-B.Z;
            const float Height=FMath::Max(.2f,B.Height);
            const float H=Unit((E.Y-B.Y)/Height);
            const float Side=FMath::Sign(DX*E.Dz-DZ*E.Dx);
            const float Lateral=FMath::Clamp((DX*C-DZ*S)/(.19f*Height),-1.f,1.f);
            const bool Guard=E.Weight==TEXT("guarded") || E.Weight==TEXT("perfect");
            const float Power=E.Weight==TEXT("light")?.4f:E.Weight==TEXT("guarded")?.22f:E.Weight==TEXT("perfect")?.3f:.85f;
            const float Noise=FMath::Sin(++Hits*13.61f+B.Id*7.92f);
            const float Impulse=Power*22.f*.93f*(1.f+Noise*.1f)*(Height>2.2f?.5f:1.f)/Mass;
            SinceHit=0.f;
            for (int32 I=0;I<Count;++I)
            {
                FLink& Link=Links[I];
                if (Link.Bone<0) continue;
                const float D=(Link.Height-H)*4.f;
                const float GuardGain=!Guard?1.f:I>=KneeL?1.15f:I>=UpperL?2.f:.34f;
                const float Strength=Impulse*Link.Share*GuardGain*(.22f+1.2f/(1.f+D*D))*(1.f+.68f*Link.Side*Lateral);
                // Convert an axial vector, not a position, across the GLTF to
                // UE handedness change. Work in the actor's facing frame.
                Link.V+=FVector(X,Z+(I>=KneeL?-.35f:.08f*Noise),Lateral*Z*.38f-Side*.32f-Noise*.21f)*Strength;
            }
        }

        static void Rotate(const FRig& R,TArray<FTransform>& Pose,int32 I,const FVector& Axis)
        {
            if (I<0 || Axis.SizeSquared()<1.e-10) return;
            const double Angle=Axis.Size();
            const FQuat Parent=R.Joint(Pose,R.Parents[I]).GetRotation();
            const FQuat Delta(Axis/Angle,Angle);
            Pose[I].SetRotation((Parent.Inverse()*Delta*Parent*Pose[I].GetRotation()).GetNormalized());
        }

        // Rotate the bend plane about the end-to-end line. This changes a
        // reacting elbow or knee without pulling a hand or foot off its mark.
        static void Swivel(const FRig& R,TArray<FTransform>& Pose,int32 End,float Angle)
        {
            if (End<0 || FMath::Abs(Angle)<.0001f) return;
            const int32 Bend=R.Parents[End],Top=Bend<0?INDEX_NONE:R.Parents[Bend];
            if (Top<1) return;
            const FTransform Goal=R.Joint(Pose,End);
            const FVector Axis=(Goal.GetLocation()-R.Joint(Pose,Top).GetLocation()).GetSafeNormal();
            Rotate(R,Pose,Top,Axis*Angle);
            Pose[End].SetRotation((R.Joint(Pose,Bend).GetRotation().Inverse()*Goal.GetRotation()).GetNormalized());
        }

        void Step(const FVigilBody& B,float Yaw,float Turn,float Dt,bool Walk)
        {
            if (Dt<=0.f) return;
            Time+=Dt;
            if (SinceHit<1.5f)
            {
                SinceHit+=Dt;
                for (FLink& Link:Links) if (Link.Bone>=0) Link.Advance(Dt);
            }
            const float Speed=FMath::Sqrt(B.Vx*B.Vx+B.Vz*B.Vz),Old=FMath::Sqrt(LastX*LastX+LastZ*LastZ);
            const float C=FMath::Cos(Yaw),S=FMath::Sin(Yaw);
            const float Forward=B.Vx*S+B.Vz*C,Left=B.Vx*C-B.Vz*S;
            const float AX=(B.Vx-LastX)/FMath::Max(.008f,Dt),AZ=(B.Vz-LastZ)/FMath::Max(.008f,Dt);
            const float Rate=Turn/FMath::Max(.008f,Dt),T=Ease(16.f,Dt);
            const bool Before=Moving;
            Moving=Walk && Speed>(Before?.10f:.22f);
            Dip*=FMath::Exp(-10.f*Dt);
            if (Walk && Before && (!Moving || LastX*B.Vx+LastZ*B.Vz<-.3f*Old*Speed)) Dip=.038f;
            if (LastY>.001f && B.Y<=.001f) Dip=.06f;
            Pitch=FMath::Lerp(Pitch,Walk?FMath::Clamp((AX*S+AZ*C)*.004f+Forward*.016f,-.16f,.21f):0.f,T);
            Bank=FMath::Lerp(Bank,Walk?FMath::Clamp(-(AX*C-AZ*S)*.008f-Left*.028f,-.23f,.23f):0.f,T);
            Twist=FMath::Lerp(Twist,Moving?FMath::Clamp(Left/FMath::Max(1.f,Speed)*.52f,-.55f,.55f):0.f,T);
            Lead=FMath::Lerp(Lead,Walk?FMath::Clamp(Rate*.07f,-.5f,.5f):0.f,T);
            Drag=FMath::Lerp(Drag,Walk?FMath::Clamp((Old-Speed)*.2f-Rate*.04f,-.24f,.24f):0.f,Ease(7.f,Dt));
            LastX=B.Vx; LastZ=B.Vz; LastY=B.Y;
        }

        static float Freedom(const FVigilBody& B,float Age)
        {
            if (B.Windup<=0 || B.Active<=0) return 1.f;
            // All weapon and projectile release markers, and the entire
            // swept volume between them, use the unmodified authored pose.
            if (Age<B.Windup) return Smooth((B.Windup-Age)/6.f);
            return Smooth((Age-B.Windup-B.Active)/7.f);
        }

        void Apply(const FRig& R,TArray<FTransform>& Pose,const FVigilBody& B,float Age,float Yaw,
            float Turn,float Dt,bool Walk,bool Suppress)
        {
            if (!Enabled) return;
            Step(B,Yaw,Turn,Dt,Walk);
            if (Suppress || !B.Live()) return;
            const float Drift=Freedom(B,Age);
            const float Pace=Walk && !Flying && !Hound?Drift:0.f;
            const float Breath=FMath::Sin(Time*2.32f)*Pace,Sway=FMath::Sin(Time*1.61f)*Pace;
            const float Impact=SinceHit<1.5f?1.f:0.f;
            if (Impact==0 && Pace==0 && Dip<.0001f) return;
            const float Drop=Hound || Flying?0.f:FMath::Max(0.f,Dip-.0018f*Breath)*R.Height*100.f*Drift;
            const FVector Torso=Links[Hip].P*Impact+FVector(-.65f*Bank,.65f*Pitch,-Twist)*Pace;
            const bool Anchor=Drop>.0001f || Torso.SizeSquared()>1.e-9 ||
                (Hound && Impact>0.f);
            FTransform Sole[4];
            if (Anchor) for (int32 Side=0;Side<4;++Side)
                if (Feet[Side]>=0) Sole[Side]=R.Joint(Pose,Feet[Side]);
            const int32 HipBone=Links[Hip].Bone;
            if (Drop>.0001f && HipBone>=0)
            {
                const FTransform Parent=R.Joint(Pose,R.Parents[HipBone]);
                Pose[HipBone].AddToTranslation(Parent.InverseTransformVector(FVector(0,0,-Drop)));
            }
            Rotate(R,Pose,HipBone,Torso*Drift);
            float Budget=1.02f;
            for (int32 I=Lower;I<=Head;++I)
            {
                const FLink& Link=Links[I];
                if (Link.Bone<0) continue;
                const bool Face=I>=Neck;
                const double Gain=Face && !Hound && !Flying?1.:Drift;
                const FVector Imp=(Link.P*(Impact*Gain)).GetClampedToMaxSize(Budget);
                Budget=FMath::Max(0.f,Budget-float(Imp.Size()));
                const FVector Gait=Face?FVector(0,0,-Lead*Pace):
                    FVector(-Bank*.35f*Pace-.009f*Sway,Pitch*.35f*Pace+.021f*Breath,(Twist-Lead*.22f)*Pace);
                Rotate(R,Pose,Link.Bone,Imp+Gait*Link.Share);
            }
            if (Anchor) for (int32 Side=0;Side<4;++Side)
            {
                const int32 End=Feet[Side];
                if (End<0) continue;
                const FVector Diff=Sole[Side].GetLocation()-R.Joint(Pose,End).GetLocation();
                FEquipment::PlaceEnd(R,Pose,End,Diff,false);
                Pose[End].SetRotation((R.Joint(Pose,R.Parents[End]).GetRotation().Inverse()*Sole[Side].GetRotation()).GetNormalized());
            }
            for (int32 Side=0;Side<2;++Side)
            {
                const FLink& Knee=Links[KneeL+Side];
                if (Impact>0)
                    Swivel(R,Pose,Feet[Side],Drift*Knee.Side*float(.47*Knee.P.Y+.33*Knee.P.X));
                const FLink& A=Links[UpperL+Side];
                const FLink& F=Links[ForeL+Side];
                const float Swing=Drag*A.Side*Pace*.64f;
                if (Coupled)
                {
                    const float Roll=float(A.P.Y+.4*F.P.Y+.6*A.P.X+.4*A.P.Z);
                    Swivel(R,Pose,Wrists[Side],Drift*Impact*A.Side*Roll+Swing);
                }
                else
                {
                    Rotate(R,Pose,A.Bone,A.P*(Drift*Impact)+FVector(0,Swing*A.Share,0));
                    Rotate(R,Pose,F.Bone,F.P*(Drift*Impact)+FVector(0,Swing*F.Share,0));
                }
            }
        }
    };
}
