namespace VigilActorArt
{
    static float Unit(float V) { return FMath::Clamp(V,0.f,1.f); }
    static float Smooth(float V) { const float S = Unit(V); return S*S*(3.f-2.f*S); }
    static float Ease(float Rate, float Delta) { return 1.f - FMath::Exp(-Rate*Delta); }

    struct FPoint
    {
        int32 Bone = INDEX_NONE;
        FVector Local = FVector::ZeroVector;
    };

    struct FProp
    {
        FName Key;
        int32 Bone = INDEX_NONE, Slot = -1, Grade = 0;
        bool AtLeast = false;

        bool Visible(const FVigilBody& Body) const
        {
            const bool Drinking = Body.Action == TEXT("flask");
            if (Key==TEXT("flask")) return Drinking;
            if (Drinking && (Key==TEXT("primary") || Key==TEXT("secondary") || Slot==0)) return false;
            if (Slot<0 && (Key==TEXT("two_tanks") || Key==TEXT("tank_fire") || Key==TEXT("tank_brine")))
            {
                const bool Alchemist=Body.Kind==TEXT("alchemist") ||
                    (Body.Kind==TEXT("echo") && Body.EchoOf==TEXT("alchemist"));
                if (Drinking || !Alchemist || !Body.Boons.Contains(FName(TEXT("two_tanks")))) return false;
                return Key==TEXT("two_tanks") || (Body.Combat.bBrine ? Key==TEXT("tank_brine") : Key==TEXT("tank_fire"));
            }
            if (Slot<0 || Slot>5) return true;
            const int32 Worn = (Body.Gear >> (2*Slot)) & 3;
            return AtLeast ? Worn>=Grade : Worn==Grade;
        }
    };

    struct FKey
    {
        float Time, X, Y, Z, W;
        FQuat Rotation() const { return FQuat(X,Y,Z,W); }
        FVector Vector() const { return FVector(X,Y,Z); }
    };

    struct FChannel
    {
        int32 Bone, Kind, Start, Count;
        float Rate;
        bool Step;

        void Sample(const FKey* Keys, float Time, FTransform& BoneSpace, float Alpha) const
        {
            if (Alpha <= 0.f) return;
            const FKey* Track = Keys + Start;
            int32 A = 0;
            if (Rate>0.f)
            {
                A = FMath::Min(Count-1,FMath::Max(0,FMath::FloorToInt(Time * Rate)));
            }
            else if (Count>1)
            {
                int32 End = Count;
                while (End>A+1)
                {
                    const int32 Mid = (A+End)/2;
                    if (Track[Mid].Time>Time) End=Mid;
                    else A=Mid;
                }
            }
            const FKey& Left = Track[A];
            const FKey& Right = Track[FMath::Min(A+1,Count-1)];
            const float Blend = Step || Right.Time<=Left.Time ? 0.f : Unit((Time-Left.Time)/(Right.Time-Left.Time));
            if (Kind==1)
            {
                FQuat Q = Blend>0 ? FQuat::FastLerp(Left.Rotation(),Right.Rotation(),Blend) : Left.Rotation();
                if (Alpha<1) Q = FQuat::FastLerp(BoneSpace.GetRotation(),Q,Alpha);
                Q.Normalize();
                BoneSpace.SetRotation(Q);
            }
            else
            {
                const FVector V = FMath::Lerp(Left.Vector(),Right.Vector(),Blend);
                if (Kind==0) BoneSpace.SetTranslation(Alpha<1 ? FMath::Lerp(BoneSpace.GetTranslation(),V,Alpha) : V);
                else BoneSpace.SetScale3D(Alpha<1 ? FMath::Lerp(BoneSpace.GetScale3D(),V,Alpha) : V);
            }
        }
    };

    struct FClip
    {
        FName Name;
        float Seconds=0, Contact=-1, ActiveEnd=-1, Speed=0, LoopStart=0;
        float Nock=-1, DrawStart=0, DrawFull=0, Draw=0, StartDraw=0, Release=-1;
        float FootL=-1, FootR=-1;
        bool Loop=false, Upper=false;
        TArray<FChannel> Tracks;

        float StrideTime(float Phase) const
        {
            if (FootL<0 || FootR<0) return Phase*Seconds;
            float First = FMath::Fmod(FootR-FootL+Seconds,Seconds);
            if (First<Seconds*.2f || First>Seconds*.8f) First=Seconds*.5f;
            const float Travel = Phase<.5f ? Phase*2*First : First+(Phase*2-1)*(Seconds-First);
            return FMath::Fmod(FootL+Travel,Seconds);
        }

        // The rule tick decides when a hit lands. Preserve the shape of each
        // authored motion on both sides of that contact, including short charges.
        float TimeFor(const FVigilBody& Body, int32 Tick, float Fraction=0.f) const
        {
            // Subtract integer epochs before adding the fractional part. Long
            // sessions retain precision and frozen hands hold the contact key.
            const float Age = float(FMath::Max(0,FMath::Max(Tick,Body.FrozenUntil)-Body.ActionTick))
                +(Tick>=Body.ActionTick && Tick>=Body.FrozenUntil?Fraction:0.f);
            const float Time = Age*Vigil::Dt;
            if (Loop)
            {
                return Time<=LoopStart ? Time : LoopStart + FMath::Fmod(Time-LoopStart,FMath::Max(.001f,Seconds-LoopStart));
            }
            const float Begin = Body.Windup>0 ? Contact : (Body.Active>0 ? Release : -1.f);
            if (Begin<0.f)
                return FMath::Min(Seconds,Body.Duration()>1 ? Seconds*Age/Body.Duration() : Time);
            const float End = ActiveEnd<0 ? FMath::Min(Seconds,Begin+Body.Active*Vigil::Dt) : ActiveEnd;
            if (Age<Body.Windup) return Age*Begin/Body.Windup;
            if (Age<Body.Windup+Body.Active && Name==TEXT("sweep_3") && Body.Active>1)
            {
                // The final combat sample is inclusive. A thirteen-tick Echo
                // still ends at authored sample six, with the last seventh
                // reserved for its follow-through into recovery.
                const float U=Age-Body.Windup;
                const float Last=float(Body.Active-1);
                const float Key=U<Last?6.f*U/Last:6.f+(U-Last);
                return Begin+(End-Begin)*(Key/7.f);
            }
            if (Age<Body.Windup+Body.Active) return Begin+(Age-Body.Windup)*(End-Begin)/FMath::Max(1,Body.Active);
            return FMath::Min(Seconds,End+(Age-Body.Windup-Body.Active)*(Seconds-End)/FMath::Max(1,Body.Recovery));
        }
    };

    // A weapon changes the rendered package, never the combat class. Only
    // these three explicit pairs can participate in native asset lookup.
    struct FWeaponRig { FName Hero, Set, Id; };
    static TConstArrayView<FWeaponRig> WeaponRigs()
    {
        static const FWeaponRig Sets[]={
            {TEXT("martim"),TEXT("mattock"),TEXT("martim_mattock")},
            {TEXT("toxotes"),TEXT("crossbow"),TEXT("toxotes_crossbow")},
            {TEXT("kandelaptes"),TEXT("codex"),TEXT("kandelaptes_codex")}
        };
        return MakeArrayView(Sets);
    }
    static FName SelectActor(FName Hero,FName WeaponSet)
    {
        if (!WeaponSet.IsNone())
            for (const FWeaponRig& Entry:WeaponRigs())
                if (Entry.Hero==Hero && Entry.Set==WeaponSet) return Entry.Id;
        return Hero;
    }

    struct FRig
    {
        TStrongObjectPtr<UVigilActorData> Asset;
        FName Kind, Base, Bundle, WeaponSet;
        int32 Faces[3]={};
        float Scale=1.f, Height=1.8f;
        TArray<FTransform> Rest;
        TMap<FName,int32> Bones;
        TArray<int32> Parents, Loose, Fragments, Plates;
        TArray<float> UpperMask;
        TMap<FName,FPoint> Sockets;
        TArray<FProp> Props;
        TArray<FPoint> Flex;
        TMap<int32,FQuat> Grip;
        TMap<FName,FClip> Clips;
        TArray<FKey> Keys;
        int32 HandR=INDEX_NONE, HandL=INDEX_NONE, Spine=INDEX_NONE, Pelvis=INDEX_NONE;
        int32 Head=INDEX_NONE, Primary=INDEX_NONE, Cord[2]={INDEX_NONE,INDEX_NONE};
        int32 Eyes[2]={INDEX_NONE,INDEX_NONE};
        int32 Lids[2]={INDEX_NONE,INDEX_NONE}, Lower=INDEX_NONE, Curve=INDEX_NONE;
        int32 Foot[2]={INDEX_NONE,INDEX_NONE}, Calf[2]={INDEX_NONE,INDEX_NONE}, Thigh[2]={INDEX_NONE,INDEX_NONE};
        int32 Hem[8][2]={};
        int32 Chain=INDEX_NONE;
        int32 Horse[4]={INDEX_NONE,INDEX_NONE,INDEX_NONE,INDEX_NONE}, Chariot=INDEX_NONE;
        bool HasLegs=false;

        int32 Bone(FName Name) const
        {
            const int32* Index = Bones.Find(Name);
            return Index ? *Index : INDEX_NONE;
        }
        const FClip* Clip(FName Id) const { return Clips.Find(Id); }
        const FClip* Any(std::initializer_list<FName> Names) const
        {
            for (FName Name : Names) if (const FClip* Found=Clip(Name)) return Found;
            return nullptr;
        }
        static FString AssetPath(FName Id)
        {
            const FString Key = Id.ToString().ToLower();
            return FString::Printf(TEXT("/Game/Actors/Data/DA_%s.DA_%s"),*Key,*Key);
        }

        void Blink(TArray<FTransform>& Pose,float Amount) const
        {
            if (Lower<0 || Curve<0 || Lids[0]<0 || Lids[1]<0 || Eyes[0]<0 || Eyes[1]<0 || Amount<=0.f) return;
            // Axes and distances mirror Tools/Actors/lids.mjs. Upper travel
            // carries the lashes, lower travel lifts the tear line, and a
            // small forward roll lets both meet outside the curved cornea.
            for (int32 I=0;I<2;++I)
            {
                Pose[Lids[I]]=Rest[Lids[I]];
                Pose[Lids[I]].AddToTranslation(FVector(0,0,-2.*Amount));
                Pose[Eyes[I]].AddToTranslation(FVector(-.106*Amount,0,0));
            }
            Pose[Lower].AddToTranslation(FVector(0,0,2.*Amount));
            Pose[Curve].AddToTranslation(FVector(1.25*Amount,0,0));
        }

        void IndexBones()
        {
            const FReferenceSkeleton& Skeleton = Asset->Mesh->GetRefSkeleton();
            Rest = Skeleton.GetRefBonePose();
            Parents.SetNum(Rest.Num());
            UpperMask.SetNumZeroed(Rest.Num());
            for (int32 I=0; I<Rest.Num(); ++I)
            {
                const FName Name = Skeleton.GetBoneName(I);
                const FString Label = Name.ToString().ToLower();
                Bones.Add(Name,I);
                Parents[I] = Skeleton.GetParentIndex(I);
                float Weight = I==0 ? 0.f : UpperMask[Parents[I]];
                if (Name==TEXT("spine_01")) Weight = .32f;
                else if (Name==TEXT("spine_02")) Weight = .72f;
                else if (Name==TEXT("spine_03") || Name==TEXT("chest") || Label.StartsWith(TEXT("arm"))
                    || Label.StartsWith(TEXT("neck")) || Label.StartsWith(TEXT("head")) || Label.StartsWith(TEXT("shield"))
                    || Label.StartsWith(TEXT("bow")) || Label.StartsWith(TEXT("arrow"))) Weight=1.f;
                UpperMask[I]=Weight;
                if (Label.StartsWith(TEXT("sway_"))) Loose.Add(I);
                if (Label.StartsWith(TEXT("chip_l_")) || Label.StartsWith(TEXT("chip_r_"))) Plates.Add(I);
                if (Label.StartsWith(TEXT("ash_")) || Label.StartsWith(TEXT("water_")))
                {
                    if (Label!=TEXT("ash_progress")) Fragments.Add(I);
                }
            }
            HandR=Bone(TEXT("hand_r")); HandL=Bone(TEXT("hand_l"));
            Spine=Bone(TEXT("spine_02")); Pelvis=Bone(TEXT("pelvis")); Head=Bone(TEXT("head"));
            Eyes[0]=Bone(TEXT("globe_l")); Eyes[1]=Bone(TEXT("globe_r"));
            Lids[0]=Bone(TEXT("lid_l")); Lids[1]=Bone(TEXT("lid_r"));
            Lower=Bone(TEXT("V_LidLower")); Curve=Bone(TEXT("V_LidCurve"));
            Primary=Bone(TEXT("V_P_primary"));
            Cord[0]=Bone(TEXT("V_LowerCord")); Cord[1]=Bone(TEXT("V_UpperCord"));
            Foot[0]=Bone(TEXT("foot_l")); Foot[1]=Bone(TEXT("foot_r"));
            Calf[0]=Bone(TEXT("calf_l")); Calf[1]=Bone(TEXT("calf_r"));
            Thigh[0]=Bone(TEXT("thigh_l")); Thigh[1]=Bone(TEXT("thigh_r"));
            HasLegs=Pelvis>=0 && Foot[0]>=0 && Foot[1]>=0 && Thigh[0]>=0 && Thigh[1]>=0 && Calf[0]>=0 && Calf[1]>=0;
            for (int32 I=0; I<8; ++I)
            {
                Hem[I][0]=Bone(*FString::Printf(TEXT("sway_skirt_cloth_%d_a"),I));
                Hem[I][1]=Bone(*FString::Printf(TEXT("sway_skirt_cloth_%d_b"),I));
            }
            Chain=Bone(TEXT("V_Chain_0"));
            for (int32 I=0; I<4; ++I) Horse[I]=Bone(*FString::Printf(TEXT("head%d"),I));
            Chariot=Bone(TEXT("chariot"));

            // Expose the animated joint positions used by the original contact
            // shadows. Some non-human rigs group these under different names.
            const auto Anchor=[this](FName Name,FName JointName)
            {
                const int32 Index=Bone(JointName);
                if (Index>=0) Sockets.Add(Name,FPoint{Index,FVector::ZeroVector});
            };
            Anchor(TEXT("footL"),TEXT("foot_l")); Anchor(TEXT("footR"),TEXT("foot_r"));
            Anchor(TEXT("toeL"),TEXT("ball_l")); Anchor(TEXT("toeR"),TEXT("ball_r"));
            Anchor(TEXT("footL"),TEXT("footL")); Anchor(TEXT("footR"),TEXT("footR"));
            Anchor(TEXT("footL"),TEXT("paw1")); Anchor(TEXT("footR"),TEXT("paw-1"));
            Anchor(TEXT("hindL"),TEXT("heel1")); Anchor(TEXT("hindR"),TEXT("heel-1"));
            Anchor(TEXT("footL"),TEXT("foreL_hoof")); Anchor(TEXT("footR"),TEXT("foreR_hoof"));
            Anchor(TEXT("hindL"),TEXT("hindL_hoof")); Anchor(TEXT("hindR"),TEXT("hindR_hoof"));
            Anchor(TEXT("wheelL"),TEXT("wheelL")); Anchor(TEXT("wheelR"),TEXT("wheelR"));
            const int32 Flask=Bone(TEXT("V_P_flask"));
            if (Flask>=0)
            {
                Sockets.Add(TEXT("flask"),FPoint{Flask,FVector(0,0,6.6)});
                Sockets.Add(TEXT("flaskBase"),FPoint{Flask,FVector(0,0,-17.2)});
            }
            const int32 Arrow=Bone(TEXT("arrow_shaft"));
            if (Kind==TEXT("cinder_archer") && Arrow>=0)
            {
                Sockets.Add(TEXT("arrowTip"),FPoint{Arrow,FVector(0,-75.3,0)});
                Sockets.Add(TEXT("arrowNock"),FPoint{Arrow,FVector::ZeroVector});
            }
        }

        bool Read(FName ActorKind, UVigilActorData* Data)
        {
            if (!Data || !Data->Mesh) return false;
            Bundle=Kind=ActorKind;
            WeaponSet=NAME_None;
            for (const FWeaponRig& Entry:WeaponRigs())
                if (Entry.Id==Bundle) { Kind=Entry.Hero; WeaponSet=Entry.Set; break; }
            Asset.Reset(Data);
            IndexBones();
            FReader R(Data->Motion);
            if (R.String()!=TEXT("VGM4")) return false;
            Base=R.Name();
            if (!WeaponSet.IsNone() && Base!=Kind) return false;
            Scale=R.Float();
            Height=R.Float();
            const int32 N=R.Count(1024);
            if (N<1 || N!=Rest.Num()) return false;
            const int32 Overrides=R.Count(N);
            for (int32 I=0; I<Overrides; ++I)
            {
                const int32 Index=R.Count(N-1);
                Rest[Index]=R.Transform();
            }
            const int32 SocketCount=R.Count(128);
            for (int32 I=0; I<SocketCount; ++I)
            {
                const FName Name=R.Name();
                FPoint P;
                P.Bone=R.Count(N-1);
                P.Local=FVector(R.V3());
                Sockets.Add(Name,P);
            }
            Props.SetNum(R.Count(256));
            for (FProp& P:Props)
            {
                P.Key=R.Name();
                P.Bone=R.Count(N-1);
                P.Slot=R.Int(); P.Grade=R.Int(); P.AtLeast=R.Int()!=0;
            }
            Flex.SetNum(R.Count(256));
            for (FPoint& P:Flex) { P.Bone=R.Count(N-1); P.Local=FVector(R.V3()); }
            const int32 Fingers=R.Count(N);
            for (int32 I=0; I<Fingers; ++I)
            {
                const int32 Digit=R.Count(N-1);
                Grip.Add(Digit,R.Quat());
            }
            const int32 ClipCount=R.Count(512);
            Keys.Reserve(Data->Motion.Num()/sizeof(FKey));
            for (int32 I=0; I<ClipCount; ++I)
            {
                const FName Name=R.Name();
                FClip& C=Clips.FindOrAdd(Name);
                C.Name=Name; C.Seconds=R.Float(); C.Contact=R.Float(); C.ActiveEnd=R.Float();
                C.Speed=R.Float(); C.LoopStart=R.Float(); C.Nock=R.Float(); C.DrawStart=R.Float();
                C.DrawFull=R.Float(); C.Draw=R.Float(); C.StartDraw=R.Float(); C.Release=R.Float();
                C.FootL=R.Float(); C.FootR=R.Float();
                const int32 Flags=R.Int();
                C.Loop=(Flags&1)!=0; C.Upper=(Flags&2)!=0;
                C.Tracks.SetNum(R.Count(N*3));
                if (!R.Valid || C.Seconds<=0 || C.Tracks.Num()==0) return false;
                for (FChannel& Ch : C.Tracks)
                {
                    Ch.Bone=R.Count(N-1);
                    const int32 Type=R.Count(6);
                    Ch.Kind=Type&3;
                    Ch.Step=(Type&4)!=0;
                    Ch.Count=R.Count(20000);
                    if (!R.Valid || Ch.Count<1 || Ch.Count*16>R.Remaining()) return false;
                    Ch.Start=Keys.Num();
                    for (int32 K=0; K<Ch.Count; ++K)
                    {
                        FKey& Key=Keys.AddDefaulted_GetRef();
                        Key.Time=R.Float(); Key.X=R.Float(); Key.Y=R.Float(); Key.Z=R.Float();
                        Key.W=Ch.Kind==1?R.Float():0.f;
                    }
                    const float Duration=Keys.Last().Time;
                    Ch.Rate=Ch.Count>1 && Duration>0 ? (Ch.Count-1)/Duration : 0.f;
                    for (int32 K=0; K<Ch.Count && Ch.Rate>0; ++K)
                        if (FMath::Abs(Keys[Ch.Start+K].Time*Ch.Rate-K)>.0005f) Ch.Rate=0.f;
                }
            }
            return R.Valid && R.Remaining()==0 && Clips.Num()>0;
        }

        void Sample(const FClip& C, float Time, TArray<FTransform>& Out, float Influence=1.f, bool Upper=false) const
        {
            for (const FChannel& Ch : C.Tracks)
                Ch.Sample(Keys.GetData(),Time,Out[Ch.Bone],Upper ? Influence*UpperMask[Ch.Bone] : Influence);
        }

        FTransform Joint(const TArray<FTransform>& Local, int32 Index) const
        {
            if (!Local.IsValidIndex(Index)) return FTransform::Identity;
            FTransform T=Local[Index];
            for (int32 P=Parents[Index]; P>=0; P=Parents[P]) T*=Local[P];
            return T;
        }
        FVector At(const TArray<FTransform>& Local,FName Name) const
        {
            if (const FPoint* S=Sockets.Find(Name)) return Joint(Local,S->Bone).TransformPosition(S->Local);
            return FVector::ZeroVector;
        }
    };
}
