#include "Rendering/SkeletalMeshModel.h"
#include "VigilSkills.h"
#include "VigilHour.h"
#include "VigilActors.Rehearsal.inl"
#include "VigilActors.RestCheck.inl"

namespace VigilActorArt
{
    // Runs on the same controls and tracks the game consumes. No viewport or
    // simulation world is needed, so the cook machine can check serialized rigs.
    static bool CheckActor(const FString& Id,UVigilActorData* Data)
    {
        FRig R;
        auto Fail=[&](const TCHAR* Reason,FName Clip=NAME_None)
        {
            UE_LOG(LogTemp,Error,TEXT("Vigil actor check failed %s, %s, %s"),*Id,*Clip.ToString(),Reason);
            return false;
        };
        if (!R.Read(FName(*Id),Data)) return Fail(TEXT("invalid motion payload or ref skeleton"));
        const auto* Model=Data->Mesh->GetImportedModel();
        if (!Model || Model->LODModels.Num()<1 || Model->LODModels.Num()>3 ||
            Model->LODModels.Num()!=Data->Mesh->GetLODNum()) return Fail(TEXT("missing mesh level"));
        int32 PreviousFaces=MAX_int32;
        FString Totals;
        TSet<int32> BaseSlots;
        for (int32 Level=0; Level<Model->LODModels.Num(); ++Level)
        {
            const auto& Lod=Model->LODModels[Level];
            TSet<int32> Slots;
            int32 Faces=0;
            for (const auto& Section:Lod.Sections)
            {
                if (!Data->Mesh->GetMaterials().IsValidIndex(Section.MaterialIndex) || Section.BoneMap.IsEmpty())
                    return Fail(TEXT("invalid section or skin binding"));
                for (const auto Bone:Section.BoneMap)
                    if (!R.Rest.IsValidIndex(Bone)) return Fail(TEXT("invalid section bone index"));
                Slots.Add(Section.MaterialIndex);
                Faces+=Section.NumTriangles;
            }
            if (!Level) BaseSlots=Slots;
            if (Slots.Num()!=BaseSlots.Num()) return Fail(TEXT("material count differs at distance"));
            for (const int32 Slot:BaseSlots)
                if (!Slots.Contains(Slot)) return Fail(TEXT("material slots differ at distance"));
            if (Faces<1 || Faces>=PreviousFaces) return Fail(TEXT("invalid mesh detail progression"));
            PreviousFaces=Faces;
            Totals+=FString::Printf(TEXT("%s%d"),Level?TEXT("/"):TEXT(""),Faces);
        }
        UE_LOG(LogTemp,Display,TEXT("VIGIL_ACTOR_LODS %s levels=%d triangles=%s materials=%d"),
            *Id,Model->LODModels.Num(),*Totals,BaseSlots.Num());
        if (!R.Clip(TEXT("idle")) || !R.Sockets.Contains(TEXT("head")) || !R.Sockets.Contains(TEXT("chest")))
            return Fail(TEXT("idle/head/chest required"));
        if (!CheckReactions(R)) return Fail(TEXT("grounding, grip or mark changed on impact"));
        if (!CheckLongSpear(R)) return Fail(TEXT("spear reach, close grip or sweep timing"));
        if (!CheckRest(R)) return Fail(TEXT("settled posture, hand alignment, footing or gaze"));
        TSet<FName> WeaponMoves;
        if (Vigil::Hero(R.Kind))
        {
            TArray<FTransform> Local=R.Rest, Joints;
            R.Sample(*R.Clip(TEXT("idle")),0.f,Local);
            for (int32 I=0;I<Local.Num();++I) Joints.Add(R.Joint(Local,I));
            FVector L,H,Flame;
            if (!KeeperArt::Carrier(R,Joints,TEXT("shoulderL"),L) ||
                !KeeperArt::Carrier(R,Joints,TEXT("shoulderR"),H) ||
                !KeeperArt::Carrier(R,Joints,TEXT("nameFlame"),Flame) ||
                H.Y-L.Y<20. || FMath::Abs(Flame.Z*R.Scale-125.)>16. || FMath::Abs(Flame.Y*R.Scale)<37.)
                return Fail(TEXT("carried light missing or hidden"));
            const FName Required[]={TEXT("walk_f"),TEXT("run_f"),TEXT("guard"),TEXT("dodge_f"),
                TEXT("flask"),TEXT("revive"),TEXT("charge"),TEXT("hit_light_f"),TEXT("death_front")};
            for (const FName Name:Required) if (!R.Clip(Name)) return Fail(TEXT("missing player motion"),Name);
            if (!R.HasLegs || R.Primary<0 || R.HandR<0 || R.HandL<0 || !R.Sockets.Contains(TEXT("weaponTip")) ||
                !R.Sockets.Contains(TEXT("weaponBase"))) return Fail(TEXT("incomplete player rig"));
            if (R.Bundle==TEXT("toxotes") && (R.Cord[0]<0 || R.Cord[1]<0 || R.Flex.Num()<20))
                return Fail(TEXT("missing bow controls"));
            if (!R.WeaponSet.IsNone())
            {
                if (SelectActor(R.Kind,R.WeaponSet)!=R.Bundle || SelectActor(R.Kind,NAME_None)!=R.Kind)
                    return Fail(TEXT("weapon bundle selection"));
                const bool Book=R.WeaponSet==TEXT("codex");
                if (R.Parents[R.Primary]!=(Book?R.HandL:R.HandR)) return Fail(TEXT("weapon on wrong hand"));
                if (R.WeaponSet==TEXT("crossbow") && (R.Cord[0]>=0 || R.Cord[1]>=0 || !R.Flex.IsEmpty() ||
                    !R.Sockets.Contains(TEXT("muzzle")) || !R.Sockets.Contains(TEXT("leverGrip")) ||
                    !R.Sockets.Contains(TEXT("boltNock")) || R.Bone(TEXT("V_P_bolt"))<0))
                    return Fail(TEXT("missing crossbow mechanism"));
                if (R.WeaponSet==TEXT("mattock") && (R.Bone(TEXT("V_P_secondary"))>=0 || !R.Sockets.Contains(TEXT("support"))))
                    return Fail(TEXT("mattock grip or old shield"));
                if (R.WeaponSet==TEXT("mattock"))
                {
                    const FClip* Short=R.Clip(TEXT("execute_close"));
                    const FClip* Long=R.Clip(TEXT("execute"));
                    if (!Short || !Long || FMath::Abs(Short->Contact-Long->Contact)>.001f ||
                        FMath::Abs(Short->Seconds-Long->Seconds)>.001f)
                        return Fail(TEXT("mattock execution clock"));
                    WeaponMoves.Add(TEXT("execute_close"));
                }
                if (Book && (!R.Sockets.Contains(TEXT("pageL")) || !R.Sockets.Contains(TEXT("pageR")) ||
                    !R.Sockets.Contains(TEXT("muzzle")))) return Fail(TEXT("codex markers"));
                for (int32 Grade=1; Grade<=3; ++Grade)
                    if (!R.Props.ContainsByPredicate([Grade](const FProp& P)
                        { return P.Slot==0 && P.Grade==Grade && P.AtLeast; })) return Fail(TEXT("missing weapon tier"));
                // Check the serialized character against the combat table the
                // executable actually uses. Charged swings can release early.
                const auto& Kit=VigilCombat::Kit(R.Kind,R.WeaponSet);
                const auto& Gear=VigilCombat::Detail::Weapon(R.Kind,R.WeaponSet);
                for (const auto& Skill:Kit.Skills)
                    if (!R.Clip(Skill.Id)) return Fail(TEXT("missing weapon skill"),Skill.Id);
                FVigilBody User;
                User.Kind=R.Kind;
                User.Build.WeaponSet=R.WeaponSet;
                const FName Moves[]={Gear.Light[0].Id,Gear.Light[1].Id,Gear.Light[2].Id,Gear.Heavy.Id,
                    Gear.Close.Id,Kit.Skills[0].Id};
                for (const FName Move:Moves)
                {
                    WeaponMoves.Add(Move);
                    const FClip* C=R.Clip(Move);
                    User.Action=Move;
                    if (const auto* Setting=VigilCombat::Detail::MoveFor(User))
                    {
                        User.Windup=Setting->Windup;
                        User.Active=Setting->Active;
                        User.Recovery=Setting->Recovery;
                    }
                    else if (Move==TEXT("illuminate")) { User.Windup=14; User.Active=1; User.Recovery=23; }
                    else return Fail(TEXT("missing combat move"),Move);
                    if (!C || C->Loop || FMath::Abs(C->Contact*60.f-User.Windup)>.01f ||
                        (C->ActiveEnd>=0 && FMath::Abs(C->ActiveEnd*60.f-User.Windup-User.Active)>.01f) ||
                        FMath::Abs(C->Seconds*60.f-User.Duration())>.01f)
                        return Fail(TEXT("weapon contact clock"),Move);
                    if (R.WeaponSet==TEXT("crossbow") && Move!=Gear.Close.Id)
                    {
                        const auto Loaded=[&](int32 Tick)
                        {
                            TArray<FTransform> Test=R.Rest;
                            R.Sample(*C,C->TimeFor(User,Tick),Test);
                            return R.Joint(Test,R.Bone(TEXT("V_P_bolt"))).GetScale3D().GetAbsMax()>.1;
                        };
                        if (!Loaded(User.Windup-1) || Loaded(User.Windup+User.Active+User.Recovery/4) || !Loaded(User.Duration()-1))
                            return Fail(TEXT("quarrel release or reload"),Move);
                    }
                    for (const int32 Windup:{7,User.Windup*2})
                    {
                        User.Windup=Windup;
                        if (!FMath::IsNearlyEqual(C->TimeFor(User,Windup),C->Contact,.0001f))
                            return Fail(TEXT("weapon contact under retiming"),Move);
                    }
                }
                if (R.WeaponSet==TEXT("crossbow"))
                    for (const FName Roll : { FName(TEXT("pinning_roll_l")),FName(TEXT("pinning_roll_r")),FName(TEXT("pinning_roll_b")) })
                    {
                        const FClip* C=R.Clip(Roll);
                        if (!C || FMath::Abs(C->Contact*60.f-27.f)>.01f) return Fail(TEXT("missing directional release"),Roll);
                        WeaponMoves.Add(Roll);
                    }
            }
        }
        if (R.Kind==TEXT("chain_warden") && (R.Chain<0 || R.Chain+FChain::Total>R.Rest.Num()))
            return Fail(TEXT("incomplete chain"));
        TArray<FTransform> Pose;
        if (R.Kind==TEXT("alchemist"))
        {
            const int32 Pair=R.Bone(TEXT("V_P_two_tanks")), Fire=R.Bone(TEXT("V_P_tank_fire")),
                Brine=R.Bone(TEXT("V_P_tank_brine"));
            const FPoint* FirePort=R.Sockets.Find(TEXT("tankFire"));
            const FPoint* BrinePort=R.Sockets.Find(TEXT("tankBrine"));
            if (Pair<0 || Fire<0 || Brine<0 || R.Parents[Pair]!=R.Primary ||
                R.Parents[Fire]!=Pair || R.Parents[Brine]!=Pair || !FirePort || !BrinePort ||
                FirePort->Bone!=Pair || BrinePort->Bone!=Pair) return Fail(TEXT("siphon reservoir attachment"));
            int32 Cases=0;
            for (int32 Owner=0; Owner<3; ++Owner)
            for (int32 Flags=0; Flags<32; ++Flags)
            {
                FVigilBody Carrier;
                Carrier.Kind=Owner==0 ? TEXT("alchemist") : TEXT("echo");
                Carrier.EchoOf=Owner==1 ? TEXT("alchemist") : TEXT("martim");
                const bool Granted=(Flags&1)!=0, BrineOn=(Flags&2)!=0, Drinking=(Flags&4)!=0;
                if (Granted) Carrier.Boons.Add(TEXT("two_tanks"));
                Carrier.Combat.bBrine=BrineOn;
                Carrier.Gear=(Flags>>3)*0x555;
                Carrier.Action=Drinking ? TEXT("flask") : TEXT("jet_1");
                const FClip* C=R.Clip(Carrier.Action);
                if (!C) return Fail(TEXT("siphon test motion"),Carrier.Action);
                const float Time=C->Seconds*.5f;
                Pose=R.Rest;
                R.Sample(*C,Time,Pose);
                FEquipment Equipment;
                Equipment.Apply(R,Pose,Carrier,FMath::RoundToInt(Time*60.f),FTransform::Identity,C,Time,10000.f,Vigil::Dt);
                const auto Visible=[&](int32 Bone){ return R.Joint(Pose,Bone).GetScale3D().GetAbsMax()>.0001; };
                const bool Show=Granted && !Drinking && Owner!=2;
                if (Visible(Pair)!=Show || Visible(Fire)!=(Show && !BrineOn) || Visible(Brine)!=(Show && BrineOn) ||
                    Visible(R.Primary)==Drinking) return Fail(TEXT("siphon selection"));
                if (Show && FMath::Abs(FVector::Distance(R.At(Pose,TEXT("tankFire")),R.At(Pose,TEXT("tankBrine")))-20.6)>.01)
                    return Fail(TEXT("siphon reservoir centers"));
                ++Cases;
            }
            UE_LOG(LogTemp,Display,TEXT("VIGIL_TANK_CHECK cases=%d"),Cases);
        }
        if (R.Kind==TEXT("drowned_oarsman"))
        {
            // Six actors walking shoulder to shoulder should put different
            // feet forward but meet the same overhead contact on the same tick.
            const FClip* Strike=R.Clip(TEXT("overhead"));
            if (!Strike || !R.Clip(TEXT("walk_f")) || Strike->Contact<0)
                return Fail(TEXT("missing formation checks"));
            float Starts[6]={};
            double MinGap=1.;
            for (int32 I=0; I<6; ++I)
            {
                FGait Walker,RepeatWalker;
                FVigilBody Drowned;
                Drowned.Kind=R.Kind;
                Drowned.Id=I+2;
                Drowned.Vz=1.5f;
                Drowned.Action=TEXT("locomotion");
                Pose=R.Rest;
                Walker.Sample(R,Drowned,Pose,Vigil::Dt,0.f,0.f,true,false);
                Pose=R.Rest;
                RepeatWalker.Sample(R,Drowned,Pose,Vigil::Dt,0.f,0.f,true,false);
                if (Walker.Phase!=RepeatWalker.Phase || !Walker.Moving) return Fail(TEXT("unstable formation gait"));
                Starts[I]=Walker.Phase;
                for (int32 J=0;J<I;++J)
                {
                    const double Gap=FMath::Abs(double(Starts[J])-Starts[I]);
                    MinGap=FMath::Min(MinGap,FMath::Min(Gap,1.-Gap));
                }
                Drowned.Action=Strike->Name;
                Drowned.ActionTick=17;
                Drowned.Windup=45;
                Drowned.Active=7;
                Drowned.Recovery=42;
                Walker.Sample(R,Drowned,Pose,Vigil::Dt,0.f,0.f,false,false);
                if (Walker.Phase!=Starts[I] || !FMath::IsNearlyEqual(Strike->TimeFor(Drowned,62),Strike->Contact))
                    return Fail(TEXT("formation phase leaked into weapon contact"));
            }
            if (MinGap<.08) return Fail(TEXT("synchronized formation"));
            UE_LOG(LogTemp,Display,TEXT("VIGIL_GAIT_CHECK walkers=6 minstride=%.4f contact=45"),MinGap);
        }
        if (R.Kind==TEXT("bellfounder"))
        {
            const FName Markers[]={TEXT("handR"),TEXT("mallet_head"),TEXT("weaponTip"),TEXT("strike"),
                TEXT("rim"),TEXT("rimFront"),TEXT("rimRight"),TEXT("crack"),TEXT("clapper"),TEXT("furnace")};
            for (const FName Name:Markers)
                if (!R.Sockets.Contains(Name)) return Fail(TEXT("missing foundry socket"),Name);
            const FName Actions[]={TEXT("foundry_toll"),TEXT("foundry_echo"),TEXT("foundry_sweep"),TEXT("foundry_crush")};
            const int32 Ticks[]={90,81,60,75};
            for (int32 I=0; I<4; ++I)
            {
                const FClip* C=R.Clip(Actions[I]);
                if (!C || FMath::Abs(C->Contact*60.f-Ticks[I])>.01f) return Fail(TEXT("foundry clock"),Actions[I]);
                Pose=R.Rest;
                R.Sample(*C,C->Contact,Pose);
                const FVector Hit=R.At(Pose,TEXT("strike"));
                const FVector Centre=R.At(Pose,TEXT("mallet_head"));
                if (FMath::Abs((Hit-Centre).Size()-31.5)>.2 || FMath::Abs((Centre-R.At(Pose,TEXT("handR"))).Size()-181.)>.2)
                    return Fail(TEXT("mallet disconnected"),Actions[I]);
                if (I<2)
                {
                    const FVector Rim=R.At(Pose,TEXT("rim"));
                    const FVector Front=R.At(Pose,TEXT("rimFront"))-Rim;
                    const FVector Right=R.At(Pose,TEXT("rimRight"))-Rim;
                    const FVector Normal=FVector::CrossProduct(Front,Right).GetSafeNormal();
                    if (FMath::Abs((Hit-Rim)|Normal)>.5 || FMath::Abs((Hit-Rim).Size()-110.)>.5)
                        return Fail(TEXT("mallet misses bell lip"),Actions[I]);
                }
                else if (I==2 ? FMath::Abs(Hit.Size2D()-440.)>1. : (Hit-FVector(335.,0.,0.)).Size()>1.)
                    return Fail(TEXT("foundry contact out of range"),Actions[I]);
            }
        }
        const bool Keeper=R.Kind==TEXT("keeper");
        double KeeperContact=0., KeeperGrip=0.;
        if (Keeper)
        {
            if (!KeeperArt::CheckContacts(R,KeeperContact)) return Fail(TEXT("snuffer clock or contact"));
            if (!KeeperArt::CheckControls(R)) return Fail(TEXT("Keeper gaze or shutter"));
        }
        const bool Clockwork=R.Kind==TEXT("horologist");
        double NeedleError=0.;
        if (Clockwork)
        {
            const FName Markers[]={TEXT("axis"),TEXT("sun"),TEXT("moon"),TEXT("pivot"),TEXT("heel"),
                TEXT("needle"),TEXT("lens"),TEXT("ratchet"),TEXT("tooth"),TEXT("caughtTooth"),
                TEXT("handR"),TEXT("handL"),TEXT("gripR"),TEXT("gripL"),TEXT("keyGrip"),TEXT("pawlGrip")};
            for (const FName Name:Markers)
                if (!R.Sockets.Contains(Name)) return Fail(TEXT("missing Horologist socket"),Name);
            const FName Actions[]={TEXT("hour_sweep"),TEXT("hour_sweep_pair"),TEXT("hour_return"),
                TEXT("hour_sight"),TEXT("hour_noon"),TEXT("hour_noon_reverse"),TEXT("hour_eclipse")};
            const int32 Windup[]={72,72,60,78,VigilHour::Release,VigilHour::Release,48};
            const int32 Active[]={VigilHour::SweepTicks,VigilHour::SweepTicks,VigilHour::SweepTicks,6,1,1,24};
            const int32 Recovery[]={78,6,90,72,81,81,48};
            for (int32 I=0; I<int32(UE_ARRAY_COUNT(Actions)); ++I)
            {
                FVigilBody Stroke;
                Stroke.Action=I==1?Actions[0]:I==5?Actions[4]:Actions[I];
                Stroke.Windup=Windup[I];
                Stroke.Active=Active[I];
                Stroke.Recovery=Recovery[I];
                const FClip* C=R.Clip(Actions[I]);
                if (!C || C->Loop || FMath::Abs(C->Contact*60.f-Stroke.Windup)>.01f ||
                    FMath::Abs(C->ActiveEnd*60.f-Stroke.Windup-Stroke.Active)>.01f ||
                    FMath::Abs(C->Seconds*60.f-Stroke.Duration())>.01f)
                    return Fail(TEXT("Horologist action clock"),Actions[I]);
                if (I>=4) continue;
                // The ratchet holds the last damaging angle through the
                // six recovery ticks and the entire backswing warning.
                const int32 First=I==2?0:Stroke.Windup;
                const int32 Last=I==1?Stroke.Duration():Stroke.Windup+Stroke.Active-1;
                for (int32 Tick=First; Tick<=Last; ++Tick)
                {
                    Pose=R.Rest;
                    R.Sample(*C,C->TimeFor(Stroke,Tick),Pose);
                    const float Angle=I==3?0.f:VigilHour::SweepAngle(I==2,Tick-Stroke.Windup);
                    const FVector Direction(FMath::Cos(Angle),-FMath::Sin(Angle),0.);
                    const FVector Origin(0.,0.,100.*VigilHour::BladeHeight);
                    const FVector Heel=Origin+Direction*(100.*VigilHour::BladeInner);
                    const FVector Tip=Origin+Direction*(100.*VigilHour::BladeOuter);
                    NeedleError=FMath::Max(NeedleError,FVector::Dist(R.At(Pose,TEXT("pivot")),Origin));
                    NeedleError=FMath::Max(NeedleError,FVector::Dist(R.At(Pose,TEXT("heel")),Heel));
                    NeedleError=FMath::Max(NeedleError,FVector::Dist(R.At(Pose,TEXT("needle")),Tip));
                    NeedleError=FMath::Max(NeedleError,FVector::Dist(R.At(Pose,TEXT("lens")),Tip));
                    if (NeedleError>.15) return Fail(TEXT("needle misses combat clock"),Actions[I]);
                }
            }
            const FClip* Pair=R.Clip(Actions[1]);
            TArray<FTransform> From=R.Rest;
            R.Sample(*Pair,Pair->Seconds,From);
            Pose=R.Rest;
            R.Sample(*R.Clip(Actions[2]),0.f,Pose);
            for (const FName Name:Markers)
                if (FVector::Dist(R.At(From,Name),R.At(Pose,Name))>.1)
                    return Fail(TEXT("gap at needle reversal"),Name);
        }
        const bool Rowing=R.Kind==TEXT("sounder");
        const bool HoldsRig=Rowing || Clockwork;
        if (Rowing)
        {
            const FName Markers[]={TEXT("bow"),TEXT("keel"),TEXT("handR"),TEXT("handL"),
                TEXT("gripR"),TEXT("gripL"),TEXT("lockR"),TEXT("lockL"),TEXT("vaneR"),TEXT("vaneL"),
                TEXT("bladeR"),TEXT("bladeL"),TEXT("heelR"),TEXT("heelL"),TEXT("topR"),TEXT("topL"),
                TEXT("ridgeR"),TEXT("ridgeL")};
            for (const FName Name:Markers)
                if (!R.Sockets.Contains(Name)) return Fail(TEXT("missing Sounder socket"),Name);
            const FName Actions[]={TEXT("sounder_port"),TEXT("sounder_starboard"),TEXT("sounder_port_end"),
                TEXT("sounder_starboard_end"),TEXT("sounder_breaker"),TEXT("sounder_scull")};
            const int32 Windup[]={75,75,75,75,84,63}, Active[]={9,9,9,9,9,30}, Total[]={90,90,180,180,165,165};
            for (int32 I=0; I<6; ++I)
            {
                const FClip* C=R.Clip(Actions[I]);
                if (!C || FMath::Abs(C->Contact*60.f-Windup[I])>.01f ||
                    FMath::Abs(C->ActiveEnd*60.f-Windup[I]-Active[I])>.01f ||
                    FMath::Abs(C->Seconds*60.f-Total[I])>.01f) return Fail(TEXT("Sounder clock"),Actions[I]);
                if (I<4)
                {
                    Pose=R.Rest;
                    R.Sample(*C,.3f,Pose);
                    const double Signal=R.At(Pose,TEXT("vaneL")).Z-R.At(Pose,TEXT("vaneR")).Z;
                    if ((I%2?-Signal:Signal)<50.) return Fail(TEXT("wrong gate signal"),Actions[I]);
                }
                if (I>=2 && I<4)
                {
                    const FClip* Previous=R.Clip(Actions[3-I]);
                    TArray<FTransform> From=R.Rest;
                    R.Sample(*Previous,Previous->Seconds,From);
                    Pose=R.Rest;
                    R.Sample(*C,0.f,Pose);
                    for (const FName Name:Markers)
                        if (FVector::Dist(R.At(From,Name),R.At(Pose,Name))>.1)
                            return Fail(TEXT("gap at paired stroke"),Name);
                }
                for (int32 Tick=0; Tick<=Active[I]; ++Tick)
                {
                    Pose=R.Rest;
                    R.Sample(*C,(Windup[I]+Tick)/60.f,Pose);
                    for (int32 Side=0; Side<2; ++Side)
                    {
                        const FVector Blade=R.At(Pose,Side?TEXT("bladeL"):TEXT("bladeR"));
                        if (I<4 && Side!=I%2)
                        {
                            if (Blade.Z<100.) return Fail(TEXT("safe oar too low"),Actions[I]);
                            continue;
                        }
                        const double Sign=Side?-1.:1.;
                        FVector Hit(131.59027247,260.*Sign,0.);
                        if (I==5)
                        {
                            const double Angle=FMath::DegreesToRadians(15.+4.5*Tick);
                            const double Radius=FMath::Sqrt(235.*235.-62.*62.);
                            Hit=FVector(18.+Radius*FMath::Cos(Angle),Sign*(82.5+Radius*FMath::Sin(Angle)),42.);
                        }
                        if (FVector::Dist(Blade,Hit)>.25) return Fail(TEXT("oar misses attack"),Actions[I]);
                    }
                }
            }
        }
        if (R.Kind==TEXT("practice_post"))
        {
            if (!R.Clip(TEXT("pin")) || !R.Sockets.Contains(TEXT("strike")) ||
                !R.Sockets.Contains(TEXT("footR")) || !R.Sockets.Contains(TEXT("footL")))
                return Fail(TEXT("incomplete practice post"));
            const FVector Target=R.At(R.Rest,TEXT("strike"));
            if (FMath::Abs(Target.Z-127.)>.2 || FMath::Abs(Target.X-28.2)>.2)
                return Fail(TEXT("misplaced practice target"));
            const int32 Mount=R.Bone(TEXT("drill_mount"));
            const FClip* Ready=R.Clip(TEXT("post_ready"));
            if (Mount<0 || R.Rest[Mount].GetScale3D().GetAbsMax()>=.0001 || !Ready ||
                !R.Sockets.Contains(TEXT("drillAxle")) || !R.Sockets.Contains(TEXT("drillTip")))
                return Fail(TEXT("missing or exposed practice arm"));
            Pose=R.Rest;
            R.Sample(*Ready,0.f,Pose);
            if (Pose[Mount].GetScale3D().GetAbsMax()<.99) return Fail(TEXT("hidden ready arm"));
            for (const bool Sweep : {true,false})
            {
                FVigilBody Stroke;
                Stroke.Action=Sweep?TEXT("post_sweep"):TEXT("post_overhead");
                Stroke.Windup=Sweep?72:84;
                Stroke.Active=Sweep?9:1;
                Stroke.Recovery=Sweep?84:96;
                const FClip* C=R.Clip(Stroke.Action);
                if (!C || FMath::Abs(C->Contact*60.f-Stroke.Windup)>.01f ||
                    FMath::Abs(C->ActiveEnd*60.f-Stroke.Windup-Stroke.Active)>.01f ||
                    FMath::Abs(C->Seconds*60.f-Stroke.Duration())>.01f)
                    return Fail(TEXT("practice stroke clock"),Stroke.Action);
                for (int32 Step=0; Step<Stroke.Active; ++Step)
                {
                    const double Angle=FMath::DegreesToRadians(Sweep?-55.+13.75*Step:0.);
                    const FVector Tip(255.*FMath::Cos(Angle),-255.*FMath::Sin(Angle),115.);
                    Pose=R.Rest;
                    R.Sample(*C,C->TimeFor(Stroke,Stroke.Windup+Step),Pose);
                    if (FVector::Dist(R.At(Pose,TEXT("drillAxle")),FVector(0.,0.,115.))>.15 ||
                        FVector::Dist(R.At(Pose,TEXT("drillTip")),Tip)>.15)
                        return Fail(TEXT("practice arm misses active tick"),Stroke.Action);
                }
            }
            for (const TCHAR* Reaction : { TEXT("hit_light"),TEXT("hit_heavy"),TEXT("staggered"),TEXT("executed") })
            {
                for (const TCHAR* Suffix : { TEXT("_f"),TEXT("_b"),TEXT("_l"),TEXT("_r") })
                {
                    const FName Name(*(FString(Reaction)+Suffix));
                    const FClip* C=R.Clip(Name);
                    if (!C) return Fail(TEXT("missing directional recoil"),Name);
                    Pose=R.Rest;
                    R.Sample(*C,FMath::Min(C->Seconds*.19f,.13f),Pose);
                    if ((R.At(Pose,TEXT("strike"))-Target).Size()<2. ||
                        !R.At(Pose,TEXT("footL")).Equals(R.At(R.Rest,TEXT("footL")),.01) ||
                        !R.At(Pose,TEXT("footR")).Equals(R.At(R.Rest,TEXT("footR")),.01))
                        return Fail(TEXT("missing recoil or sliding practice base"),Name);
                }
            }
        }
        FVigilBody B;
        B.Kind=R.Kind;
        int32 Samples=0, Contacts=0, Grips=0;
        double PrimaryError=0., SupportError=0., RawDrift=0.;
        for (const auto& Entry:R.Clips)
        {
            const FClip& C=Entry.Value;
            for (const FChannel& Ch:C.Tracks)
            {
                float Previous=-1.f;
                for (int32 I=0;I<Ch.Count;++I)
                {
                    const FKey& Key=R.Keys[Ch.Start+I];
                    if (Key.Time<=Previous || (Ch.Kind==1 && !Key.Rotation().IsNormalized()))
                        return Fail(TEXT("key time or unit rotation"),C.Name);
                    Previous=Key.Time;
                }
            }
            B.Action=C.Name;
            B.Windup=FMath::Max(0,FMath::RoundToInt(C.Contact*60.f));
            B.Active=FMath::Max(1,FMath::RoundToInt((C.ActiveEnd-C.Contact)*60.f));
            B.Recovery=FMath::Max(1,FMath::RoundToInt(C.Seconds*60.f)-B.Windup-B.Active);
            if (!C.Loop && C.Contact>0.f)
            {
                ++Contacts;
                if (!FMath::IsNearlyEqual(C.TimeFor(B,B.Windup),C.Contact,.0001f))
                    return Fail(TEXT("retimed contact marker"),C.Name);
            }
            FEquipment Equipment;
            const bool TwoHands=R.WeaponSet==TEXT("mattock") || R.WeaponSet==TEXT("crossbow");
            const bool Coupled=R.Sockets.Contains(TEXT("support")) && (C.Name==TEXT("idle") || C.Name==TEXT("guard") ||
                (TwoHands && (WeaponMoves.Contains(C.Name) || C.Name==TEXT("charge") || C.Name==TEXT("execute"))) ||
                C.Name==TEXT("axe_1") || C.Name==TEXT("axe_2") || C.Name==TEXT("axe_3") || C.Name==TEXT("axe_heavy") ||
                C.Name==TEXT("jet_1") || C.Name==TEXT("jet_2") || C.Name==TEXT("jet_3") || C.Name==TEXT("wildfire") ||
                C.Name==TEXT("keel_splitter") || C.Name==TEXT("stock_check") || C.Name==TEXT("shipbreaker"));
            const auto ShaftError=[&]()
            {
                if (HoldsRig) return FMath::Max(FVector::Dist(R.At(Pose,TEXT("handR")),R.At(Pose,TEXT("gripR"))),
                                              FVector::Dist(R.At(Pose,TEXT("handL")),R.At(Pose,TEXT("gripL"))));
                if (R.WeaponSet==TEXT("crossbow")) return FVector::Dist(R.At(Pose,TEXT("handL")),R.At(Pose,TEXT("leverGrip")))*R.Scale;
                const FVector Rear=R.At(Pose,TEXT("handR"));
                const FVector Axis=(R.At(Pose,TEXT("support"))-Rear).GetSafeNormal();
                return FVector::CrossProduct(R.At(Pose,TEXT("handL"))-Rear,Axis).Size()*R.Scale;
            };
            const int32 N=FMath::Max(2,HoldsRig || Keeper || (TwoHands && Coupled)?
                FMath::RoundToInt(C.Seconds*120.f):FMath::CeilToInt(C.Seconds*30.f));
            for (int32 S=0;S<=N;++S)
            {
                const float T=FMath::Min(C.Seconds,(S+(Coupled?.317f:0.f))*C.Seconds/N);
                Pose=R.Rest;
                R.Sample(C,T,Pose);
                B.Gear=(S%4)*0x555;
                if (Coupled || HoldsRig) RawDrift=FMath::Max(RawDrift,ShaftError());
                Equipment.Apply(R,Pose,B,FMath::RoundToInt(T*60.f),FTransform::Identity,&C,T,10000.f,C.Seconds/N);
                if (Coupled || HoldsRig) { SupportError=FMath::Max(SupportError,ShaftError()); ++Grips; }
                if (Keeper)
                {
                    const FVector Hand=R.At(Pose,TEXT("handR"));
                    KeeperGrip=FMath::Max(KeeperGrip,FVector::Dist(Hand,R.At(Pose,TEXT("snuffGrip"))));
                    KeeperGrip=FMath::Max(KeeperGrip,FMath::Abs(FVector::Dist(Hand,R.At(Pose,TEXT("snuffTip")))-280.));
                }
                if (Clockwork && (C.Name==TEXT("idle") || C.Name==TEXT("walk_f") || C.Name==TEXT("staggered") ||
                    C.Name==TEXT("hour_noon") || C.Name==TEXT("hour_noon_reverse")) &&
                    R.At(Pose,TEXT("needle")).Size2D()>116.15) return Fail(TEXT("exposed stowed blade"),C.Name);
                for (const FTransform& Joint:Pose)
                {
                    if (!Joint.IsValid()) return Fail(TEXT("invalid sampled transform"),C.Name);
                }
                for (const auto& Pair:R.Sockets)
                {
                    const FVector W=R.At(Pose,Pair.Key);
                    if (W.ContainsNaN() || W.SizeSquared()>3000.*3000.) return Fail(TEXT("socket outside rig"),C.Name);
                }
                if (R.Primary>=0 && B.Action!=TEXT("flask"))
                {
                    const double Length=(R.At(Pose,TEXT("weaponTip"))-R.At(Pose,TEXT("weaponBase"))).Size();
                    if (!FMath::IsFinite(Length) || Length<5 || Length>450) return Fail(TEXT("weapon span"),C.Name);
                    if (R.Bundle==TEXT("martim"))
                    {
                        const FVector Butt=R.At(Pose,TEXT("weaponBase"));
                        const FVector Axis=(R.At(Pose,TEXT("weaponTip"))-Butt).GetSafeNormal();
                        const FVector Offset=R.At(Pose,TEXT("handR"))-Butt;
                        const double Along=Offset|Axis;
                        const double Error=(Offset-Axis*Along).Size();
                        PrimaryError=FMath::Max(PrimaryError,Error);
                        if (Error>.025 || Along<38. || Length-Along<63.98 || FMath::Abs(Length-260.)>.05)
                            return Fail(TEXT("spear shaft detached or grip outside bindings"),C.Name);
                    }
                    else
                    {
                        const bool Left=R.Bundle==TEXT("toxotes") || R.WeaponSet==TEXT("codex");
                        const FVector Grip=R.At(Pose,Left?TEXT("handL"):TEXT("handR"));
                        const double Error=(R.Joint(Pose,R.Primary).GetLocation()-Grip).Size()*R.Scale;
                        PrimaryError=FMath::Max(PrimaryError,Error);
                        if (Error>.025) return Fail(TEXT("weapon not attached to gripping hand"),C.Name);
                    }
                }
                ++Samples;
            }
        }
        if (Rowing)
        {
            UE_LOG(LogTemp,Display,TEXT("VIGIL_OAR_CHECK samples=%d raw=%.3fmm corrected=%.3fmm"),
                Grips,10.*RawDrift,10.*SupportError);
            if (SupportError>.05) return Fail(TEXT("palm separated from oar handle"));
        }
        if (Clockwork)
        {
            UE_LOG(LogTemp,Display,TEXT("VIGIL_HOUR_CHECK samples=%d needle=%.3fmm crank=%.3fmm"),
                Grips,10.*NeedleError,10.*SupportError);
            if (SupportError>.05) return Fail(TEXT("palm separated from winding crank"));
        }
        if (Keeper)
        {
            UE_LOG(LogTemp,Display,TEXT("VIGIL_KEEPER_CHECK samples=%d contact=%.3fmm grip=%.3fmm"),
                Samples,10.*KeeperContact,10.*KeeperGrip);
            if (KeeperGrip>.05) return Fail(TEXT("snuffer separated from hand"));
        }
        if (R.Primary>=0)
        {
            UE_LOG(LogTemp,Display,TEXT("VIGIL_GRIP_CHECK %s primary=%.3fmm support=%d raw=%.3fmm corrected=%.3fmm"),
                *Id,10.*PrimaryError,Grips,10.*RawDrift,10.*SupportError);
            if (SupportError>FMath::Max(.3,RawDrift+.01)) return Fail(TEXT("support IK increased radial error"));
        }
        Pose=R.Rest;
        R.Sample(*R.Clip(TEXT("idle")),0,Pose);
        UE_LOG(LogTemp,Display,TEXT("VIGIL_ACTOR_CHECK %s PASS bones=%d clips=%d poses=%d contacts=%d props=%d head=%.1fcm chest=%.1fcm"),
            *Id,R.Rest.Num(),R.Clips.Num(),Samples,Contacts,R.Props.Num(),R.At(Pose,TEXT("head")).Z*R.Scale,R.At(Pose,TEXT("chest")).Z*R.Scale);
        return true;
    }
}
