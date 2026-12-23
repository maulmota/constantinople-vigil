namespace VigilActorArt
{
    // The two original human enemies have hand-authored debris on their skins.
    // Water and ash are reusable. A hit unseats one of the archer's six lamellae.
    struct FDebris
    {
        float Ages[6]={-1,-1,-1,-1,-1,-1}, Time=1.f, Side=0.f, Forward=1.f;
        int32 Lost[2]={0,0};

        void Hit(const FVigilBody& B,const FVigilEvent& E)
        {
            const float Lateral=E.Dx*FMath::Cos(B.Yaw)-E.Dz*FMath::Sin(B.Yaw);
            const float Along=E.Dx*FMath::Sin(B.Yaw)+E.Dz*FMath::Cos(B.Yaw);
            Side=FMath::Abs(Lateral)>FMath::Abs(Along)?-FMath::Sign(Lateral):0.f;
            Forward=Side==0.f?(Along>0?-1.f:1.f):0.f;
            Time=0.f;
            const int32 Bank=Side==0.f ? (Lost[0]<=Lost[1]?0:1) : (Side>0?0:1);
            if (Lost[Bank]<3) Ages[3*Bank+Lost[Bank]++]=0.f;
        }

        void Update(const FRig& R,TArray<FTransform>& Pose,float Delta)
        {
            const bool Ember=R.Kind==TEXT("cinder_archer");
            if (Ember) for (int32 I=0;I<FMath::Min(6,R.Plates.Num());++I)
            {
                if (Ages[I]<0.f) continue;
                const float T=Ages[I]=FMath::Min(.56f,Ages[I]+Delta);
                const float S=I<3?1.f:-1.f;
                FTransform& Plate=Pose[R.Plates[I]];
                Plate.SetTranslation(R.Rest[R.Plates[I]].GetLocation()+FVector(75*T,-S*143*T,139*T-500*T*T));
                Plate.SetRotation(FQuat(FVector::RightVector,9*T)*FQuat(FVector::UpVector,-S*17*T)*FQuat(FVector::ForwardVector,-6*T));
                Plate.SetScale3D(FVector(FMath::Max(.00001f,1.f-2*T)));
            }
            if (Time>.62f) return;
            Time+=Delta;
            for (int32 I=0;I<FMath::Min(24,R.Fragments.Num());++I)
            {
                const float T=FMath::Max(0.f,Time-.003f*I);
                const float Speed=.85f+(I%8)*.24f;
                const float Y=1.33f+(1.22f+1.61f*FMath::Cos(I*2.4f))*T-5.8f*T*T;
                const float X=Side*(.16f+Speed*T)+FMath::Sin(I*2.4f)*.78f*T;
                const float Z=Forward*(.1f+Speed*T)+FMath::Cos(I*4.3f)*T;
                const float K=Y<.035f?.00001f:FMath::Max(.00001f,1.6f-2.85f*T);
                const FQuat Q=FQuat(FVector::RightVector,11*T)*FQuat(FVector::UpVector,-2.4*I)*FQuat(FVector::ForwardVector,-16*T);
                Pose[R.Fragments[I]]=FTransform(Q,Vigil::World(X,Z,FMath::Max(.018f,Y)),FVector(K,K,K*(Ember?1.1f:1.97f)));
            }
        }
    };

    // Hold only the current preview's face maps. Mesh-wide PrestreamTextures
    // also reprioritizes the world and can wait on editor texture compilation.
    struct FPortraitMips
    {
        TArray<TWeakObjectPtr<UTexture2D>> Maps;
        double Renew=0;
        int32 Stable=0;
        bool HasPaint=false;

        void Gather(const FRig& R)
        {
            for (const auto& Entry:R.Asset->Mesh->GetMaterials())
            {
                const FString Slot=Entry.MaterialSlotName.ToString();
                const bool Skin=Slot.StartsWith(TEXT("Skin_")) || Slot.Contains(TEXT("_Skin_")) ||
                    Slot.Contains(TEXT("Complexion")) || Slot.Contains(TEXT("Face_"));
                if (!Skin && !Slot.Contains(TEXT("Iris_")) && !Slot.Contains(TEXT("Chestnut_")) &&
                    !Slot.Contains(TEXT("Hair_")) && !Slot.Contains(TEXT("Beard_")) &&
                    !Slot.Contains(TEXT("Groom_")) && !Slot.Contains(TEXT("Lashes_"))) continue;
                const UMaterialInterface* Mat=Entry.MaterialInterface.Get();
                if (!Mat) continue;
                for (const FName Name:{FName(TEXT("Paint")),FName(TEXT("Surface")),FName(TEXT("Relief"))})
                {
                    UTexture* Value=nullptr;
                    if (!Mat->GetTextureParameterValue(Name,Value)) continue;
                    if (auto* Map=Cast<UTexture2D>(Value))
                    {
                        if (Map->GetName().EndsWith(TEXT("_Neutral"))) continue;
                        Maps.AddUnique(TWeakObjectPtr<UTexture2D>(Map));
                        if (Skin && Name==TEXT("Paint")) HasPaint=true;
                    }
                }
            }
        }

        void Update(const FRig& R)
        {
            if (Maps.IsEmpty()) Gather(R);
            const double Now=FPlatformTime::Seconds();
            const bool Request=Now>=Renew;
            if (Request) Renew=Now+.35;
            bool Ready=HasPaint;
            for (const auto& Texture:Maps)
            {
                UTexture2D* Map=Texture.Get();
                if (!Map) { Ready=false; continue; }
                if (Request) Map->SetForceMipLevelsToBeResident(1.f);
#if WITH_EDITOR
                if (Map->IsCompiling()) { Ready=false; continue; }
#endif
                if (!Map->GetResource() || Map->HasPendingInitOrStreaming()) { Ready=false; continue; }
                if (Map->IsFullyStreamedIn()) continue;
                Ready=false;
                // Queue a high-priority asynchronous request. The resource
                // state already includes the active platform's texture bias.
                if (Request && Map->IsStreamable() && Map->RenderResourceSupportsStreaming())
                    Map->StreamIn(Map->GetStreamableResourceState().MaxNumLODs,true);
            }
            Stable=Ready?FMath::Min(Stable+1,3):0;
        }
    };

    // An idle finisher may keep the final pose while a surviving boss reels.
    // Only a witnessed execution by this hero can start it. Its action clock,
    // guard, movement and invulnerability remain entirely simulation-owned.
    struct FExecutionHold
    {
        int32 Target=INDEX_NONE, Until=0;
        bool Active=false;

        void Step(const FVigilFrame& Frame,const FVigilBody& B,FName Previous,bool First)
        {
            const bool Striking=B.Action==TEXT("execute");
            const bool WasStriking=Previous==TEXT("execute");
            if (First || !B.IsHero() || !B.Live() || Frame.Phase==TEXT("hub") ||
                (!Striking && B.Action!=TEXT("locomotion")))
            {
                *this={};
                return;
            }
            if (Striking && !WasStriking) *this={};
            if (Striking || WasStriking)
            {
                for (const auto& E:Frame.Events)
                {
                    if (E.By!=B.Id || E.Type!=TEXT("hit") || E.Move!=TEXT("execute") || E.Killed ||
                        E.Tick>Frame.Tick || E.Tick+54<=Frame.Tick) continue;
                    const auto* Victim=Frame.Find(E.Target);
                    if (!Victim || !Victim->IsBoss() || !Victim->Live() || Victim->Action!=TEXT("executed") ||
                        Victim->Duration()!=54 || (Victim->Kind==TEXT("porphyry_empress") && Victim->Variant!=0)) continue;
                    Target=E.Target;
                    Until=E.Tick+54;
                }
            }
            if (Target==INDEX_NONE || Striking) return;
            const auto* Victim=Frame.Find(Target);
            if ((!WasStriking && !Active) || Frame.Tick>=Until || !Victim || !Victim->Live() ||
                Victim->Action!=TEXT("executed") || B.Vx*B.Vx+B.Vz*B.Vz>.0001f ||
                B.Input.Mx*B.Input.Mx+B.Input.Mz*B.Input.Mz>.0001f || B.Input.Buttons!=0)
            {
                *this={};
                return;
            }
            Active=true;
        }
    };

    struct FPerformer
    {
        FRig* Rig=nullptr;
        TWeakObjectPtr<UPoseableMeshComponent> Component;
        TUniquePtr<FPortraitMips> Portrait;
        FLook Look;
        FGait Gait;
        FFoot Feet[2];
        FBodyDynamics Dynamics;
        FEquipment Equipment;
        FDebris Debris;
        TArray<FTransform> Source, Last, Pose;
        FName Action;
        const FClip* Cue=nullptr;
        const FClip* Close=nullptr;
        bool Reserved=false;
        FExecutionHold Finish;
        FVector Contact=FVector::ZeroVector;
        float Yaw=0.f, AttackYaw=0.f, LastDX=0.f, LastDZ=0.f;
        float Blend=1.f, Transition=.12f, Flash=0.f, Flinch=0.f, Hidden=0.f, PhaseScale=1.f;
        float Bank=0.f, ScaleOfHit=1.f;
        float RiseAge=-1.f, TurnTime=0.f, PoseBudget=0.f, LastFlinch=0.f, Bias=0.f;
        float LookSide=0.f, LookUp=0.f, EyeSide=0.f, EyeUp=0.f;
        int32 StartTick=MIN_int32, LastTick=MIN_int32, SpawnTick=0, LastBlow=-100;
        int32 Detail=INDEX_NONE, LevelCount=1;
        bool Double=false, Roll=false, Echo=false, Drinking=false, Held=false, Upper=false, InWater=false;

        void Attach(AActor* Owner,FRig* Loaded,const FVigilBody& B)
        {
            Rig=Loaded;
            static const bool StaticHits=FParse::Param(FCommandLine::Get(),TEXT("VigilStaticHits"));
            if (!StaticHits) Dynamics.Init(*Rig,B);
            Yaw=AttackYaw=B.Yaw;
            SpawnTick=B.SpawnTick;
            Double=B.Kind==TEXT("porphyry_empress") && B.Variant!=0;
            Echo=B.Kind==TEXT("echo");
            auto* Mesh=NewObject<UPoseableMeshComponent>(Owner);
            Component=Mesh;
            Owner->AddInstanceComponent(Mesh);
            Mesh->SetupAttachment(Owner->GetRootComponent());
            Mesh->SetMobility(EComponentMobility::Movable);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetGenerateOverlapEvents(false);
            Mesh->SetCanEverAffectNavigation(false);
            Mesh->SetReceivesDecals(false);
            Mesh->SetCastShadow(true);
            Mesh->SetCastContactShadow(true);
            Mesh->SetLightingChannels(true,true,false);
            Mesh->SetHiddenInSceneCapture(Double);
            Mesh->bVisibleInReflectionCaptures=!Double;
            Mesh->bVisibleInReflections=!Double;
            Mesh->SetVisibleInRayTracing(!Double);
            Mesh->SetSkinnedAssetAndUpdate(Rig->Asset->Mesh.Get());
            Mesh->RegisterComponent();
            Mesh->SetComponentTickEnabled(false);
            LevelCount=Mesh->GetNumLODs();
        }

        // Bounds include room for a lunging weapon and the Warden's entire chain.
        // Use the body height instead, so reaching for the player does not change
        // geometry. All animation, socket sampling and hit checks remain identical.
        void SelectDetail(UPoseableMeshComponent* Mesh,const FVigilFrame& Frame,const FVigilBody& B,bool Full)
        {
            if (LevelCount<2) return;
            int32 Wanted=0;
            if (!Full && B.Id!=Frame.LocalId && Frame.Phase!=TEXT("hub") && !Frame.Camera.IsNearlyZero())
            {
                const float Height=FMath::Max(1.5f,B.Height);
                const FVector ViewRay=B.World(.55f*Height)-Frame.Camera;
                float Distance=float(ViewRay.Size()), Extent=Height;
                const bool Clockwork=Rig->Kind==TEXT("horologist");
                const bool Keeper=Rig->Kind==TEXT("keeper");
                if (Rig->Kind==TEXT("sounder") || Clockwork || Keeper)
                {
                    // Project the whole stroke so the detail level remains
                    // stable as the oars or the brass needle turn edge-on.
                    const FVector Across=Vigil::Rotation(B.Yaw).RotateVector(FVector::RightVector);
                    const double Facing=FVector::DotProduct(Across,ViewRay.GetSafeNormal());
                    const float Width=(Keeper?7.10f:Clockwork?6.85f:6.35f)*float(FMath::Sqrt(FMath::Max(0.,1.-Facing*Facing)));
                    Extent=FMath::Max(Height,Width*.68f);
                    if (Keeper && B.Action==TEXT("keeper_snuff")) Extent=FMath::Max(Extent,5.7f);
                    const float Depth=float(FVector::DotProduct(Frame.View.Vector(),ViewRay));
                    if (Depth>0.f) Distance=FMath::Max(.68f*Distance,Depth);
                    if (B.Windup>0 && Frame.Tick<B.ActionTick+B.Windup+B.Active) Extent*=1.21f;
                }
                const float Preset[]={.80f,.90f,1.f,1.22f};
                const float Priority=Frame.LockId==B.Id?1.30f:1.f;
                const float Scale=Extent/1.8f*Preset[FMath::Clamp(Frame.Quality,0,3)]*Priority;
                const float First=620.f*Scale*(Detail>0?.91f:1.f);
                const float Second=1320.f*Scale*(Detail==LevelCount-1?.91f:1.f);
                if (Distance>Second) Wanted=LevelCount-1;
                else if (LevelCount>=3 && Distance>First) Wanted=1;
            }
            const bool Changed=Detail!=Wanted;
            if (Changed)
            {
                Detail=Wanted;
                Mesh->SetForcedLOD(Detail+1);
            }
            // Poseable components tick manually. A streamed-in level can become
            // resident on a later frame than the request that selected it.
            if (Changed || Mesh->GetPredictedLODLevel()!=Detail) Mesh->UpdateLODStatus();
        }

        void Remove()
        {
            if (UPoseableMeshComponent* Mesh=Component.Get()) Mesh->DestroyComponent();
            Component.Reset();
        }

        bool PreviewReady() const
        {
            UPoseableMeshComponent* Mesh=Component.Get();
            return Portrait && Portrait->Stable>=3 && Mesh && Mesh->IsRegistered() &&
                Mesh->IsVisible() && Mesh->GetPredictedLODLevel()==0 && !Last.IsEmpty();
        }

        bool Socket(FName Name,FVector& Out) const
        {
            UPoseableMeshComponent* Mesh=Component.Get();
            if (!Mesh || !Rig) return false;
            if ((Name==TEXT("nameFlame") || Name==TEXT("shoulderR") || Name==TEXT("shoulderL")) &&
                Vigil::Hero(Rig->Kind))
            {
                FVector Core;
                if (!KeeperArt::Carrier(*Rig,Mesh->GetComponentSpaceTransforms(),Name,Core)) return false;
                Out=Mesh->GetComponentTransform().TransformPosition(Core);
                return !Out.ContainsNaN();
            }
            if (Equipment.Chain && Rig->Chain>=0)
            {
                // Read the animated iron itself. The spline feeds links in
                // from the hand, so the breakable end is indexed in reverse.
                struct FTipSockets
                {
                    FName Centre[12], End[12], Face[12];
                    FTipSockets()
                    {
                        for (int32 I=0;I<12;++I)
                        {
                            Centre[I]=FName(*FString::Printf(TEXT("tipLink%d"),I));
                            End[I]=FName(*FString::Printf(TEXT("tipEnd%d"),I));
                            Face[I]=FName(*FString::Printf(TEXT("tipFace%d"),I));
                        }
                    }
                };
                static const FTipSockets Links;
                const int32 Used=Equipment.Chain->Used;
                for (int32 I=0;I<12 && I<Used;++I)
                {
                    const bool End=Name==Links.End[I], Face=Name==Links.Face[I];
                    if (!End && !Face && Name!=Links.Centre[I]) continue;
                    const auto& Joints=Mesh->GetComponentSpaceTransforms();
                    const int32 Bone=Rig->Chain+Used-1-I;
                    if (!Joints.IsValidIndex(Bone)) return false;
                    const FVector Point=Joints[Bone].TransformPosition(FVector(0.,End?29.5:0.,Face?10.:0.));
                    Out=Mesh->GetComponentTransform().TransformPosition(Point);
                    return !Out.ContainsNaN();
                }
            }
            if (Name==TEXT("portraitEyes"))
            {
                const auto& Joints=Mesh->GetComponentSpaceTransforms();
                if (!Joints.IsValidIndex(Rig->Eyes[0]) || !Joints.IsValidIndex(Rig->Eyes[1])) return false;
                const FVector Eyes=(Joints[Rig->Eyes[0]].GetLocation()+Joints[Rig->Eyes[1]].GetLocation())*.5;
                Out=Mesh->GetComponentTransform().TransformPosition(Eyes);
                return !Out.ContainsNaN();
            }
            if (!Drinking && (Name==TEXT("flask") || Name==TEXT("flaskBase"))) return false;
            if (Drinking && (Name==TEXT("weaponBase") || Name==TEXT("weaponTip") || Name==TEXT("string") || Name==TEXT("arrowNock"))) return false;
            if (Drinking && !Rig->WeaponSet.IsNone() && (Name==TEXT("muzzle") || Name==TEXT("boltNock") ||
                Name==TEXT("pageL") || Name==TEXT("pageR") || Name==TEXT("support") || Name==TEXT("leverGrip") ||
                Name==TEXT("shield") || Name==TEXT("beak") || Name==TEXT("check"))) return false;
            FVector Local;
            if (!Equipment.Get(*Rig,Name,Local))
            {
                const FPoint* P=Rig->Sockets.Find(Name);
                if (!P || !Mesh->GetComponentSpaceTransforms().IsValidIndex(P->Bone)) return false;
                const FTransform& Joint=Mesh->GetComponentSpaceTransforms()[P->Bone];
                if (Joint.GetScale3D().GetAbsMax()<.0001) return false;
                Local=Joint.TransformPosition(P->Local);
            }
            Out=Mesh->GetComponentTransform().TransformPosition(Local);
            return true;
        }

        void Receive(const FVigilFrame& Frame,const FVigilBody& B,float Delta)
        {
            Flash=FMath::Max(0.f,Flash-Delta*6.5f);
            Flinch=FMath::Max(0.f,Flinch-Delta*5.7f);
            for (const auto& E:Frame.Events) if (E.Target==B.Id && E.Type==TEXT("hit"))
            {
                Contact=Vigil::World(E.X,E.Z,E.Y);
                LastDX=E.Dx; LastDZ=E.Dz;
                Flash=1.f;
                Flinch=E.Weight==TEXT("guarded")?.32f:E.Weight==TEXT("heavy")?1.f:.61f;
                ScaleOfHit=(E.Crit?1.3f:1.f)*(B.IsBoss()?.23f:.48f);
                Dynamics.Hit(B,E,Yaw);
                if (!Rig->Fragments.IsEmpty()) Debris.Hit(B,E);
            }
        }

        // Latch the execution reach at reservation. A falling victim can
        // leave the active set before the mattock finishes its recovery.
        static bool CompactExecution(const FVigilFrame& Frame,const FVigilBody& B,float Reach)
        {
            float Best=0.95f,Surface=100.f;
            for (const FVigilBody& T:Frame.Bodies)
            {
                if (T.IsHero() || T.Action!=TEXT("executed")) continue;
                const float X=T.X-B.X,Z=T.Z-B.Z;
                const float Range=FMath::Sqrt(X*X+Z*Z);
                if (T.Combat.ExecutionOwner==B.Id) return Range-T.Radius<Reach;
                // Remote snapshots omit authority-only combat state. A
                // reservation turns the striker exactly toward that victim.
                if (T.Combat.ExecutionOwner || T.ActionTick!=B.ActionTick) continue;
                const float Facing=(X*FMath::Sin(B.Yaw)+Z*FMath::Cos(B.Yaw))/FMath::Max(.001f,Range);
                if (Facing>Best) { Best=Facing; Surface=Range-T.Radius; }
            }
            return Surface<Reach;
        }

        const FClip* Resolve(const FVigilBody& B)
        {
            const FRig& R=*Rig;
            const FName A=B.Action;
            Close=nullptr;
            Roll=A==TEXT("dodge") || A==TEXT("roll_shot") || A==TEXT("pinning_roll");
            if (Roll)
            {
                const bool Shooting=A==TEXT("roll_shot") || A==TEXT("pinning_roll");
                const float Heading=B.Vx*B.Vx+B.Vz*B.Vz>.01f?FMath::Atan2(B.Vx,B.Vz):(B.Yaw+(Shooting?UE_PI:0.f));
                const float Turn=FMath::UnwindRadians(Heading-(Shooting?B.Yaw:Yaw));
                const int32 N=FMath::RoundToInt(Turn/(UE_PI*.5f));
                AttackYaw=FMath::UnwindRadians(Heading-N*(UE_PI*.5f));
                const TCHAR* Side=N==0?TEXT("f"):N==1?TEXT("l"):N==-1?TEXT("r"):TEXT("b");
                if (auto* C=R.Clip(FName(*(A.ToString()+TEXT("_")+Side)))) return C;
                AttackYaw=Heading;
            }
            if (A==TEXT("locomotion")) return nullptr;
            if (R.Kind==TEXT("horologist"))
            {
                if (A==TEXT("hour_sweep") && B.Recovery==6) return R.Clip(TEXT("hour_sweep_pair"));
                if (A==TEXT("hour_noon") && B.Phase>=2) return R.Clip(TEXT("hour_noon_reverse"));
            }
            if (R.Kind==TEXT("sounder") && B.Recovery>6)
            {
                if (A==TEXT("sounder_port")) return R.Clip(TEXT("sounder_port_end"));
                if (A==TEXT("sounder_starboard")) return R.Clip(TEXT("sounder_starboard_end"));
            }
            const bool Post=R.Kind==TEXT("practice_post");
            if (Post && A==TEXT("executed") && B.Duration()<=8) return R.Clip(TEXT("pin"));
            if (A==TEXT("hit_heavy") || A==TEXT("hit_light") || A==TEXT("death") || A==TEXT("guard_hit") ||
                (Post && (A==TEXT("staggered") || A==TEXT("executed"))))
            {
                const float Forward=LastDX*FMath::Sin(Yaw)+LastDZ*FMath::Cos(Yaw);
                const float Left=LastDX*FMath::Cos(Yaw)-LastDZ*FMath::Sin(Yaw);
                const bool Side=FMath::Abs(Left)>FMath::Abs(Forward);
                if (A==TEXT("death"))
                {
                    const FName Collapse=Side?(Left>0?TEXT("death_right"):TEXT("death_left")):
                        (Forward>0?TEXT("death_back"):TEXT("death_front"));
                    return R.Any({Collapse,A,TEXT("down"),TEXT("knockdown")});
                }
                const TCHAR* Suffix=Side?(Left>0?TEXT("_r"):TEXT("_l")):(Forward>0?TEXT("_b"):TEXT("_f"));
                if (auto* C=R.Clip(FName(*(A.ToString()+Suffix)))) return C;
            }
            if (R.Bundle==TEXT("martim") && (A==TEXT("thrust_1") || A==TEXT("thrust_2") || A==TEXT("execute") ||
                A==TEXT("heavy") || A==TEXT("guard_thrust")))
                Close=R.Clip(FName(*(A.ToString()+TEXT("_close"))));
            if (const FClip* Exact=R.Clip(A)) return Exact;
            if (A==TEXT("perfect_guard") || A==TEXT("guard_break")) return R.Any({TEXT("guard_hit"),TEXT("guard")});
            if (A==TEXT("hit_light") || A==TEXT("hit_heavy")) return R.Any({TEXT("hit_light_f"),TEXT("hit_light"),TEXT("hit_heavy")});
            if (A==TEXT("executed")) return R.Any({TEXT("death"),TEXT("death_front"),TEXT("knockdown")});
            if (A==TEXT("staggered") || A==TEXT("down")) return R.Any({TEXT("knockdown"),TEXT("hit_heavy_f")});
            return R.Any({TEXT("idle_combat"),TEXT("idle")});
        }

        void FinishPose(const FVigilBody& B,const FTransform& Actor,float Delta,bool Normal,bool Planted,float Turn)
        {
            const FRig& R=*Rig;
            const float Speed=FMath::Sqrt(B.Vx*B.Vx+B.Vz*B.Vz);
            if (R.HasLegs)
            {
                for (int32 Side=0;Side<2;++Side)
                    Feet[Side].Place(R,Pose,Actor,Side,Gait.Phase,Speed,!Gait.Moving,Planted,Delta);
            }
            const float Tilt=Normal && FMath::Abs(Turn)>.0001f ? FMath::Clamp(Turn/FMath::Max(Delta,.001f),-5.f,5.f)*Unit(Speed*.25f) : 0.f;
            Bank=FMath::Lerp(Bank,Tilt,Ease(11,Delta));
            if (R.Spine>=0 && Normal && !Dynamics.Enabled)
            {
                const float Lead=FMath::Clamp(FMath::UnwindRadians(B.Yaw-Yaw),-.25f,.25f);
                const FQuat Q=FQuat(FVector::UpVector,-Lead*.42f)*FQuat(FVector::ForwardVector,.016*Bank);
                FTransform& Back=Pose[R.Spine];
                Back.SetRotation((Q*Back.GetRotation()).GetNormalized());
            }
            if (R.Head>=0 && Vigil::Hero(R.Kind))
            {
                Pose[R.Head].MultiplyScale3D(Look.FaceScale);
                if (Normal && Flinch>.001f && !Dynamics.Enabled)
                {
                    const FQuat Jerk(FVector::RightVector,-.085*Flinch*Flinch);
                    Pose[R.Head].SetRotation((Jerk*Pose[R.Head].GetRotation()).GetNormalized());
                }
            }
            if (Normal && R.Loose.Num())
            {
                for (int32 I:R.Loose)
                {
                    const float Swing=FMath::Sin(Gait.Phase*(2.f*UE_PI)+I*.86f)*Unit(Speed*.21f);
                    const float Air=FMath::Sin(Gait.Clock*2.34f+I*.71f);
                    const FQuat Q(FVector::RightVector,-.045*Swing-.013*Air);
                    Pose[I].SetRotation((Q*Pose[I].GetRotation()).GetNormalized());
                }
            }
            DrapeHem(R,Pose);
        }

        // Rest the sword below the portrait by extending the sword arm at the
        // elbow. The wrist, fingers, hilt and wrist guard move together. Apply
        // after pose caching, so the full-figure stance remains unchanged.
        void RestSabre(float DetailBlend)
        {
            const int32 Elbow=Rig->HandR>=0 ? Rig->Parents[Rig->HandR] : INDEX_NONE;
            if (Elbow<1) return;
            const FQuat Parent=Rig->Joint(Pose,Rig->Parents[Elbow]).GetRotation();
            const double T=Smooth(DetailBlend);
            const FQuat Turn=FQuat(FVector::UpVector,FMath::DegreesToRadians(14.*T)) *
                FQuat(FVector::RightVector,FMath::DegreesToRadians(44.*T));
            FTransform& Arm=Pose[Elbow];
            Arm.SetRotation((Parent.Inverse()*Turn*Parent*Arm.GetRotation()).GetNormalized());
        }

        // Follow the selected opponent without moving a weapon or disrupting
        // an authored attack. Both eyeballs, irises and corneas share each
        // globe's pivot. A faster glance precedes the larger head turn.
        void Gaze(const FVigilFrame& Frame,const FVigilBody& B,const FTransform& Actor,float Delta)
        {
            const FRig& R=*Rig;
            if (R.Head<0 || R.Eyes[0]<0 || R.Eyes[1]<0 || !B.Live() || Drinking) return;
            const bool Menu=Frame.Phase==TEXT("hub");
            const bool Looking=Action==TEXT("locomotion") || Action==TEXT("guard");
            const int32 Target=B.Id==Frame.LocalId?Frame.LockId:B.Target;
            const FVigilBody* Other=Target>0?Frame.Find(Target):nullptr;
            float Side=0.f, Up=0.f;
            if (Looking && (Menu || (Other && Other->Live())))
            {
                const FVector Focus=Menu?Frame.Camera:Other->World(Other->Height*.78f);
                const FVector Aim=R.Joint(Pose,R.Head).InverseTransformPosition(Actor.InverseTransformPosition(Focus)).GetSafeNormal();
                if (Aim.X>.24)
                {
                    const FRotator Angle=Aim.Rotation();
                    Side=FMath::Clamp(float(Angle.Yaw),-13.f,13.f);
                    Up=FMath::Clamp(float(Angle.Pitch),-7.f,7.f);
                }
            }
            const float Clock=Gait.Clock+float(B.Id%17)*.37f;
            const float Saccade=Looking?FMath::PerlinNoise1D(Clock*.83f)*2.1f:0.f;
            EyeSide=FMath::Lerp(EyeSide,Side*.32f+Saccade,Ease(24.f,Delta));
            EyeUp=FMath::Lerp(EyeUp,Up*.31f+Saccade*.23f,Ease(24.f,Delta));
            LookSide=FMath::Lerp(LookSide,Side*.62f,Ease(7.7f,Delta));
            LookUp=FMath::Lerp(LookUp,Up*.6f,Ease(7.7f,Delta));
            const FQuat HeadTurn=FRotator(LookUp,LookSide,0).Quaternion();
            Pose[R.Head].SetRotation((Pose[R.Head].GetRotation()*HeadTurn).GetNormalized());
            const FQuat Glance=FRotator(EyeUp,EyeSide,0).Quaternion();
            for (int32 Eye:R.Eyes) Pose[Eye].SetRotation((Pose[Eye].GetRotation()*Glance).GetNormalized());
        }

        void Eyelids(const FVigilFrame& Frame,const FVigilBody& B)
        {
            const FRig& R=*Rig;
            if (R.Lower<0) return;
            // Personal, repeatable cadence. A sharper closure and slower
            // reopening keep this readable in the mirror, even at 30 Hz.
            const float Seed=float((uint32(B.Id)*37u+uint32(R.Rest.Num())*13u)%71u)*.01f;
            const float Clock=FMath::Fmod(Gait.Clock,13.7f+Seed);
            const auto Blink=[](float T) { return Smooth(T/.068f)*(1.f-Smooth((T-.094f)/.13f)); };
            float Amount=FMath::Max3(Blink(Clock-2.75f-Seed),Blink(Clock-7.31f+Seed),Blink(Clock-11.24f-Seed));
            if (Flinch>.05f) Amount=FMath::Max(Amount,Smooth((Flinch-.1f)/.54f));
            if (B.Action==TEXT("death") || B.Action==TEXT("down") || B.Action==TEXT("executed"))
                Amount=FMath::Max(Amount,Smooth((Frame.Tick-B.ActionTick)*Vigil::Dt*3.f));
            R.Blink(Pose,Amount);
        }

        // Test the finite camera-to-player segment in posed mesh space. The
        // cart, shafts and four necks extend well beyond the combat capsule.
        // A fixed cutoff near the end of the view ray misses a tall ally
        // immediately in front of the player. Test the animated silhouette
        // against the player's face and torso, with clearance in centimetres.
        float AllyCover(UPoseableMeshComponent* Mesh,const FVector& Eye,const FVigilBody& Hero) const
        {
            const auto& Joints=Mesh->GetComponentSpaceTransforms();
            const FTransform& World=Mesh->GetComponentTransform();
            const double Height=FMath::Max(1.f,Hero.Height);
            float Cover=0.f;
            for (const double Fraction:{.51,.72,.90})
            {
                const FVector Ray=Hero.World(float(Height*Fraction))-Eye;
                const double Distance=Ray.Size();
                if (Distance<20.) continue;
                const FVector Direction=Ray/Distance;
                auto Test=[&](int32 Bone,double Radius)
                {
                    if (!Joints.IsValidIndex(Bone)) return;
                    const FVector To=World.TransformPosition(Joints[Bone].GetLocation())-Eye;
                    const double Depth=To|Direction;
                    if (Depth<0. || Depth>=Distance-6.) return;
                    const double Edge=Radius+21.*Depth/Distance-(To-Direction*Depth).Size();
                    const float Weight=Smooth(float(Edge/14.))*Smooth(float((Distance-Depth-6.)/20.));
                    Cover=FMath::Max(Cover,Weight);
                };
                Test(Rig->Pelvis,25.);
                Test(Rig->Spine,29.);
                Test(Rig->Head,17.);
                Test(Rig->Bone(TEXT("upperarm_l")),15.);
                Test(Rig->Bone(TEXT("upperarm_r")),15.);
            }
            return .96f*Cover;
        }

        float QuadrigaCover(UPoseableMeshComponent* Mesh,const FVigilBody& B,const FVector& Eye,const FVector& Aim) const
        {
            const FTransform& World=Mesh->GetComponentTransform();
            const FVector From=World.InverseTransformPosition(Eye);
            const FVector To=World.InverseTransformPosition(Aim-(Aim-Eye).GetSafeNormal()*20.);
            const auto& Joints=Mesh->GetComponentSpaceTransforms();
            float Cover=0.f;
            auto Capsule=[&](const FVector& A,const FVector& End,double Radius)
            {
                FVector P,Q;
                FMath::SegmentDistToSegmentSafe(From,To,A,End,P,Q);
                Cover=FMath::Max(Cover,Smooth(float((Radius+12.-FVector::Dist(P,Q))/22.)));
            };
            auto Oval=[&](int32 Joint,const FVector& Offset,const FVector& Extent)
            {
                if (!Joints.IsValidIndex(Joint)) return;
                const FTransform& T=Joints[Joint];
                const FVector P=(T.InverseTransformPosition(From)-Offset)/Extent;
                const FVector D=T.InverseTransformVector(To-From)/Extent;
                const double Along=FMath::Clamp(-(P|D)/FMath::Max(1.e-9,D.SizeSquared()),0.,1.);
                Cover=FMath::Max(Cover,Smooth(float((1.12-(P+D*Along).Size())/.24)));
            };
            const int32 Trunk=Rig->Bone(TEXT("body"));
            Oval(Trunk,FVector(-66,0,7),FVector(152,91,86));
            Oval(Rig->Bone(TEXT("chest")),FVector(1,0,-4),FVector(109,104,77));
            if (Joints.IsValidIndex(Trunk))
            {
                const FTransform& T=Joints[Trunk];
                Capsule(T.TransformPosition(FVector(-111,0,7)),T.TransformPosition(FVector(108,0,7)),69.);
            }
            static const FName Polls[]={TEXT("poll0"),TEXT("poll1"),TEXT("poll2"),TEXT("poll3")};
            static const FName Legs[]={TEXT("foreR"),TEXT("foreL"),TEXT("hindR"),TEXT("hindL")};
            static const FName Knees[]={TEXT("foreR_cannon"),TEXT("foreL_cannon"),TEXT("hindR_cannon"),TEXT("hindL_cannon")};
            static const FName Hooves[]={TEXT("foreR_hoof"),TEXT("foreL_hoof"),TEXT("hindR_hoof"),TEXT("hindL_hoof")};
            for (int32 I=0; I<4; ++I)
            {
                const int32 Hip=Rig->Bone(Legs[I]), Knee=Rig->Bone(Knees[I]), Hoof=Rig->Bone(Hooves[I]);
                if (Joints.IsValidIndex(Hip) && Joints.IsValidIndex(Knee) && Joints.IsValidIndex(Hoof))
                {
                    Capsule(Joints[Hip].GetLocation(),Joints[Knee].GetLocation(),29.);
                    Capsule(Joints[Knee].GetLocation(),Joints[Hoof].GetLocation(),17.);
                }
                if (B.Variant&(1<<I)) continue;
                const int32 Base=Rig->Horse[I], Poll=Rig->Bone(Polls[I]);
                if (!Joints.IsValidIndex(Base) || !Joints.IsValidIndex(Poll)) continue;
                Capsule(Joints[Base].GetLocation(),Joints[Poll].GetLocation(),40.);
                Oval(Poll,FVector(29,0,-8),FVector(63,36,58));
            }
            if (FMath::CountBits(uint32(B.Variant&15))<3 && Joints.IsValidIndex(Rig->Chariot))
            {
                Oval(Rig->Chariot,FVector(-47,0,65),FVector(143,145,100));
                const FTransform& Cart=Joints[Rig->Chariot];
                for (const double Side:{-1.,1.})
                {
                    Oval(Rig->Chariot,FVector(0,Side*138,0),FVector(124,29,124));
                    Capsule(Cart.TransformPosition(FVector(-5,Side*112,20)),
                        Cart.TransformPosition(FVector(307,Side*95,37)),13.);
                }
            }
            return .976f*Cover;
        }

        void Light(UPoseableMeshComponent* Mesh,const FVigilFrame& Frame,const FVigilBody& B,float Delta)
        {
            const int32 Flags=B.Conditions;
            FVector3f Rim=FVector3f::ZeroVector;
            if (Flags&VigilCondition::Burning) Rim+=FVector3f(1.8f,.25f,.019f)*(.65f+.25f*FMath::Sin(Gait.Clock*15.f));
            if (Flags&VigilCondition::Shielded) Rim+=FVector3f(.42f,.28f,.057f);
            if (Flags&VigilCondition::Standard) Rim+=FVector3f(.28f,.078f,.019f);
            if (Flags&VigilCondition::Marked) Rim+=FVector3f(.5f,.12f,.026f);
            if (Flags&VigilCondition::Rung) Rim+=FVector3f(.14f,.27f,.5f);
            if (Flags&VigilCondition::Invulnerable) Rim+=FVector3f(.18f,.24f,.32f);
            if (B.Action==TEXT("charge")) Rim+=FVector3f(.33f,.17f,.028f)*Unit(B.Charge);
            if (B.Kind==TEXT("chain_warden") && B.Phase>1) Rim+=FVector3f(.016f,.055f,.065f);
            const float Wet=(Flags&VigilCondition::Soaked)?1.f:(Flags&VigilCondition::Oiled)?.72f:Unit(Frame.Flood*.65f);
            const float Foil=(Flags&VigilCondition::Gilded)?1.f:(Flags&VigilCondition::Leafed)?.52f:0.f;
            float Fade=0.f, Breakup=0.f;
            const bool Hound=B.Kind==TEXT("gilt_hound");
            const bool Archer=B.Kind==TEXT("cinder_archer");
            const bool Sentinel=B.Kind==TEXT("bronze_sentinel");
            if (B.Hp<=0 && !B.IsHero() && B.DeathTick>0)
            {
                Breakup=Smooth(float(Frame.Tick-B.DeathTick-51)/30.f);
                if (!Hound && !Archer && !Sentinel) Fade=Breakup;
            }
            if (B.RungOut) Fade=FMath::Max(Fade,Smooth((Frame.Tick-B.DeathTick)/19.f));
            if (InWater) Fade=FMath::Max(Fade,1.f-Smooth((Frame.Tick-B.ActionTick)/12.f));
            const FVigilBody* Hero=Frame.Local();
            float Obscuring=0.f;
            float OcclusionRate=15.f;
            const bool Sight=Hero && B.Id!=Hero->Id && !Frame.Camera.IsNearlyZero() && Frame.Fighting();
            if (Sight && B.Kind==TEXT("quadriga"))
            {
                Obscuring=QuadrigaCover(Mesh,B,Frame.Camera,Hero->World(1.12f));
                OcclusionRate=Obscuring>Hidden?39.f:19.f;
            }
            else if (Sight && B.IsHero())
            {
                Obscuring=AllyCover(Mesh,Frame.Camera,*Hero);
                OcclusionRate=Obscuring>Hidden?54.f:23.f;
            }
            else if (Sight)
            {
                // The camera passes through all three statues after the split. Use the
                // same clearance for their sleeves and crown, including the original.
                const bool SplitStatue=B.Kind==TEXT("porphyry_empress") && Frame.Bodies.ContainsByPredicate(
                    [](const FVigilBody& Other){ return Other.Kind==TEXT("porphyry_empress") && Other.Variant!=0 && Other.Live(); });
                const FVector A=Frame.Camera, D=Hero->World(1.12f)-A;
                const FVector Centre=B.World(B.Height*.5f);
                const double Along=((Centre-A)|D)/FMath::Max(1.,D.SizeSquared());
                if (SplitStatue ? (Along>=-.27 && Along<.99) : (Along>=-.05 && Along<.90))
                {
                    const FVector Offset=A+D*Along-Centre;
                    const float Width=FMath::Max(42.f,B.Radius*90.f)+(SplitStatue?36.f:0.f);
                    const float HalfHeight=B.Height*50.f+(SplitStatue?25.f:0.f);
                    Obscuring=(SplitStatue?.95f:.72f)*Smooth(1.5f-float(Offset.Size2D())/Width)
                        *Smooth(1.65f-float(FMath::Abs(Offset.Z))/HalfHeight);
                    if (SplitStatue && Obscuring>Hidden) OcclusionRate=26.f;
                }
            }
            Hidden=FMath::Lerp(Hidden,Obscuring,Ease(OcclusionRate,Delta));
            Fade=FMath::Max(Fade,Hidden);
            const int32 Scatter=Hound?Rig->Bone(TEXT("Scatter")):Archer?Rig->Bone(TEXT("ash_progress")):
                Sentinel?Rig->Bone(TEXT("PerfectGuardCue")):INDEX_NONE;
            const FVector Control=Scatter>=0?Pose[Scatter].GetLocation()*.01:FVector::ZeroVector;
            // Only the floor camera sees the gilded surface. In the primary
            // view the three statues use identical colour and fading rules.
            const bool Empress=B.Kind==TEXT("porphyry_empress") && B.Phase>=2 && !Double && B.Live();
            const float Data[18]={Rim.X,Rim.Y,Rim.Z,0.f,Flash*Flash*ScaleOfHit*Frame.Flash,Wet,Echo?1.f:0.f,Fade,
                Unit(float(-Control.Y)),Unit(float(Control.Z)),Foil,Unit(float(Control.X)),
                float(Contact.X),float(Contact.Y),float(Contact.Z),0.f,Breakup,Empress?1.f:0.f};
            Mesh->SetCustomPrimitiveDataFloatArray(0,TConstArrayView<float>(Data,18));
        }

        void Update(const FVigilFrame& Frame,const FVigilBody& B,float Delta,bool Full)
        {
            const FRig& R=*Rig;
            UPoseableMeshComponent* Mesh=Component.Get();
            if (!Mesh) return;
            // Each fighter and all held props share this primitive. Keep the
            // pose current behind the choice cards so it resumes in place.
            const bool Visible=Frame.Phase!=TEXT("choice");
            if (Mesh->GetVisibleFlag()!=Visible) Mesh->SetVisibility(Visible,true);
            SelectDetail(Mesh,Frame,B,Full);
            const bool First=Last.IsEmpty();
            if (!First && Frame.Paused && !Frame.Online) return;
            const float ViewStep=Delta; // The camera can keep moving through hitstop.
            const bool Frozen=Frame.Tick<B.FrozenUntil;
            static const bool Whole=FParse::Param(FCommandLine::Get(),TEXT("VigilWholePoses"));
            const float Fraction=Whole || Frozen || Frame.Tick<B.ActionTick?0.f:Frame.PoseFraction;
            const bool WasHeld=Held;
            Held=Frozen;
            if (Frozen && !First) { Delta=0.f; PoseBudget=0.f; }
            Receive(Frame,B,Delta);
            Look.Apply(Mesh,R,B);
            const bool Locomotion=B.Action==TEXT("locomotion");
            const bool Menu=Frame.Phase==TEXT("hub");
            if (Menu && Frame.HeroPreview && B.Id==Frame.LocalId && B.IsHero())
            {
                if (!Portrait) Portrait=MakeUnique<FPortraitMips>();
                Portrait->Update(R);
            }
            else if (Portrait) Portrait.Reset();
            const bool Drowned=Frame.State==TEXT("drowned") && B.Action==TEXT("spawn") &&
                !Double && !B.IsHero() && B.Duration()>=120;
            const float Since=float(FMath::Max(0,FMath::Max(Frame.Tick,B.FrozenUntil)-B.ActionTick))+Fraction;
            const bool ReflectionOnly=Drowned && Since<48;
            if (InWater!=ReflectionOnly)
            {
                InWater=ReflectionOnly;
                Mesh->SetVisibleInSceneCaptureOnly(InWater);
                Mesh->SetCastShadow(!InWater);
            }
            const float Surface=R.Bundle==TEXT("martim") && !Menu?FEquipment::TargetFace(Frame,B):10000.f;
            const bool Reaction=B.Action==TEXT("hit_heavy") || B.Action==TEXT("hit_light");
            const bool Standing=Action==TEXT("down") && Locomotion;
            const bool Restart=B.ActionTick!=StartTick && !Locomotion && !WasHeld && !Frozen;
            const bool Post=R.Kind==TEXT("practice_post");
            const bool ReadyPost=Post && Frame.Defence && B.Action==TEXT("idle");
            const bool MovingArm=Post && Frame.Defence && (ReadyPost || B.Action==TEXT("post_sweep") ||
                B.Action==TEXT("post_overhead"));
            // Both stages of an execution have the same action id. The second
            // stage can arrive during hitstop, when the regular restart is held.
            const bool Executed=B.Action==TEXT("executed");
            const bool WasReserved=Reserved;
            Reserved=Executed && !B.IsHero() && !Post && B.Duration()<=8;
            const bool Released=Executed && B.Duration()>8 &&
                (WasReserved || (Post && Cue && Cue->Name==TEXT("pin")));
            const bool HoldStagger=Reserved && !First && (WasReserved || Action==TEXT("staggered"));
            const bool WasFinishing=Finish.Active;
            if (B.IsHero()) Finish.Step(Frame,B,Action,First);
            // One blade still bears the weight at the swap. Both clips share
            // the exact same transition pose, including hands and streamers.
            const bool Exchange=R.Kind==TEXT("sounder") && B.Recovery>6 &&
                ((B.Action==TEXT("sounder_port") && Action==TEXT("sounder_starboard")) ||
                 (B.Action==TEXT("sounder_starboard") && Action==TEXT("sounder_port")));
            // The escapement holds the extended needle while it reverses.
            // Crossfading from the prior sample could pull it off its stop.
            const bool PairedReturn=R.Kind==TEXT("horologist") && B.Action==TEXT("hour_return") &&
                Action==TEXT("hour_sweep") && Cue && Cue->Name==TEXT("hour_sweep_pair");
            const bool ChangedStand=Post && ReadyPost!=(Cue && Cue->Name==TEXT("post_ready"));
            bool Changed=First || B.Action!=Action || Restart || Released || ChangedStand || (WasFinishing && !Finish.Active);
            const bool Repeat=!Post && Reaction && Changed && (Action==TEXT("hit_heavy") || Action==TEXT("hit_light")) &&
                Frame.Tick-LastBlow<=6;
            if (Reaction && Changed) { LastBlow=Frame.Tick; Bias=0.f; }
            const bool WasRolling=Roll;
            if (Standing) RiseAge=0.f;
            else if (!Locomotion) RiseAge=-1.f;
            else if (RiseAge>=0.f)
            {
                RiseAge+=Delta;
                if (RiseAge>=.46f) { RiseAge=-1.f; Changed=true; }
            }
            if (Changed)
            {
                Action=B.Action;
                Drinking=Action==TEXT("flask");
                Cue=ReadyPost?R.Clip(TEXT("post_ready")):Resolve(B);
                if (Reserved) Cue=R.Any({TEXT("staggered"),TEXT("knockdown"),TEXT("hit_heavy"),TEXT("idle")});
                if (Action==TEXT("execute") && R.WeaponSet==TEXT("mattock") &&
                    CompactExecution(Frame,B,1.44f*R.Scale*float(Look.BodyScale.X)))
                    Cue=R.Clip(TEXT("execute_close"));
                if (Standing) Cue=R.Any({TEXT("rise"),TEXT("get_up")});
            }
            StartTick=B.ActionTick;
            LastTick=Frame.Tick;
            float Time=Cue?Cue->TimeFor(B,Frame.Tick,Fraction):0.f;
            // A client joining during the short reservation has no prior
            // stagger pose to hold. Start it at the settled part of the clip.
            if (Reserved && Cue) Time=FMath::Min(.9f,.45f*Cue->Seconds);
            // The reflection foreshadows the finished silhouette, then folds
            // down to meet the emerging body at its exact authored pose.
            if (Cue && InWater)
            {
                const float Meet=48.f/B.Duration();
                Time=Cue->Seconds*FMath::Lerp(.94f,Meet,Smooth(Since/48.f));
            }
            if (Cue && RiseAge>=0.f) Time=Cue->Seconds*Unit(RiseAge/.46f);
            if (Cue && Reaction)
            {
                if (Repeat) Bias=FMath::Max(0.f,LastFlinch-Time);
                Time=FMath::Min(Cue->Seconds,Time+Bias);
                LastFlinch=Time;
            }
            const bool Pinning=Action==TEXT("pinning_roll");
            const bool ShotRoll=Action==TEXT("roll_shot") || Pinning;
            float Target=Roll?AttackYaw:B.Yaw;
            const float AimBy=Pinning?.45f:.46f;
            if (ShotRoll) Target=B.Yaw+FMath::UnwindRadians(AttackYaw-B.Yaw)*(1.f-Smooth((Time-AimBy+.14f)/.14f));
            const float Gap=FMath::UnwindRadians(Target-Yaw);
            if (Roll || First || Menu) TurnTime=0.f;
            else if (TurnTime<=0.f && (FMath::Abs(Gap)>UE_PI/3.f || WasRolling))
                TurnTime=FMath::Clamp(FMath::Abs(Gap)/18.f,8.f*Vigil::Dt,11.f*Vigil::Dt);
            if (B.Windup>0 && Action!=TEXT("spawn"))
            {
                const float Remaining=(B.Windup-Since)*Vigil::Dt;
                if (Remaining>=0.f) TurnTime=FMath::Min(TurnTime,Remaining+Delta);
            }
            const float Turn=Frozen && !First?0.f : ShotRoll && Time<AimBy?FMath::Clamp(Gap,-27.f*Delta,27.f*Delta):
                TurnTime>0.f?Gap*Unit(Delta/TurnTime):Gap;
            TurnTime=FMath::Max(0.f,TurnTime-Delta);
            Yaw=FMath::UnwindRadians(Yaw+Turn);
            const float Split=B.Kind==TEXT("porphyry_empress") && B.Phase>=2?.78f:
                B.Kind==TEXT("quadriga") && FMath::CountBits(uint32(B.Variant&15))==3?.80f:1.f;
            PhaseScale=First?Split:FMath::FInterpConstantTo(PhaseScale,Split,Delta,.82f);
            const FVector Scale=Look.BodyScale*(R.Scale*PhaseScale);
            const FTransform Actor(Vigil::Rotation(Yaw),B.World(),Scale);
            Mesh->SetWorldTransform(Actor);

            PoseBudget+=Delta;
            const bool Far=Frame.Quality<2 && !B.IsHero() && !B.IsBoss() &&
                (Frame.Camera-Actor.GetLocation()).SizeSquared()>1200.*1200.;
            if (Far && Locomotion && !Changed && !WasHeld && !Frozen && RiseAge<0 && PoseBudget<.0332f)
            {
                Light(Mesh,Frame,B,B.IsHero()?ViewStep:Delta);
                return;
            }
            Delta=FMath::Min(.08f,PoseBudget);
            PoseBudget=0.f;
            Pose=R.Rest;
            const bool Guard=Action==TEXT("guard");
            const bool Moving=B.Vx*B.Vx+B.Vz*B.Vz>(Upper?.01f:.045f);
            const bool Overlay=Cue && Moving && (!Roll || (ShotRoll && Time>.48f)) && (Cue->Upper || Guard || RiseAge>=0.f);
            const bool AdjustMask=Upper!=Overlay;
            Upper=Overlay;
            const bool Normal=(Locomotion && RiseAge<0.f && !Finish.Active) || Overlay;
            const bool NewGait=Gait.Sample(R,B,Pose,Delta,Yaw,Turn,Normal,Menu);
            if (HoldStagger || Finish.Active) Pose=Last;
            else if (Cue)
            {
                if (B.Action==TEXT("petrified")) Time=0;
                R.Sample(*Cue,Time,Pose,1.f,Overlay);
                if (Close)
                {
                    const float Reach=Action==TEXT("thrust_1") || Action==TEXT("guard_thrust")?45.f:
                        Action==TEXT("thrust_2")?50.f:Action==TEXT("heavy")?120.f:0.f;
                    const float Left=Unit((B.Windup-Since)/FMath::Max(1,B.Windup));
                    // Ease into the close grip before contact even if the
                    // attacker is still covering the last part of a lunge.
                    const float Near=Smooth((135.f-Surface+Reach*Left)/55.f);
                    if (Near>0) R.Sample(*Close,Close->TimeFor(B,Frame.Tick,Fraction),Pose,Near);
                }
            }
            if (Exchange || PairedReturn || HoldStagger || Finish.Active) Blend=1.f;
            else if (!First && ((Changed && !Repeat) || NewGait || AdjustMask))
            {
                Source=Last;
                Blend=0.f;
                Transition=Locomotion?.14f:Roll?.065f:Guard?.083f:.095f;
                if (RiseAge>=0.f && Upper) Transition=2.f*Vigil::Dt;
                if (Action==TEXT("hit_heavy") || Action==TEXT("hit_light") || Released) Transition=.045f;
                if (Post) Transition=Action==TEXT("idle")?.104f:.027f;
                if (B.Windup>0) Transition=FMath::Min(Transition,FMath::Max(.025f,B.Windup*Vigil::Dt*.7f));
            }
            if (Blend<1.f && Source.Num()==Pose.Num())
            {
                Blend=Unit(Blend+Delta/Transition);
                const float Alpha=Smooth(Blend);
                for (int32 I=0;I<Pose.Num();++I)
                {
                    FTransform Mixed;
                    Mixed.Blend(Source[I],Pose[I],Alpha);
                    Pose[I]=Mixed;
                }
            }
            // A cancelled stroke can interrupt halfway through a blend, even in
            // hitstop. Collapse the branch before caching the pose for reuse.
            if (Post && !MovingArm)
            {
                const int32 Mount=R.Bone(TEXT("drill_mount"));
                if (Mount!=INDEX_NONE) Pose[Mount]=R.Rest[Mount];
            }
            Last=Pose;
            const bool Plant=(Normal || Guard || Reaction || Action==TEXT("guard_hit") || Action==TEXT("perfect_guard")) &&
                !Gait.Cue && FMath::Abs(Turn)<.09f && B.Live() && !Menu;
            const bool Suppress=Menu || Roll || Drinking || HoldStagger || Finish.Active || Executed ||
                Action==TEXT("down") || Action==TEXT("revive") || Action==TEXT("death") ||
                Action==TEXT("petrified") || Action==TEXT("spawn") || Action==TEXT("taunt");
            Dynamics.Apply(R,Pose,B,Since,Yaw,Turn,Delta,(Locomotion || Guard) && !Suppress,Suppress);
            if (R.Bundle==TEXT("martim") && B.Action==TEXT("sweep_3"))
                FEquipment::WiderTurn(R,Pose,B,Since);
            FinishPose(B,Actor,Delta,Normal,Plant,Turn);
            if (Menu && Frame.HeroPreview && Frame.FaceStudy>0 && B.Kind==TEXT("spatharios"))
                RestSabre(Frame.FaceStudy);
            if (Menu && Frame.HeroPreview && Action==TEXT("taunt") && R.Bundle==TEXT("kandelaptes") &&
                Cue && R.HandR>=0)
            {
                // The staff used to pass directly in front of both eyes at
                // the top of this greeting. Widen only that part of the
                // elbow arc, keeping hand, staff and rings together.
                const float Beat=107.f*Time/Cue->Seconds;
                const float Open=Smooth(Beat/12.f)*Smooth((47.f-Beat)/13.f);
                FBodyDynamics::Rotate(R,Pose,R.Parents[R.HandR],FVector::UpVector*FMath::DegreesToRadians(17.f*Open));
            }
            const bool Dawn=Frame.DawnSeconds>=0.f;
            const bool Resting=(Dawn || (Frame.TimeAtRest>=0.f && !Frame.HeroPreview)) && Locomotion &&
                B.IsHero() && B.Live() && B.Vx*B.Vx+B.Vz*B.Vz<.0025f;
            if (Resting)
                FRestPose::Apply(R,Pose,Dawn?Actor.InverseTransformPosition(Vigil::World(4,-14,6)):FVector(1300,0,265),
                    Dawn?Frame.DawnSeconds:Frame.TimeAtRest,float(B.Id%13)*1.13f);
            else if (R.Kind==TEXT("keeper")) KeeperArt::Apply(R,Pose,Frame,B,Actor);
            else Gaze(Frame,B,Actor,Delta);
            Eyelids(Frame,B);
            Equipment.Apply(R,Pose,B,Frame.Tick,Actor,Cue,Time,Surface,Delta,Fraction);
            if (!R.Fragments.IsEmpty() && B.Action!=TEXT("spawn")) Debris.Update(R,Pose,Delta);
            Mesh->BoneSpaceTransforms=Pose;
            Mesh->RefreshBoneTransforms();
            Light(Mesh,Frame,B,B.IsHero()?ViewStep:Delta);
        }
    };
}
