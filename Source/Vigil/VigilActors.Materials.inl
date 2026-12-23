// Included only in editor targets. PBR maps and hand-painted vertex colours
// stay as native, editable Unreal assets after the commandlet finishes.
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionDistance.h"
#include "Materials/MaterialExpressionFresnel.h"
#include "Materials/MaterialExpressionLocalPosition.h"
#include "Materials/MaterialExpressionPixelNormalWS.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionScreenPosition.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionTransform.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"

namespace VigilActorArt
{
    static FString StageDir()
    {
        return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Tools/Actors/Import"));
    }

    static FString PackageName(const FString& Folder, const FString& Name)
    {
        return TEXT("/Game/Actors/") + Folder + TEXT("/") + Name;
    }

    template<class T>
    static T* NewAsset(const FString& Folder, const FString& Name)
    {
        UPackage* Package = CreatePackage(*PackageName(Folder, Name));
        Package->MarkAsFullyLoaded();
        return NewObject<T>(Package, FName(*Name), RF_Public | RF_Standalone | RF_Transactional);
    }

    static bool SaveAsset(UObject* Asset)
    {
        UPackage* Package = Asset->GetOutermost();
        const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(File), true);
        FAssetRegistryModule::AssetCreated(Asset);
        Asset->MarkPackageDirty();
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        Args.SaveFlags = SAVE_NoError;
        if (!UPackage::SavePackage(Package, Asset, *File, Args))
        {
            UE_LOG(LogTemp, Error, TEXT("Vigil actors could not write %s"), *File);
            return false;
        }
        return true;
    }

    struct FSurface
    {
        FString Name;
        int32 Flags = 0;
        FString Base, ORM, Normal, Glow, Occlusion;
        FLinearColor Albedo, Emissive;
        float Metal = 0, Rough = 1, AO = 0, Strength = 1;

        explicit FSurface(FReader& R)
        {
            Name = R.String(); Flags = R.Int();
            Base = R.String(); ORM = R.String(); Normal = R.String();
            Glow = R.String(); Occlusion = R.String();
            const FVector4f C = R.V4();
            const FVector3f E = R.V3();
            Albedo = FLinearColor(C.X,C.Y,C.Z,C.W);
            Emissive = FLinearColor(E.X,E.Y,E.Z,1.f);
            Metal = R.Float(); Rough = R.Float(); AO = R.Float(); Strength = R.Float();
        }
    };

    struct FPin
    {
        const TCHAR* Name;
        UMaterialExpression* Node;
        int32 Output = 0;
    };

    struct FActorMaterials
    {
        TMap<FString,UTexture2D*> Textures;
        TMap<FString,UMaterial*> Parents;
        bool bOk = true;

        UTexture2D* LoadTexture(const FString& Id)
        {
            if (UTexture2D** Cached = Textures.Find(Id)) return *Cached;
            const FString Package = PackageName(TEXT("Textures"),Id);
            if (FPackageName::DoesPackageExist(Package))
            {
                if (UTexture2D* Existing = LoadObject<UTexture2D>(nullptr, *(Package + TEXT(".") + Id)))
                {
                    Textures.Add(Id,Existing);
                    return Existing;
                }
            }

            TArray<uint8> Pixels;
            const FString File = StageDir()/(Id + TEXT(".bgra"));
            if (!FFileHelper::LoadFileToArray(Pixels,*File))
            {
                UE_LOG(LogTemp,Error,TEXT("Missing actor texture %s"),*File);
                bOk = false;
                return nullptr;
            }
            FReader R(Pixels);
            const int32 Width = R.Count(8192);
            const int32 Height = R.Count(8192);
            if (!R.Valid || Width < 1 || Height < 1 || R.Remaining()!=Width*Height*4)
            {
                UE_LOG(LogTemp,Error,TEXT("Bad actor texture size in %s"),*File);
                bOk = false;
                return nullptr;
            }
            UTexture2D* Tex = NewAsset<UTexture2D>(TEXT("Textures"),Id);
            const bool bNormal = Id.StartsWith(TEXT("T_N_"));
            const bool bMask = Id.StartsWith(TEXT("T_M_"));
            Tex->Source.Init(Width,Height,1,1,TSF_BGRA8,Pixels.GetData()+8);
            Tex->SRGB = !bMask && !bNormal;
            Tex->CompressionSettings = bNormal ? TC_Normalmap : bMask ? TC_Masks : TC_Default;
            Tex->LODGroup = bNormal ? TEXTUREGROUP_CharacterNormalMap : TEXTUREGROUP_Character;
            Tex->PostEditChange();
            if (!SaveAsset(Tex)) bOk = false;
            Textures.Add(Id,Tex);
            return Tex;
        }

        template<class T>
        static T* Node(UMaterial* M, int32 X, int32 Y)
        {
            return CastChecked<T>(UMaterialEditingLibrary::CreateMaterialExpression(M, T::StaticClass(), X, Y));
        }

        static UMaterialExpressionCustom* Formula(UMaterial* M, const TCHAR* Label, int32 X, int32 Y,
            ECustomMaterialOutputType Type, const TCHAR* Hlsl, std::initializer_list<FPin> Pins)
        {
            auto* Expression = Node<UMaterialExpressionCustom>(M,X,Y);
            Expression->Inputs.Reset();
            Expression->Code = Hlsl;
            Expression->Description = Label;
            Expression->OutputType = Type;
            for (const FPin& Pin : Pins)
            {
                FCustomInput& In = Expression->Inputs.AddDefaulted_GetRef();
                In.InputName = FName(Pin.Name);
                In.Input.Connect(Pin.Output,Pin.Node);
            }
            Expression->RebuildOutputs();
            return Expression;
        }

        UMaterial* SurfaceParent(const bool bGlass, const bool bShards)
        {
            const FString Key = bGlass ? TEXT("M_VigilCornea") : bShards ? TEXT("M_VigilFragments") : TEXT("M_VigilActor");
            if (UMaterial** Existing = Parents.Find(Key)) return *Existing;
            UMaterial* M = NewAsset<UMaterial>(TEXT("Surfaces"),Key);
            M->SetUsageByFlag(MATUSAGE_SkeletalMesh,true);
            M->TwoSided = true;
            M->SetShadingModel(MSM_DefaultLit);
            M->BlendMode = bGlass ? BLEND_Translucent : BLEND_Masked;
            M->OpacityMaskClipValue = 0.32f;
            if (bGlass) M->TranslucencyLightingMode = TLM_SurfacePerPixelLighting;
            UMaterialEditorOnlyData* Out = M->GetEditorOnlyData();
            auto Scalar = [M](const TCHAR* Name, float Default, int32 Y, int32 Channel = -1)
            {
                auto* S = Node<UMaterialExpressionScalarParameter>(M,Channel<0?-1670:-2070,Y);
                S->ParameterName = FName(Name);
                S->DefaultValue = Default;
                S->ExpressionGUID = FGuid::NewGuid();
                S->bUseCustomPrimitiveData = Channel>=0;
                S->PrimitiveDataIndex = uint8(FMath::Max(0,Channel));
                return S;
            };
            auto Vector = [M](const TCHAR* Name,FLinearColor Value,int32 Y,int32 Channel = -1)
            {
                auto* V = Node<UMaterialExpressionVectorParameter>(M,Channel<0?-1670:-2070,Y);
                V->ParameterName = FName(Name);
                V->DefaultValue = Value;
                V->ExpressionGUID = FGuid::NewGuid();
                V->bUseCustomPrimitiveData = Channel>=0;
                V->PrimitiveDataIndex = uint8(FMath::Max(0,Channel));
                return V;
            };
            auto Map = [this,M](const TCHAR* Name,const TCHAR* Neutral,EMaterialSamplerType Type,int32 Y)
            {
                auto* T = Node<UMaterialExpressionTextureSampleParameter2D>(M,-1250,Y);
                T->ParameterName = FName(Name);
                T->ExpressionGUID = FGuid::NewGuid();
                T->Texture = LoadTexture(Neutral);
                T->SamplerType = Type;
                return T;
            };

            auto* Base = Map(TEXT("Paint"),TEXT("T_C_Neutral"),SAMPLERTYPE_Color,-970);
            auto* ORM = Map(TEXT("Surface"),TEXT("T_M_Neutral"),SAMPLERTYPE_Masks,-650);
            auto* Normal = Map(TEXT("Relief"),TEXT("T_N_Neutral"),SAMPLERTYPE_Normal,-330);
            auto* AO = Map(TEXT("Cavities"),TEXT("T_M_Neutral"),SAMPLERTYPE_Masks,-10);
            auto* Emission = Map(TEXT("Illumination"),TEXT("T_C_Neutral"),SAMPLERTYPE_Color,310);
            auto* Vertex = Node<UMaterialExpressionVertexColor>(M,-1250,670);
            auto* Tint = Vector(TEXT("Pigment"),FLinearColor::White,-950);
            auto* Alter = Vector(TEXT("Dye"),FLinearColor::White,-700);
            auto* Hot = Vector(TEXT("Ember"),FLinearColor::Black,-450);
            auto* Rough = Scalar(TEXT("Grain"),1,-160);
            auto* Metal = Scalar(TEXT("Metal"),1,0);
            auto* AOWeight = Scalar(TEXT("Occlusion"),1,160);
            auto* Norm = Scalar(TEXT("ReliefDepth"),1,320);
            auto* Ash = Scalar(TEXT("Charcoal"),0,480);
            auto* Skin = Scalar(TEXT("Skin"),0,640);
            auto* Mask = Scalar(TEXT("Cutout"),0,800);
            auto* Hair = Scalar(TEXT("Hairline"),0,960);
            auto* GearAtlas = Scalar(TEXT("Armoury"),0,1120);
            auto* Eye = Scalar(TEXT("EyeSurface"),0,1280);
            auto* Rim = Vector(TEXT("LightEdge"),FLinearColor::Black,-940,0);
            auto* Flash = Scalar(TEXT("Impact"),0,-670,4);
            auto* Wet = Scalar(TEXT("Wet"),0,-510,5);
            auto* Echo = Scalar(TEXT("Echo"),0,-350,6);
            auto* Fade = Scalar(TEXT("Fade"),0,-190,7);
            auto* Gold = Scalar(TEXT("Leaf"),0,-30,10);
            auto* Impact = Vector(TEXT("Contact"),FLinearColor::Black,510,12);
            auto* Queen = Scalar(TEXT("RoyalReflection"),0,620,17);
            // The horizontal planar capture sets the view's global clip plane
            // to the marble or water plane. The player view leaves it zero.
            // Keep the normal, tiny veins and folds of the actual posed mesh.
            auto* Mirror = Formula(M,TEXT("Gold in the floor mirror"),-1250,1540,CMOT_Float1,
                TEXT("return Seal * step(0.96,abs(ResolvedView.GlobalClippingPlane.z));"),
                {{TEXT("Seal"),Queen}});
            auto* WorldPoint = Node<UMaterialExpressionWorldPosition>(M,-2080,800);
            auto* Distance = Node<UMaterialExpressionDistance>(M,-1600,1210);
            Distance->A.Connect(0,WorldPoint);
            Distance->B.Connect(0,Impact);
            auto* Reflect = Node<UMaterialExpressionFresnel>(M,-940,730);
            Reflect->Exponent = 3.1f;
            Reflect->BaseReflectFraction = 0.015f;
            auto* Pixel = Node<UMaterialExpressionScreenPosition>(M,-1250,980);
            auto* ST = Node<UMaterialExpressionTextureCoordinate>(M,-1250,1150);
            auto* SurfaceColor = Formula(M,TEXT("Wool, skin and dark glass"),-785,-950,CMOT_Float3,
                TEXT("float index = floor(UV.x*4.0)+4.0*floor(UV.y*4.0); \n")
                TEXT("float cloth = index==8.0 ? 1.0 : 0.0; \n")
                TEXT("float3 fabric = PaintRGB * ThreadRGB * PigmentRGB; \n")
                TEXT("float3 p = fabric * DyeRGB; \n")
                TEXT("if (Atlas>0.5) { \n")
                TEXT("  float natural = dot(fabric,float3(0.2126,0.7152,0.0722)); \n")
                TEXT("  p = lerp(fabric, natural*DyeRGB, cloth*step(0.0001,abs(DyeRGB.r-DyeRGB.b))); } \n")
                TEXT("p *= 1.0 - 0.19*Soaked; \n")
                TEXT("p = lerp(p, float3(0.88,0.46,0.08), Foil*0.45); \n")
                TEXT("float brightness = dot(p,float3(0.2126,0.7152,0.0722)); \n")
                TEXT("p = lerp(p,float3(1.0,0.58,0.095)*saturate(0.28+1.75*brightness),Gilt); \n")
                TEXT("return lerp(p, float3(0.012,0.024,0.043)+p*0.08, Mirrored);"),
                {{TEXT("PaintRGB"),Base},{TEXT("ThreadRGB"),Vertex},{TEXT("PigmentRGB"),Tint},{TEXT("DyeRGB"),Alter},
                {TEXT("Soaked"),Wet},{TEXT("Foil"),Gold},{TEXT("Mirrored"),Echo},{TEXT("UV"),ST},{TEXT("Atlas"),GearAtlas},
                {TEXT("Gilt"),Mirror}});
            Out->BaseColor.Connect(0,SurfaceColor);
            Out->Metallic.Connect(0,Formula(M,TEXT("Metal"),-720,-665,CMOT_Float1,
                TEXT("return lerp(lerp(SpecValue*Strength,0.85,Foil*0.55),0.72,max(Mirrored,Gilt));"),
                {{TEXT("SpecValue"),ORM,3},{TEXT("Strength"),Metal},{TEXT("Mirrored"),Echo},{TEXT("Foil"),Gold},{TEXT("Gilt"),Mirror}}));
            Out->Roughness.Connect(0,Formula(M,TEXT("Polish"),-720,-455,CMOT_Float1,
                TEXT("return lerp(clamp(Micro*Amount*(1.0-0.5*Soaked),0.065,1.0),0.105,Mirrored);"),
                {{TEXT("Micro"),ORM,2},{TEXT("Amount"),Rough},{TEXT("Soaked"),Wet},{TEXT("Mirrored"),Echo}}));
            Out->Normal.Connect(0,Formula(M,TEXT("Tangent relief"),-720,-255,CMOT_Float3,
                TEXT("return normalize(float3(Nrm.xy*Strength,max(Nrm.z,0.02)));"),
                {{TEXT("Nrm"),Normal},{TEXT("Strength"),Norm}}));
            Out->AmbientOcclusion.Connect(0,Formula(M,TEXT("Cavity occlusion"),-720,-65,CMOT_Float1,
                TEXT("return lerp(1.0,Occluded,Amount);"),{{TEXT("Occluded"),AO,1},{TEXT("Amount"),AOWeight}}));
            auto* Light = Formula(M,TEXT("Hit flash, fire and glass"),-690,135,CMOT_Float3,
                TEXT("float3 c = EmberRGB * MapRGB + Edge * EdgeRGB; \n")
                TEXT("float contactFalloff = 0.03+0.97*exp2(-0.00085*RangeCm*RangeCm); \n")
                TEXT("c += (0.052+Diffuse*1.48)*float3(1.0,0.72,0.48)*Glint*contactFalloff; \n")
                TEXT("c += Diffuse*SkinWeight*float3(0.053,0.028,0.020)*(0.4+Edge); \n")
                TEXT("c += Diffuse*Ocular*float3(0.125,0.116,0.105); \n")
                TEXT("c += Char*Diffuse*float3(2.4,0.83,0.27)*smoothstep(0.19,0.62,Diffuse.r-Diffuse.b); \n")
                TEXT("c += Gilt*Diffuse*(0.92+1.95*Edge); \n")
                TEXT("return c + Mirrored*Edge*float3(0.18,0.52,0.74);"),
                {{TEXT("EmberRGB"),Hot},{TEXT("MapRGB"),Emission},{TEXT("Edge"),Reflect},{TEXT("EdgeRGB"),Rim},
                 {TEXT("Glint"),Flash},{TEXT("RangeCm"),Distance},{TEXT("Diffuse"),SurfaceColor},{TEXT("SkinWeight"),Skin},
                 {TEXT("Char"),Ash},{TEXT("Mirrored"),Echo},{TEXT("Ocular"),Eye},{TEXT("Gilt"),Mirror}});
            Out->EmissiveColor.Connect(0,Light);
            if (bGlass)
            {
                // A very small reflection of the portrait key follows the
                // optical surface as the eyeball turns. Keep the painted iris
                // beneath this clear layer so the highlight cannot smear it.
                auto* ViewDir = Node<UMaterialExpressionCameraVectorWS>(M,-1050,1220);
                auto* NormWS = Node<UMaterialExpressionPixelNormalWS>(M,-1050,1370);
                auto* Film = Scalar(TEXT("TearFilm"),0,1460);
                Out->EmissiveColor.Connect(0,Formula(M,TEXT("Corneal catchlight"),-300,235,CMOT_Float3,
                    TEXT("float3 up=float3(0.0,0.0,1.0); \n")
                    TEXT("float3 key=normalize(EyeVector+up*0.23+cross(up,EyeVector)*0.16); \n")
                    TEXT("float pin=pow(saturate(dot(Front,key)),298.0); \n")
                    TEXT("return BaseLight+Sheen*pin*float3(9.2,8.35,7.2);"),
                    {{TEXT("BaseLight"),Light},{TEXT("EyeVector"),ViewDir},{TEXT("Front"),NormWS},{TEXT("Sheen"),Film}}));
                Out->Opacity.Connect(0,Formula(M,TEXT("Corneal film"),-680,515,CMOT_Float1,
                    TEXT("return saturate((Strength+Edge*0.3)*(1.0-Dissolve));"),
                    {{TEXT("Strength"),Tint,4},{TEXT("Edge"),Reflect},{TEXT("Dissolve"),Fade}}));
            }
            else
            {
                Out->OpacityMask.Connect(0,Formula(M,TEXT("Hair ends and occlusion"),-690,520,CMOT_Float1,
                    TEXT("float grain = frac(52.982 * frac(dot(floor(Pixels.xy),float2(0.06711056,0.00583715)))); \n")
                    TEXT("float hair = HairCut<=0.0 ? 1.0 : HairCut>1.0 ? 0.0 : step(HairCut,Coord.y); \n")
                    TEXT("return hair * lerp(1.0,AlphaMap,ClipMask) * step(Dissolve*(1.0-Gilt),grain);"),
                    {{TEXT("Pixels"),Pixel,1},{TEXT("AlphaMap"),Base,4},{TEXT("Dissolve"),Fade},
                     {TEXT("ClipMask"),Mask},{TEXT("Coord"),ST},{TEXT("HairCut"),Hair},{TEXT("Gilt"),Mirror}}));
            }
            if (bShards)
            {
                auto* XY = Node<UMaterialExpressionTextureCoordinate>(M,-1250,1400); XY->CoordinateIndex = 1;
                auto* ZR = Node<UMaterialExpressionTextureCoordinate>(M,-1250,1575); ZR->CoordinateIndex = 2;
                auto* Scatter = Scalar(TEXT("Scatter"),0,130,8);
                auto* Stream = Scalar(TEXT("Stream"),0,290,9);
                auto* Collapse = Scalar(TEXT("Collapse"),0,425,11);
                auto* Breakup = Scalar(TEXT("Breakup"),0,660,16);
                auto* Sentinel = Scalar(TEXT("Sentinel"),0,905);
                auto* Current = Node<UMaterialExpressionLocalPosition>(M,-1740,1540);
                Current->IncludedOffsets=EPositionIncludedOffsets::ExcludeOffsets;
                Current->LocalOrigin=ELocalPositionOrigin::Primitive;
                auto* Seconds = Node<UMaterialExpressionTime>(M,-1510,1760);
                auto* Offset = Formula(M,TEXT("Separate tesserae from the body"),-900,1310,CMOT_Float3,
                    TEXT("if (Bronze>0.5) return float3(0,0,0); \n")
                    TEXT("if (Ember>0.5) { \n")
                    TEXT("  float loose=smoothstep(0.03,0.98,Amount*1.66-FSeed.y*0.45+Centre.y*0.1-0.195); \n")
                    TEXT("  float phi=FSeed.y*57.0+Amount*5.0; float r=FSeed.y*0.65+0.26; \n")
                    TEXT("  float3 chunk=100.0*float3(sin(phi)*r,-cos(phi)*r,FSeed.y*0.17-0.18); \n")
                    TEXT("  float3 rest=100.0*float3(FSeed.x,-Centre.x,Centre.y); \n")
                    TEXT("  return loose*(chunk+(LocalCm-rest)*0.084-LocalCm); } \n")
                    TEXT("float angle = FSeed.y*119.5+Amount*3.4; \n")
                    TEXT("float speed = FSeed.y*0.8+0.25; \n")
                    TEXT("float3 delta = float3(sin(angle)*speed,-cos(angle)*speed,sin(FSeed.y*43.0)*0.43+0.36); \n")
                    TEXT("float3 current = float3(-1.8*FSeed.y-FSeed.x,Centre.x-0.18*sin(angle),FSeed.y*0.16); \n")
                    TEXT("float3 shift = Amount * lerp(delta,current,Draft); \n")
                    TEXT("shift.z-=Sink*Sink*(shift.z+Centre.y-0.41); return 100.0 * shift;"),
                    {{TEXT("Centre"),XY},{TEXT("FSeed"),ZR},{TEXT("Amount"),Scatter},{TEXT("Draft"),Stream},
                     {TEXT("LocalCm"),Current},{TEXT("Ember"),Ash},{TEXT("Bronze"),Sentinel},{TEXT("Sink"),Collapse}});
                auto* Rotate = Node<UMaterialExpressionTransform>(M,-510,1330);
                Rotate->TransformSourceType = TRANSFORMSOURCE_Local;
                Rotate->TransformType = TRANSFORM_World;
                Rotate->Input.Connect(0,Offset);
                Out->WorldPositionOffset.Connect(0,Rotate);
                auto* Threshold=Formula(M,TEXT("Break along the original joints"),-640,1790,CMOT_Float1,
                    TEXT("float shield=Centre.y*0.32+sin(Centre.x*47.0)*cos(Centre.y*71.0)*0.037+0.087; \n")
                    TEXT("float coal=Seed.y*0.28+Centre.y*0.33+0.067; \n")
                    TEXT("return clamp(lerp(lerp(Seed.y*0.93+0.04,coal,Ember),shield,Bronze),0.014,0.985)-Fall;"),
                    {{TEXT("Centre"),XY},{TEXT("Seed"),ZR},{TEXT("Fall"),Breakup},{TEXT("Ember"),Ash},{TEXT("Bronze"),Sentinel}});
                Out->OpacityMask.Connect(0,Formula(M,TEXT("Per-tile collapse and camera clearance"),-280,1280,CMOT_Float1,
                    TEXT("float grain=frac(52.982*frac(dot(floor(Pixels.xy),float2(0.06711056,0.00583715)))); \n")
                    TEXT("return step(0.0,Threshold)*step(Hide,grain);"),
                    {{TEXT("Pixels"),Pixel,1},{TEXT("Threshold"),Threshold},{TEXT("Hide"),Fade}}));
                Out->EmissiveColor.Connect(0,Formula(M,TEXT("Hollow bronze, coals and gold leaf"),-270,970,CMOT_Float3,
                    TEXT("float3 fringe=(1.0-smoothstep(0.0,0.045,Threshold))*smoothstep(0.0,0.04,Fall)*float3(2.3,0.65,0.079); \n")
                    TEXT("float pulse=0.8+sin(Seconds*2.6)*0.13; \n")
                    TEXT("float3 gold=max(Seed.y,0.0)*pulse*float3(1.6,0.62,0.074)+max(-Seed.y,0.0)*Guard*float3(4.1,2.54,0.73); \n")
                    TEXT("float fire=pow(saturate(0.5+0.5*sin(Seed.y*1083.0+Seconds*3.1)),54.0)*Seed.y; \n")
                    TEXT("float3 mosaic=fire*pow(saturate(1.0-Rim),6.0)*float3(1.7,1.04,0.37); \n")
                    TEXT("return SourceLight+fringe+lerp(mosaic*(1.0-Ember),gold,Bronze);"),
                    {{TEXT("SourceLight"),Light},{TEXT("Rim"),Reflect},{TEXT("Threshold"),Threshold},
                     {TEXT("Fall"),Breakup},{TEXT("Ember"),Ash},{TEXT("Bronze"),Sentinel},{TEXT("Seconds"),Seconds},
                     {TEXT("Seed"),ZR},{TEXT("Guard"),Scatter}}));
            }
            M->PostEditChange();
            if (!SaveAsset(M)) bOk = false;
            Parents.Add(Key,M);
            return M;
        }

        UMaterialInstanceConstant* Instance(const FString& ActorId, int32 Index, const FSurface& S)
        {
            const bool bFragment = ActorId==TEXT("gilt_hound") || ActorId==TEXT("cinder_archer") || ActorId==TEXT("bronze_sentinel");
            UMaterial* Parent = SurfaceParent((S.Flags & 4)!=0,bFragment);
            const FString Key = FString::Printf(TEXT("MI_%s_%02d"),*ActorId,Index);
            auto* Inst = NewAsset<UMaterialInstanceConstant>(TEXT("Surfaces"),Key);
            Inst->SetParentEditorOnly(Parent,false);
            auto Texture = [this,Inst](const TCHAR* Name,const FString& Source)
            {
                if (!Source.IsEmpty()) Inst->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(FName(Name)),LoadTexture(Source));
            };
            auto Value = [Inst](const TCHAR* Name,float V)
            {
                Inst->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(FName(Name)),V);
            };
            Texture(TEXT("Paint"),S.Base);
            Texture(TEXT("Surface"),S.ORM);
            Texture(TEXT("Relief"),S.Normal);
            Texture(TEXT("Illumination"),S.Glow);
            Texture(TEXT("Cavities"),S.Occlusion);
            Inst->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(FName(TEXT("Pigment"))),S.Albedo);
            Inst->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(FName(TEXT("Ember"))),S.Emissive);
            Value(TEXT("Grain"),S.Rough);
            Value(TEXT("Metal"),S.Metal);
            Value(TEXT("Occlusion"),S.AO);
            Value(TEXT("ReliefDepth"),S.Strength);
            Value(TEXT("Cutout"),(S.Flags&2)?1.f:0.f);
            Value(TEXT("Charcoal"),ActorId==TEXT("cinder_archer")?1.f:0.f);
            if (bFragment) Value(TEXT("Sentinel"),ActorId==TEXT("bronze_sentinel")?1.f:0.f);
            Value(TEXT("Skin"),(S.Name.EndsWith(TEXT("Skin")) || S.Name.EndsWith(TEXT("Hands")))?1.f:0.f);
            const bool Eye=S.Name.EndsWith(TEXT("Sclera")) || S.Name.EndsWith(TEXT("Iris")) || S.Name==TEXT("Chestnut");
            Value(TEXT("EyeSurface"),Eye?1.f:0.f);
            if (S.Flags & 4) Value(TEXT("TearFilm"),S.Name.EndsWith(TEXT("Cornea"))?1.f:0.f);
            Value(TEXT("Armoury"),S.Name==TEXT("Vigil Garment")?1.f:0.f);
            Inst->PostEditChange();
            if (!SaveAsset(Inst)) bOk = false;
            return Inst;
        }
    };
}
