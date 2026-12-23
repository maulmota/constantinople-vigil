namespace VigilActorArt
{
    struct FLook
    {
        FVector BodyScale=FVector::OneVector, FaceScale=FVector::OneVector;
        TMap<FName,FString> Values;
        int32 Gear=-1;

        static FVector Figure(const FString& Build)
        {
            return Build==TEXT("Lean") ? FVector(.935,.885,1) :
                Build==TEXT("Tall") ? FVector(1,.974,1.065) : FVector::OneVector;
        }
        static FLinearColor Skin(const FString& Name)
        {
            if (Name==TEXT("Umber")) return {.42f,.38f,.36f};
            if (Name==TEXT("Ivory")) return {1.31f,1.46f,1.57f};
            if (Name==TEXT("Bronze")) return {.82f,.69f,.59f};
            return FLinearColor::White;
        }
        static FLinearColor Hair(const FString& Name)
        {
            if (Name==TEXT("Black")) return {.24f,.21f,.21f};
            if (Name==TEXT("Auburn")) return {2.13f,.87f,.51f};
            if (Name==TEXT("Red headcloth")) return {.92f,.23f,.14f};
            if (Name==TEXT("Silver braid")) return {1.24f,1.32f,1.39f};
            return FLinearColor::White;
        }
        static FLinearColor Dye(const FString& Name)
        {
            if (Name==TEXT("Ochre")) return {1.34f,2.65f,.65f};
            if (Name==TEXT("Pine")) return {.19f,1.53f,1.13f};
            if (Name==TEXT("Indigo")) return {.25f,.89f,3.05f};
            if (Name==TEXT("Tyrian")) return {.83f,.46f,1.54f};
            if (Name==TEXT("Peacock")) return {.16f,1.85f,2.74f};
            return FLinearColor::White;
        }
        // Use the inventory's swatches on replacement garments. The shader
        // preserves the cloth weave and folds, so a blue coat can take madder
        // without multiplying out the red channel. Leave the default art intact.
        static FLinearColor Cloth(const FString& Name,const FString& Original)
        {
            if (Name==Original) return FLinearColor::White;
            const FColor C=Name==TEXT("Ochre")?FColor(209,153,55):
                Name==TEXT("Pine")?FColor(73,125,97):
                Name==TEXT("Indigo")?FColor(64,87,150):
                Name==TEXT("Tyrian")?FColor(163,50,99):
                Name==TEXT("Peacock")?FColor(43,137,150):FColor(159,65,56);
            const FLinearColor L=FLinearColor::FromSRGBColor(C);
            const float Value=.2126f*L.R+.7152f*L.G+.0722f*L.B;
            const float Strength=(Name==TEXT("Ochre")?1.52f:1.f)/FMath::Max(.001f,Value);
            return {L.R*Strength,L.G*Strength,L.B*Strength};
        }
        static FLinearColor Relative(const FLinearColor& Target,const FLinearColor& Original)
        {
            return {FMath::Min(6.8f,Target.R/Original.R),FMath::Min(5.f,Target.G/Original.G),
                FMath::Min(5.f,Target.B/Original.B)};
        }

        void Apply(UPoseableMeshComponent* Mesh,const FRig& R,const FVigilBody& B)
        {
            if (!Vigil::Hero(R.Kind)) return;
            if (Gear==B.Gear && Values.OrderIndependentCompareEqual(B.Build.Look)) return;
            Gear=B.Gear;
            Values=B.Build.Look;
            const bool Eudokia=R.Kind==TEXT("toxotes"), Thekla=R.Kind==TEXT("kandelaptes");
            const bool Ragna=R.Kind==TEXT("varangian"), Irene=R.Kind==TEXT("melodos");
            const bool Niketas=R.Kind==TEXT("spatharios"), Yusuf=R.Kind==TEXT("alchemist");
            const FString DefaultBuild=(Eudokia || Niketas || Irene)?TEXT("Lean"):(Ragna || Yusuf)?TEXT("Tall"):TEXT("Stout");
            const FString DefaultHair=Ragna?TEXT("Auburn"):(Irene || Niketas || Eudokia)?TEXT("Black"):TEXT("Iron grey");
            const FString DefaultSkin=Ragna?TEXT("Ivory"):Irene?TEXT("Umber"):(Yusuf || Thekla)?TEXT("Bronze"):TEXT("Olive");
            const FString DefaultDye=(Eudokia || Niketas)?TEXT("Indigo"):Yusuf?TEXT("Pine"):
                Irene?TEXT("Tyrian"):Thekla?TEXT("Ochre"):TEXT("Madder");
            const auto Choice=[&](FName Key,const FString& Default) { const FString* V=Values.Find(Key); return V?*V:Default; };
            BodyScale=Figure(Choice(TEXT("build"),DefaultBuild))/Figure(DefaultBuild);
            const FString Face=Values.FindRef(TEXT("face"));
            FaceScale=Face==TEXT("Broad")?FVector(1,1.072,.995):Face==TEXT("Aquiline")?FVector(1.054,.967,1.022):FVector::OneVector;
            const FString HairName=Choice(TEXT("hair"),DefaultHair);
            const FString SkinName=Choice(TEXT("skin"),DefaultSkin);
            const FString DyeName=Choice(TEXT("dye"),DefaultDye);
            const bool OriginalHair=(Eudokia && HairName==TEXT("Red headcloth")) || (Thekla && HairName==TEXT("Silver braid")) ||
                (Yusuf && HairName==TEXT("Shaved"));
            const FLinearColor Strands=OriginalHair?FLinearColor::White:Relative(Hair(HairName),Hair(DefaultHair));
            FLinearColor Fabric=Relative(Dye(DyeName),Dye(DefaultDye));
            if (Thekla)
            {
                if (DyeName==TEXT("Ochre")) Fabric={2.44f,1.26f,.41f};
                else if (DyeName==TEXT("Madder")) Fabric={2.1f,.4f,.33f};
                else if (DyeName==TEXT("Indigo")) Fabric={.36f,.57f,1.95f};
                else if (DyeName==TEXT("Tyrian")) Fabric={1.35f,.41f,1.1f};
                else if (DyeName==TEXT("Peacock")) Fabric={.29f,1.07f,1.74f};
                else Fabric={.52f,1.18f,.84f};
            }
            if (Eudokia)
            {
                if (DyeName==TEXT("Ochre")) Fabric={6.8f,2.6f,.36f};
                else if (DyeName==TEXT("Madder")) Fabric={4.9f,.7f,.35f};
                else if (DyeName==TEXT("Tyrian")) Fabric={2.3f,.62f,1.08f};
                else if (DyeName==TEXT("Peacock")) Fabric={.42f,1.96f,1.46f};
                else if (DyeName==TEXT("Pine")) Fabric={.68f,1.7f,.68f};
            }

            const auto& Materials=R.Asset->Mesh->GetMaterials();
            for (int32 Index=0;Index<Materials.Num();++Index)
            {
                const FString Slot=Materials[Index].MaterialSlotName.ToString();
                const bool Buckle=Slot.StartsWith(TEXT("Vigil Buckles_"));
                const bool HairSlot=Slot.StartsWith(TEXT("Groom_")) || Slot.Contains(TEXT("Hair_")) ||
                    Slot.StartsWith(TEXT("Silver_")) || Slot.Contains(TEXT("Braid")) || Slot.Contains(TEXT("Beard_")) ||
                    Slot.Contains(TEXT("_Strands_")) || Slot.Contains(TEXT("_Undercoat_")) || Slot.Contains(TEXT("_BeardBase_"));
                const bool HairTrim=Slot.Contains(TEXT("_Hoop_")) || (Irene &&
                    (Slot.Contains(TEXT("_Gold_")) || Slot.Contains(TEXT("_Silk_")) || Slot.Contains(TEXT("_Amethyst_"))));
                const bool SkinSlot=Slot.StartsWith(TEXT("Skin_")) || Slot.StartsWith(TEXT("Hands_")) ||
                    Slot.StartsWith(TEXT("Nails_")) || Slot.Contains(TEXT("Complexion")) || Slot.Contains(TEXT("Face_")) ||
                    Slot.Contains(TEXT("_Skin_")) || Slot.Contains(TEXT("_Hands_")) || Slot.Contains(TEXT("_Nails_"));
                const bool Garment=Slot.StartsWith(TEXT("Vigil Garment_"));
                const bool Wool=Slot.StartsWith(TEXT("Homespun_")) || Slot.StartsWith(TEXT("Brocade_")) ||
                    Slot.StartsWith(TEXT("Pinafore_")) || Slot.StartsWith(TEXT("Indigo_")) ||
                    Slot.StartsWith(TEXT("Silk_")) || Garment;
                if (!(Wool || HairSlot || HairTrim || SkinSlot || Buckle)) continue;
                const FLinearColor Tint=SkinSlot?Relative(Skin(SkinName),Skin(DefaultSkin)):
                    HairSlot?Strands:Garment?Cloth(DyeName,DefaultDye):Wool?Fabric:FLinearColor::White;
                // The sculpted scalps under the kerchiefs are complete. A UV
                // cutoff alone leaves visible tips on Eudokia's wrapped braid.
                const float Cut=(HairSlot || HairTrim) && !OriginalHair && HairName==TEXT("Shaved")?
                    (Ragna||Irene||Niketas||Eudokia||Thekla?2.f:.98f):0.f;
                int32 Grade=0;
                for (int32 I=0;I<6;++I) Grade=FMath::Max(Grade,(Gear>>(I*2))&3);
                const float Gold=Buckle && Grade>=2?(Grade==3?.077f:.036f):0;
                UMaterialInstanceDynamic* M=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Index));
                if (!M && Tint==FLinearColor::White && Cut<=0 && Gold<=0) continue;
                if (!M) M=Mesh->CreateDynamicMaterialInstance(Index);
                if (!M) continue;
                M->SetVectorParameterValue(TEXT("Dye"),Tint);
                if (HairSlot || HairTrim) M->SetScalarParameterValue(TEXT("Hairline"),Cut);
                if (Buckle) M->SetVectorParameterValue(TEXT("Ember"),FLinearColor(Gold,.55f*Gold,.16f*Gold));
            }
        }
    };
}
