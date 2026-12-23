// Local, untethered to gameplay physics. One 15 cm grid spans the whole nave.
// Advancing on even game ticks keeps wake propagation stable through hitching,
// network interpolation and pause without rendering an extra offscreen pass.
namespace VigilNavePrivate
{
    struct FWater
    {
        static constexpr int32 Width=240, Depth=320, Count=Width*Depth;
        static constexpr float Pitch=.15f;
        TArray<float> Now, Before, Wet;
        TStrongObjectPtr<UTexture2D> Map;
        int32 LastStep=-1;

        FWater()
        {
            Wet.SetNumUninitialized(Count);
            for (int32 I=0; I<Count; ++I)
            {
                const float X=(I%Width+.5f-Width*.5f)*Pitch;
                const float Z=(I/Width+.5f-Depth*.5f)*Pitch;
                // Use the same solids as the camera and weapon traces so a
                // wave diffracts around a plinth instead of passing through.
                Wet[I]=FMath::Abs(X)>9.8f && VigilArena::Blocked(X,Z,X,Z) ? 0.f : 1.f;
            }
        }

        explicit FWater(UMaterialInstanceDynamic* Paving) : FWater()
        {
            TArray<FColor> Blank;
            Blank.Init(FColor(128,128,0),Count);
            TConstArrayView64<uint8> Data(reinterpret_cast<const uint8*>(Blank.GetData()),Count*sizeof(FColor));
            Map.Reset(UTexture2D::CreateTransient(Width,Depth,PF_B8G8R8A8,NAME_None,Data));
            if (!Map.IsValid()) return;
            Map->NeverStream=true;
            Map->SRGB=false;
            Map->CompressionSettings=TC_Masks;
            Map->Filter=TF_Bilinear;
            Map->AddressX=TA_Clamp;
            Map->AddressY=TA_Clamp;
            Map->UpdateResource();
            Paving->SetTextureParameterValue(TEXT("WaterResponse"),Map.Get());
        }

        void Disturb(float X, float Z, float Radius, float Force)
        {
            if (!(FMath::Abs(X)<18.f && FMath::Abs(Z)<24.f)) return;
            const float U=X/Pitch+Width*.5f-.5f, V=Z/Pitch+Depth*.5f-.5f;
            const float R=1.5f*Radius/Pitch, Gain=1.f/(R*R);
            const int32 Left=FMath::Max(1,FMath::FloorToInt(U-R));
            const int32 Right=FMath::Min(Width-2,FMath::CeilToInt(U+R));
            const int32 NearRow=FMath::Max(1,FMath::FloorToInt(V-R));
            const int32 FarRow=FMath::Min(Depth-2,FMath::CeilToInt(V+R));
            for (int32 Row=NearRow; Row<=FarRow; ++Row)
            {
                for (int32 Col=Left; Col<=Right; ++Col)
                {
                    const float Bell=1.f-(FMath::Square(Col-U)+FMath::Square(Row-V))*Gain;
                    const int32 I=Row*Width+Col;
                    // A depression pushes the displaced water into a raised
                    // rim. The radial integral is zero, avoiding a sustained
                    // trough under repeated steps or a stationary boss.
                    if (Bell>0) Now[I]-=Force*Bell*Bell*(4.f*Bell-3.f)*Wet[I];
                }
            }
        }

        void StepBody(const FVigilBody& B, int32 Step, float Ago, float Level)
        {
            if (!B.Live() || B.Y>Level+.12f || (B.Variant && B.Kind==TEXT("porphyry_empress"))) return;
            const float Speed=FMath::Sqrt(B.Vx*B.Vx+B.Vz*B.Vz);
            if (!(Speed>.27f && Speed<18.f)) return;
            const float X=B.X-Ago*B.Vx, Z=B.Z-Ago*B.Vz;
            if (B.Kind==TEXT("sounder"))
            {
                // The hull displaces water continuously. Its prow is 1.39 m
                // ahead of the root, with the waterline one grid cell aft.
                // Both oars plant during the warnings, ending the glide.
                if (B.Action!=TEXT("locomotion")) return;
                const float FX=FMath::Sin(B.Yaw), FZ=FMath::Cos(B.Yaw);
                const float Run=FMath::Min(1.f,Speed/2.4f);
                Disturb(X+1.24f*FX,Z+1.24f*FZ,.43f,.0028f*Run);
                for (float Across : {-.54f,.54f})
                    Disturb(X-.52f*FX+Across*FZ,Z-.52f*FZ-Across*FX,.33f,.0012f*Run);
                return;
            }
            const float Size=FMath::Clamp(B.Radius,.25f,.98f);
            const int32 Stride=FMath::Clamp(FMath::RoundToInt(10.f-.63f*Speed),4,10);
            const int32 Phase=Step+B.Id%19;
            if (Phase%Stride==0)
            {
                const float Side=((Phase/Stride)&1 ? 1.f : -1.f)*Size*.38f/Speed;
                Disturb(X+Side*B.Vz,Z-Side*B.Vx,.22f+.29f*Size,.008f+.014f*Size);
            }
            if (Speed>1.5f) Disturb(X,Z,.17f+.48f*Size,FMath::Min(.006f,Speed*.00072f));
        }

        void Propagate()
        {
            // Damped 2-D wave equation. CFL = c * dt / dx = sqrt(.395)
            // for 2.83 m/s at 30 Hz. The outer row and column stay at rest.
            float* Previous=Before.GetData();
            const float* H=Now.GetData();
            const float* Mask=Wet.GetData();
            for (int32 Row=1; Row<Depth-1; ++Row)
            {
                for (int32 I=Row*Width+1; I<(Row+1)*Width-1; ++I)
                {
                    const float Laplace=H[I-1]+H[I+1]+H[I-Width]+H[I+Width]-4.f*H[I];
                    Previous[I]=Mask[I]*(H[I]+.925f*(H[I]-Previous[I])+.395f*Laplace);
                }
            }
            Swap(Now,Before);
        }

        // The rolling breaker travels at 10 m/s, faster than free waves
        // on the 2.83 m/s grid. Bend the reflected light directly under its
        // measured footprint, without injecting a free wave into the gap.
        // The ordinary blade impact events still excite the physical water.
        void SounderPressure(const FVigilFrame& Frame,FColor* Pixels) const
        {
            if (Frame.State!=TEXT("drowned")) return;
            for (const FVigilField& Zone : Frame.Fields)
            {
                if (Frame.Tick<Zone.Start || Frame.Tick>=Zone.Until || Zone.R<=0) continue;
                const bool Port=Zone.Kind==TEXT("sounder_port");
                const bool Breaker=Zone.Kind==TEXT("sounder_breaker");
                if (!Port && !Breaker && Zone.Kind!=TEXT("sounder_starboard")) continue;
                const float DX=Zone.Tx-Zone.X, DZ=Zone.Tz-Zone.Z;
                const float Length=FMath::Sqrt(DX*DX+DZ*DZ);
                if (Length<=Pitch) continue;
                const float FX=DX/Length,FZ=DZ/Length;
                const float Step=Length/(Zone.Until-Zone.Start);
                const int32 Age=Frame.Tick-Zone.Start;
                const float A=FMath::Max(0.f,Age*Step-.15f);
                const float B=FMath::Min(Length,(Age+1)*Step+.15f);
                const float Half=(B-A)*.5f,Center=(B+A)*.5f;
                const float X=Zone.X+FX*Center,Z=Zone.Z+FZ*Center;
                const float ExtentX=FMath::Abs(FX)*Half+FMath::Abs(FZ)*Zone.R;
                const float ExtentZ=FMath::Abs(FZ)*Half+FMath::Abs(FX)*Zone.R;
                const int32 Left=FMath::Max(1,FMath::FloorToInt((X-ExtentX)/Pitch+Width*.5f-.5f));
                const int32 Right=FMath::Min(Width-2,FMath::CeilToInt((X+ExtentX)/Pitch+Width*.5f-.5f));
                const int32 NearRow=FMath::Max(1,FMath::FloorToInt((Z-ExtentZ)/Pitch+Depth*.5f-.5f));
                const int32 FarRow=FMath::Min(Depth-2,FMath::CeilToInt((Z+ExtentZ)/Pitch+Depth*.5f-.5f));
                for (int32 Row=NearRow; Row<=FarRow; ++Row)
                for (int32 Col=Left; Col<=Right; ++Col)
                {
                    const int32 I=Row*Width+Col;
                    if (Wet[I]<=0) continue;
                    const float PX=(Col+.5f-Width*.5f)*Pitch, PZ=(Row+.5f-Depth*.5f)*Pitch;
                    const float U=((PX-X)*FX+(PZ-Z)*FZ)/Half;
                    if (FMath::Abs(U)>=1.f) continue;
                    const float Across=(PX-X)*FZ-(PZ-Z)*FX;
                    const float Local=Port ? Across : -Across;
                    float Inside=Zone.R-FMath::Abs(Across);
                    if (!Breaker) Inside=FMath::Min(Inside,FMath::Max(.3f-Local,Local-2.5f));
                    // A bilinear sample can reach a cell diagonal away.
                    // Leave that whole filter support clear on the safe side.
                    const float Edge=FMath::Clamp(Inside/Pitch-1.42f,0.f,1.f);
                    if (Edge<=0 || VigilArena::Blocked(Frame,Zone.X+FZ*Across,Zone.Z-FX*Across,PX,PZ)) continue;
                    // Opposing slopes on the leading and trailing faces.
                    // Peak 27 encoded units, or .038 slope before filtering.
                    const float Push=94.f*U*FMath::Square(1.f-U*U)*Edge;
                    FColor& Pixel=Pixels[I];
                    Pixel.R=uint8(FMath::Clamp(int32(Pixel.R)+FMath::RoundToInt(Push*FX),0,255));
                    Pixel.G=uint8(FMath::Clamp(int32(Pixel.G)+FMath::RoundToInt(Push*FZ),0,255));
                }
            }
        }

        // Broad underlight from the actual burning fields. The two slope
        // channels stay untouched. Max blending keeps many overlapping
        // pools bounded and independent of packet order.
        void Firelight(const FVigilFrame& Frame,FColor* Pixels) const
        {
            if (Frame.State!=TEXT("drowned")) return;
            for (const FVigilField& Zone : Frame.Fields)
            {
                if (Frame.Tick<Zone.Start || Frame.Tick>=Zone.Until) continue;
                if (Zone.Kind!=TEXT("fire") && !(Zone.Kind==TEXT("oil") && Zone.Lit>0)) continue;
                if (!(Zone.R>0 && FMath::Abs(Zone.X)<18.f && FMath::Abs(Zone.Z)<24.f)) continue;
                // The tongues advance at 3.54 radii a second. Let them
                // lead the broad return. Both fade out in the last 250 ms.
                const int32 Age=Frame.Tick-FMath::Max(Zone.Start,Zone.Lit);
                if (Age<=0) continue;
                const float Rise=FMath::Min(1.f,Age/18.f);
                const float Tail=FMath::Min(1.f,(Zone.Until-Frame.Tick)/15.f);
                const float Energy=255.f*Rise*Rise*(3.f-2.f*Rise)*Tail;
                const float U=Zone.X/Pitch+Width*.5f-.5f, V=Zone.Z/Pitch+Depth*.5f-.5f;
                const float Radius=(FMath::Min(Zone.R,4.5f)+1.25f)/Pitch;
                const float Scale=1.f/(Radius*Radius);
                const int32 Left=FMath::Max(1,FMath::FloorToInt(U-Radius));
                const int32 Right=FMath::Min(Width-2,FMath::CeilToInt(U+Radius));
                const int32 NearRow=FMath::Max(1,FMath::FloorToInt(V-Radius));
                const int32 FarRow=FMath::Min(Depth-2,FMath::CeilToInt(V+Radius));
                for (int32 Row=NearRow; Row<=FarRow; ++Row)
                {
                    const float Light=1.f-FMath::Square(Row-V)*Scale;
                    for (int32 Col=Left; Col<=Right; ++Col)
                    {
                        const int32 I=Row*Width+Col;
                        const float Bell=Light-FMath::Square(Col-U)*Scale;
                        if (Bell>0 && Wet[I]>0)
                            Pixels[I].B=FMath::Max(Pixels[I].B,uint8(Energy*Bell*Bell+.5f));
                    }
                }
            }
        }

        void Upload(const FVigilFrame& Frame)
        {
            // The RHI can consume these bytes several frames after the owner
            // has been destroyed. The cleanup functor owns the entire packet.
            struct FPacket
            {
                FUpdateTextureRegion2D Region{0,0,0,0,Width,Depth};
                FColor Pixels[Count];
            };
            const auto Packet=MakeShared<FPacket,ESPMode::ThreadSafe>();
            const float* H=Now.GetData();
            auto Encode=[](float Delta)
            {
                constexpr float Scale=127.f/(2.f*Pitch*.18f);
                return uint8(FMath::Clamp(128.5f+Delta*Scale,0.f,255.f));
            };
            for (int32 I=0; I<Width; ++I) Packet->Pixels[I]=Packet->Pixels[Count-1-I]=FColor(128,128,0);
            for (int32 I=Width; I<Count-Width; ++I)
                Packet->Pixels[I]=FColor(Encode(H[I-1]-H[I+1]),Encode(H[I-Width]-H[I+Width]),0);
            SounderPressure(Frame,Packet->Pixels);
            Firelight(Frame,Packet->Pixels);
            Map->UpdateTextureRegions(0,1,&Packet->Region,Width*sizeof(FColor),sizeof(FColor),
                reinterpret_cast<uint8*>(Packet->Pixels),
                [Packet](uint8*,const FUpdateTextureRegion2D*){ (void)Packet; });
        }

        bool Advance(const FVigilFrame& Frame, float Level)
        {
            if (Frame.Paused && !Frame.Online) return false;
            const int32 Goal=Frame.Tick/2;
            if (LastStep<0 || Goal<LastStep || Goal-LastStep>12)
            {
                Now.Init(0.f,Count);
                Before.Init(0.f,Count);
                LastStep=Goal-1;
            }
            for (const FVigilEvent& E : Frame.Events)
            {
                if (E.Type==TEXT("spawn") && E.Kind==TEXT("porphyry_empress"))
                {
                    const FVigilBody* Body=Frame.Find(E.By);
                    if (Body && Body->Variant) continue;
                }
                if (E.Type==TEXT("impact") || E.Type==TEXT("bossPhase") || E.Type==TEXT("shatter"))
                    Disturb(E.X,E.Z,FMath::Clamp(E.Radius*.5f,.57f,1.55f),.035f);
                else if (E.Type==TEXT("spawn") || E.Type==TEXT("death") || E.Type==TEXT("down"))
                    Disturb(E.X,E.Z,E.Boss ? 1.12f : .53f,E.Boss ? .041f : .019f);
                else if (E.Type==TEXT("dodge") || E.Type==TEXT("land") || E.Type==TEXT("perfectDodge"))
                    Disturb(E.X,E.Z,.41f,.022f);
            }
            if (Goal<=LastStep) return false;
            while (LastStep<Goal)
            {
                ++LastStep;
                const float Ago=(Goal-LastStep)/30.f;
                for (const FVigilBody& B : Frame.Bodies) StepBody(B,LastStep,Ago,Level);
                Propagate();
            }
            return true;
        }

        void Update(const FVigilFrame& Frame, float Level)
        {
            if (Map.IsValid() && Advance(Frame,Level)) Upload(Frame);
        }
    };
}
