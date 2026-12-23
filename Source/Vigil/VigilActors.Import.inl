#include "Animation/Skeleton.h"
#include "BoneWeights.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/SkinnedAssetCommon.h"
#include "MeshDescription.h"
#include "Misc/Crc.h"
#include "ReferenceSkeleton.h"
#include "SkeletalMeshAttributes.h"
#include "SkinnedAssetCompiler.h"
#include "StaticToSkeletalMeshConverter.h"
#include "VigilActors.Materials.inl"

namespace VigilActorArt
{
    struct FSourcePoint
    {
        FVertexID Vertex;
        FVector3f Normal;
        FVector4f Colour;
        FVector2f UV[3];
    };

    static bool ImportGeometry(FReader& R, int32 BoneCount, FMeshDescription& Desc, FSkeletalMeshAttributes& A,
        TArray<FSkeletalMaterial>& Materials, FActorMaterials& SurfaceLibrary, const FString& Id,
        bool ReuseMaterials=false)
    {
        auto UVs = A.GetVertexInstanceUVs();
        auto Normals = A.GetVertexInstanceNormals();
        auto Colours = A.GetVertexInstanceColors();
        auto Positions = A.GetVertexPositions();
        auto Skin = A.GetVertexSkinWeights();
        auto Slots = A.GetPolygonGroupMaterialSlotNames();
        const int32 UVCount = Id==TEXT("gilt_hound") || Id==TEXT("cinder_archer") || Id==TEXT("bronze_sentinel") ? 3 : 1;
        UVs.SetNumChannels(UVCount);
        const int32 Sections = R.Count(256);
        if (Sections==0 || (ReuseMaterials && Sections!=Materials.Num())) return false;
        Desc.ReserveNewPolygonGroups(Sections);
        Desc.SuspendVertexInstanceIndexing();
        Desc.SuspendPolygonGroupIndexing();
        Desc.SuspendPolygonIndexing();
        Desc.SuspendUVIndexing();
        TArray<FSourcePoint> Points;
        for (int32 Section = 0; Section < Sections; ++Section)
        {
            const FSurface Surface(R);
            const int32 NumPoints = R.Count(1000000);
            const int32 NumTris = R.Count(2000000);
            if (!R.Valid || NumPoints<3 || NumTris<1 || NumPoints*96+NumTris*12>R.Remaining()) return false;
            const FName Slot(*FString::Printf(TEXT("%s_%03d"),*Surface.Name,Section));
            if (ReuseMaterials)
            {
                if (Materials[Section].MaterialSlotName!=Slot) return false;
            }
            else
            {
                UMaterialInstanceConstant* Material = SurfaceLibrary.Instance(Id, Section, Surface);
                if (!SurfaceLibrary.bOk) return false;
                Materials.Emplace(Material,Slot,Slot);
            }
            const FPolygonGroupID Group = Desc.CreatePolygonGroup();
            Slots.Set(Group,Slot);
            Desc.ReserveNewVertices(NumPoints);
            Desc.ReserveNewVertexInstances(NumTris*3);
            Desc.ReserveNewTriangles(NumTris);
            Desc.ReserveNewEdges(NumTris*2);

            Points.Reset(NumPoints);
            for (int32 Vertex = 0; Vertex < NumPoints; ++Vertex)
            {
                FSourcePoint& P = Points.AddDefaulted_GetRef();
                P.Vertex = Desc.CreateVertex();
                Positions.Set(P.Vertex,R.V3());
                P.Normal = R.V3();
                P.Colour = R.V4();
                for (FVector2f& Pair : P.UV) Pair = R.V2();
                FBoneIndexType Joints[4];
                for (FBoneIndexType& Joint : Joints) Joint = static_cast<FBoneIndexType>(R.Count(BoneCount-1));
                float Weights[4];
                for (float& Weight : Weights) Weight = R.Float();
                if (!R.Valid || Weights[0]<=0) return false;
                int32 Count = 4;
                while (Count>1 && Weights[Count-1]==0.f) --Count;
                Skin.Set(P.Vertex,UE::AnimationCore::FBoneWeights::Create(Joints, Weights, Count));
            }
            for (int32 Face = 0; Face < NumTris; ++Face)
            {
                FVertexInstanceID Corners[3];
                for (FVertexInstanceID& Corner : Corners)
                {
                    const int32 Index = R.Count(NumPoints-1);
                    if (!R.Valid) return false;
                    const FSourcePoint& P = Points[Index];
                    Corner = Desc.CreateVertexInstance(P.Vertex);
                    Normals.Set(Corner,P.Normal);
                    Colours.Set(Corner,P.Colour);
                    for (int32 Channel=0; Channel<UVCount; ++Channel)
                        UVs.Set(Corner,Channel,P.UV[Channel]);
                }
                // The Z,-X,Y basis already reflects glTF's front faces to UE winding.
                Desc.CreateTriangle(Group,Corners);
            }
        }
        Desc.ResumeUVIndexing();
        Desc.ResumePolygonIndexing();
        Desc.ResumePolygonGroupIndexing();
        Desc.ResumeVertexInstanceIndexing();
        return R.Valid;
    }

    static bool AddSockets(FReader& R, USkeletalMesh* Mesh, int32 NumBones)
    {
        if (R.String()!=TEXT("VGM4")) return false;
        R.String(); R.Float(); R.Float();
        if (R.Int()!=NumBones) return false;
        const int32 NumOverrides = R.Count(NumBones);
        for (int32 I=0; I<NumOverrides; ++I)
        {
            R.Int(); R.Transform();
        }
        const int32 NumSockets = R.Count(128);
        for (int32 I=0; I<NumSockets; ++I)
        {
            USkeletalMeshSocket* Socket = NewObject<USkeletalMeshSocket>(Mesh);
            Socket->SocketName = FName(*(TEXT("Vigil_") + R.String()));
            const int32 Joint = R.Count(NumBones-1);
            Socket->BoneName = Mesh->GetRefSkeleton().GetBoneName(Joint);
            Socket->RelativeLocation = FVector(R.V3());
            Mesh->GetMeshOnlySocketList().Add(Socket);
        }
        return R.Valid;
    }

    static bool ImportActor(const FString& Id, FActorMaterials& Library)
    {
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes,*(StageDir()/(Id+TEXT(".vga"))))) return false;
        FReader R(Bytes);
        if (R.String()!=TEXT("VGA4") || R.String()!=Id) return false;
        const int32 NumBones = R.Count(1024);
        if (NumBones == 0) return false;
        FMeshDescription Desc;
        FSkeletalMeshAttributes A(Desc);
        A.Register();
        A.ReserveNewBones(NumBones);
        USkeleton* Skeleton = NewAsset<USkeleton>(TEXT("Rigs"),TEXT("Rig_")+Id);
        {
            FReferenceSkeletonModifier Modify(Skeleton);
            for (int32 Index=0; Index<NumBones; ++Index)
            {
                const FString Label = R.String();
                const FName BoneName(*Label);
                const int32 Parent = R.Int();
                const FTransform Pose = R.Transform();
                if (!R.Valid || BoneName.IsNone() || (Index==0 ? Parent!=-1 : Parent<0 || Parent>=Index)) return false;
                Modify.Add(FMeshBoneInfo(BoneName,Label,Parent),Pose);
                const FBoneID Bone = A.CreateBone();
                A.GetBoneNames().Set(Bone,BoneName);
                A.GetBoneParentIndices().Set(Bone,Parent);
                A.GetBonePoses().Set(Bone,Pose);
            }
        }

        // Every level retains the complete reference skeleton and material map.
        // Copy just the bone attributes, before the first vertex is allocated.
        const FMeshDescription Bones(Desc);
        TArray<FSkeletalMaterial> Materials;
        if (!ImportGeometry(R,NumBones,Desc,A,Materials,Library,Id)) return false;
        const int32 MotionAt = R.Pos;
        TArray<const FMeshDescription*> Sources = {&Desc};
        TArray<TUniquePtr<FMeshDescription>> Reduced;
        const FString DetailsFile=StageDir()/(Id+TEXT(".vld"));
        if (FPaths::FileExists(DetailsFile))
        {
            TArray<uint8> Levels;
            if (!FFileHelper::LoadFileToArray(Levels,*DetailsFile)) return false;
            FReader Other(Levels);
            // A partial re-export or a stale file must never pair a different
            // body, skin or material order with a freshly exported motion bank.
            if (Other.String()!=TEXT("VGL1") || Other.String()!=Id || Other.Int()!=MotionAt ||
                uint32(Other.Int())!=FCrc::MemCrc32(Bytes.GetData(),MotionAt)) return false;
            const int32 Count=Other.Count(2);
            for (int32 Level=0; Level<Count; ++Level)
            {
                auto& Geometry=Reduced.Add_GetRef(MakeUnique<FMeshDescription>(Bones));
                FSkeletalMeshAttributes Attributes(*Geometry);
                if (!ImportGeometry(Other,NumBones,*Geometry,Attributes,Materials,Library,Id,true)) return false;
                if (Geometry->Triangles().Num()>=Sources.Last()->Triangles().Num()) return false;
                Sources.Add(Geometry.Get());
            }
            if (!Other.Valid || Other.Remaining()!=0) return false;
        }
        USkeletalMesh* Mesh = NewAsset<USkeletalMesh>(TEXT("Meshes"),TEXT("SK_")+Id);
        {
            FStaticToSkeletalMeshConverter::FInitializationParams Params;
            Params.Materials = Materials;
            Params.bRecomputeNormals = false;
            Params.bRecomputeTangents = true;
            FScopedSkeletalMeshPostEditChange Hold(Mesh,false,false);
            if (!FStaticToSkeletalMeshConverter::InitializeSkeletalMeshFromMeshDescriptions(
                    Mesh,Sources,Skeleton->GetReferenceSkeleton(),Params)) return false;
            if (Mesh->GetLODNum()!=Sources.Num()) return false;
            for (int32 Level=1; Level<Sources.Num(); ++Level)
                Mesh->GetLODInfo(Level)->ScreenSize.Default=Level==1 && Sources.Num()==3 ? .38f : .18f;
        }
        Mesh->SetSkeleton(Skeleton);
        if (!AddSockets(R,Mesh,NumBones)) return false;
        // The drilling arm binds straight ahead. Its sweep reaches 209 cm to
        // either side and the overhead windup can pass 350 cm above the floor.
        // The Sounder's oars bind across the hull and turn into the fore arc.
        const FVector Margin=Id==TEXT("chain_warden") ? FVector(1400,1400,400) :
            Id==TEXT("practice_post") ? FVector(120,205,100) :
            Id==TEXT("horologist") ? FVector(265,265,125) :
            Id==TEXT("keeper") ? FVector(205,310,110) :
            Id==TEXT("martim_mattock") ? FVector(170,155,125) : FVector(120,120,100);
        const FVector Positive=Id==TEXT("practice_post") ? FVector(120,205,215) :
            Id==TEXT("keeper") ? FVector(315,310,320) :
            Id==TEXT("sounder") ? FVector(205,120,145) : Margin;
        Mesh->SetPositiveBoundsExtension(Positive);
        Mesh->SetNegativeBoundsExtension(Margin);
        Mesh->Build();
        FSkinnedAssetCompilingManager::Get().FinishCompilation({Mesh});
        if (Mesh->GetRefSkeleton().GetNum()!=NumBones || Mesh->GetNumImportedVertices()<3 || Mesh->GetLODNum()!=Sources.Num())
            return false;
        Skeleton->SetPreviewMesh(Mesh);
        UVigilActorData* Data = NewAsset<UVigilActorData>(TEXT("Data"),TEXT("DA_")+Id);
        Data->Mesh = Mesh;
        Data->Motion.Append(Bytes.GetData()+MotionAt,Bytes.Num()-MotionAt);
        if (!CheckActor(Id,Data)) return false;
        if (!SaveAsset(Skeleton) || !SaveAsset(Mesh) || !SaveAsset(Data)) return false;
        UE_LOG(LogTemp,Display,TEXT("Vigil actor imported %s | %d bones | %d source triangles | %d materials | %d motion bytes"),
            *Id,NumBones,Desc.Triangles().Num(),Materials.Num(),Data->Motion.Num());
        return true;
    }

    static int32 RunImport(const FString& Params)
    {
        TArray<FString> Ids;
        FString Requested;
        const bool CheckOnly = FParse::Param(*Params,TEXT("CheckOnly"));
        if (FParse::Value(*Params,TEXT("Actors="),Requested,false))
        {
            Requested.ParseIntoArray(Ids,TEXT(","),true);
        }
        else if (CheckOnly)
        {
            IFileManager::Get().FindFiles(Ids,*(FPaths::ProjectContentDir()/TEXT("Actors/Data/DA_*.uasset")),true,false);
            for (FString& Id : Ids) Id = FPaths::GetBaseFilename(Id).RightChop(3);
        }
        else
        {
            IFileManager::Get().FindFiles(Ids,*(StageDir()/TEXT("*.vga")),true,false);
            for (FString& Id : Ids) Id = FPaths::GetBaseFilename(Id);
        }
        if (Ids.IsEmpty())
        {
            UE_LOG(LogTemp,Error,TEXT("No prepared actor data found under %s. Run Tools/Actors/prepare.mjs first."), *StageDir());
            return 1;
        }
        Ids.Sort();
        FActorMaterials Library;
        for (const FString& Id : Ids)
        {
            if (Id.IsEmpty() || Id != FPaths::MakeValidFileName(Id) || Id.Contains(TEXT("."))) return 1;
            if (CheckOnly)
            {
                const FString Path=FRig::AssetPath(FName(*Id));
                if (!CheckActor(Id,LoadObject<UVigilActorData>(nullptr,*Path))) return 1;
            }
            else if (!ImportActor(Id,Library))
            {
                UE_LOG(LogTemp, Error, TEXT("Vigil actor import failed for %s"),*Id);
                return 1;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("Vigil actor %s complete: %d actors, %d shared textures"),
            CheckOnly?TEXT("check"):TEXT("import"),Ids.Num(),Library.Textures.Num());
        return 0;
    }
}
