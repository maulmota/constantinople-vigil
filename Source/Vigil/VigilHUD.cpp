#include "VigilHUD.h"
#include "VigilMenus.h"
#include "VigilController.h"
#include "VigilProfile.h"
#include "VigilArena.h"
#include "VigilCombat.h"
#include "VigilSkills.h"
#include "VigilEffects.h"
#include "VigilEffects.Hour.h"
#include "VigilKeeper.h"
#include "VigilNave.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/SlateFontInfo.h"
#include "GlobalRenderResources.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

using namespace VigilUI;

bool UVigilViewportClient::InputChar(FViewport* InViewport,int32 InControllerId,TCHAR Character)
{
    if (UWorld* WorldContext=GetWorld())
    {
        APlayerController* Controller=WorldContext->GetFirstPlayerController();
        AVigilHUD* Display=Controller ? Cast<AVigilHUD>(Controller->GetHUD()) : nullptr;
        if (Display && Display->HandleChar(Character)) return true;
    }
    return Super::InputChar(InViewport,InControllerId,Character);
}

void UVigilViewportClient::LostFocus(FViewport* InViewport)
{
    // Cancel drags before the engine flushes held keys. A generated mouse-up
    // must never apply a slider change or transfer an item to the chest.
    UWorld* WorldContext=GetWorld();
    if (InViewport && InViewport->GetClient()==this && WorldContext &&
        WorldContext->IsGameWorld() && !WorldContext->bIsTearingDown)
    {
        for (auto It=WorldContext->GetPlayerControllerIterator();It;++It)
        {
            auto* Controller=Cast<AVigilController>(It->Get());
            if (Controller && Controller->IsLocalController()) Controller->SuspendControls();
        }
    }
    Super::LostFocus(InViewport);
}

void AVigilHUD::BeginPlay()
{
    Super::BeginPlay();
    if (AVigilController* Controller=Cast<AVigilController>(PlayerOwner.Get()))
        UI=MakeShared<FVigilMenus>(*this,*Controller);
}

void AVigilHUD::DrawHUD()
{
    if (!Canvas || !Canvas->SizeX || !Canvas->SizeY) return;
    if (const auto* FrameOwner=Cast<AVigilController>(PlayerOwner.Get()))
        if (FrameOwner->Frame().VictorySeconds>=0.f) return;
    static const bool bClean=FParse::Param(FCommandLine::Get(),TEXT("VigilClean"));
    if (bClean) return;
    if (!UI)
    {
        if (AVigilController* Controller=Cast<AVigilController>(PlayerOwner.Get()))
            UI=MakeShared<FVigilMenus>(*this,*Controller);
    }
    if (UI) UI->Draw(*Canvas);
}

void AVigilHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    UI.Reset();
    Fonts.Reset();
    Pages.Reset();
    Super::EndPlay(EndPlayReason);
}

bool AVigilHUD::HandleKey(FKey Key,EInputEvent Event) { return UI && (UI->Reviewing() || UI->Key(Key,Event)); }
bool AVigilHUD::HandleChar(TCHAR Character) { return UI && (UI->Reviewing() || UI->Character(Character)); }
void AVigilHUD::CancelMenuInput() { if (UI && !UI->Reviewing()) UI->CancelInput(); }
bool AVigilHUD::InMenu() const { return UI ? UI->IsMenu() : Page!=TEXT("fight"); }
FName AVigilHUD::PreviewHero() const { return UI ? UI->Preview() : NAME_None; }
float AVigilHUD::PreviewYaw() const { return UI ? UI->PreviewYaw() : 0.f; }
bool AVigilHUD::InspectFace() const { return UI && UI->InspectFace(); }
bool AVigilHUD::CreatingFighter() const { return UI && UI->CreatingFighter(); }

namespace
{
    struct FVigilTextRun final : public FCanvasTextStringViewItem
    {
        using FCanvasTextStringViewItem::FCanvasTextStringViewItem;
        FVector2D Extent(float DPI) const { return GetTextSize(DPI); }
    };

    FString InterfaceDir()
    {
        return FPaths::Combine(FPaths::ProjectContentDir(),TEXT("Interface"));
    }
}

FVigilMenus::FVigilMenus(AVigilHUD& InOwner,AVigilController& InController)
    : HUD(InOwner),PC(InController),Page(InOwner.Page),Profile(InController.Profile)
{
    ReadArt();
    Controls.Reserve(80);
    Numbers.Reserve(96);
    Occupied.Reserve(72);
    Since=Now=FPlatformTime::Seconds();
    if (Account().Roster.IsValidIndex(Account().Active)) Hero=Fighter().Hero;
    else Hero=TEXT("martim");

    FString ScreenId;
    if (FParse::Value(FCommandLine::Get(),TEXT("VigilPage="),ScreenId))
    {
        for (const TCHAR* Entry : {TEXT("fighters"),TEXT("narthex"),TEXT("night"),TEXT("settings"),
            TEXT("armoury"),TEXT("refit"),TEXT("talents"),TEXT("mirror"),TEXT("market"),TEXT("stash"),TEXT("coop"),TEXT("customise"),TEXT("practice")})
        {
            if (ScreenId.Equals(Entry,ESearchCase::IgnoreCase)) Page=Entry;
        }
    }
    if (Account().bLoadFailed)
    {
        StartRecovery();
        return;
    }
    BeginReview();
    if (Account().Roster.IsValidIndex(Account().Active)) Enter(Page,FString(),false);
}

const FVigilFrame& FVigilMenus::Frame() const
{
    return Review && Review->RewardFrame ? *Review->RewardFrame : PC.Frame();
}
const FVigilProfile& FVigilMenus::Account() const
{
    return Review && Review->Sandbox ? *Review->Sandbox : Profile;
}
const FVigilFighter& FVigilMenus::Fighter() const { return Account().Current(); }

void FVigilMenus::Draw(UCanvas& InCanvas)
{
    // A failed read deliberately leaves the roster unavailable. Recovery
    // draws and accepts input without ever asking for a current fighter.
    if (!Account().bLoadFailed && !Account().Roster.IsValidIndex(Account().Active)) return;
    Canvas=&InCanvas;
    const double Previous=Now;
    Now=FPlatformTime::Seconds();
    Sync();
    const FVigilFrame& Data=Frame();
    if (!Account().bLoadFailed) Observe(Data);
    const float W=float(Canvas->SizeX), H=float(Canvas->SizeY);
    const float UserScale=FMath::Clamp(Account().Settings.UIScale,.8f,1.2f);
    // Use the whole screen in combat. Centered menu art always stays on-screen.
    Scale=FMath::Min(W/1920.f,H/1080.f);
    if (!IsMenu()) Scale*=FMath::Min(UserScale,FMath::Min(W/(1570.f*Scale),H/(900.f*Scale)));
    Scale=FMath::Max(Scale,.01f);
    X0=(W-1920*Scale)*.5f;
    Y0=(H-1080*Scale)*.5f;
    Screen={-X0/Scale,-Y0/Scale,W/Scale,H/Scale};
    Magnification=IsMenu() ? (Drag.Id==TEXT("setting uiScale")?DragValue:UserScale) : 1.f;
    if (Review && Review->RewardFrame && Data.Online) Magnification=1.2f;

    if (IsMenu() && !Review) Hover();
    if (!Review && CanTurn() && !bTurning)
    {
        const float Stick=PC.GetInputAnalogKeyState(EKeys::Gamepad_RightX);
        if (FMath::Abs(Stick)>.23f)
        {
            const float Rate=FMath::Sign(Stick)*(FMath::Abs(Stick)-.23f)/.77f;
            Turn=FMath::UnwindRadians(Turn+Rate*3.f*float(FMath::Clamp(Now-Previous,0.,.1)));
            bPad=true; bMouse=false;
        }
    }
    Controls.Reset();
    if (Page==TEXT("fight")) Fight();
    else
    {
        DrawMenu();
        SaveStatus();
        if (CanTurn()) TurnHint();
        if (!Dialog.Action.IsEmpty()) { Controls.Reset(); Confirmation(); }
        if (bEditing) { Controls.Reset(); TextEntry(); }
        RequireFocus();
    }
    Status();
    if (Review) UpdateReview();
    Canvas=nullptr;
}

void FVigilMenus::ReadArt()
{
    // Use the same native Windows typefaces as the first game without copying
    // or redistributing any OS fonts. Fall back to the engine's core font.
    const TCHAR* Files[]={TEXT("segoeui.ttf"),TEXT("seguisb.ttf"),TEXT("constan.ttf"),TEXT("constani.ttf"),TEXT("cambriab.ttf")};
    static_assert(UE_ARRAY_COUNT(Files)==int32(Face::Count));
    const FString Windows=FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR"));
    for (const TCHAR* Filename : Files)
    {
        UFont* FontAsset=NewObject<UFont>(&HUD,NAME_None,RF_Transient);
        HUD.Fonts.Add(FontAsset);
        FontAsset->FontCacheType=EFontCacheType::Runtime;
        const FString Path=FPaths::Combine(Windows,TEXT("Fonts"),Filename);
        if (!Windows.IsEmpty() && IFileManager::Get().FileExists(*Path))
        {
            FontAsset->GetMutableInternalCompositeFont().DefaultTypeface.AppendFont(
                TEXT("Regular"),Path,EFontHinting::AutoLight,EFontLoadingPolicy::LazyLoad);
        }
        else FontAsset->RuntimeFontSource=ERuntimeFontSource::CoreStyleDefault;
    }
    TArray<FString> Lines;
    if (!FFileHelper::LoadFileToStringArray(Lines,*FPaths::Combine(InterfaceDir(),TEXT("Atlas.txt"))))
    {
        UE_LOG(LogTemp,Error,TEXT("Vigil HUD could not read Content/Interface/Atlas.txt. Stage Interface as UFS."));
        return;
    }
    for (const FString& Row : Lines)
    {
        TArray<FString> Fields;
        if (Row.ParseIntoArray(Fields,TEXT("|"),false)!=6) continue;
        FRegion Sprite;
        Sprite.File=Fields[1];
        Sprite.Pixels={FCString::Atof(*Fields[2]),FCString::Atof(*Fields[3]),FCString::Atof(*Fields[4]),FCString::Atof(*Fields[5])};
        if (Sprite.Pixels.W>0 && Sprite.Pixels.H>0) Atlas.Add(FName(*Fields[0]),MoveTemp(Sprite));
    }
    // Warm the common combat paths before the first real hit. Backdrops and
    // portraits specific to the narthex are only opened on first use.
    for (const TCHAR* Filename : {TEXT("Icons.png"),TEXT("Seals.png"),TEXT("Props.png"),TEXT("g_halo.png"),TEXT("g_rim.png"),
        TEXT("g_wash.png"),TEXT("f_health.png"),TEXT("f_stamina.png"),TEXT("f_fervour.png"),TEXT("f_socket.png")})
        Texture(Filename);
    UE_LOG(LogTemp,Display,TEXT("Vigil HUD loaded %d sprites and %d font faces"),Atlas.Num(),HUD.Fonts.Num());
}

UTexture2D* FVigilMenus::Texture(const FString& File)
{
    if (const auto* Loaded=HUD.Pages.Find(File)) return Loaded->Get();
    UTexture2D* ImagePage=FImageUtils::ImportFileAsTexture2D(FPaths::Combine(InterfaceDir(),File));
    HUD.Pages.Add(File,ImagePage);
    return ImagePage;
}

void FVigilMenus::Image(const FString& Id,Box R,Color Tint,Box UV)
{
    if (R.W<=0 || R.H<=0 || Tint.A<=0) return;
    const FRegion* Sprite=Atlas.Find(FName(*Id,FNAME_Find));
    if (!Sprite) { if (Review) Review->Missing.Add(Id); return; }
    UTexture2D* T=Texture(Sprite->File);
    if (!T) { if (Review) Review->Missing.Add(Sprite->File); return; }
    if (!T->GetResource()) return;
    const float IW=1.f/T->GetSizeX(), IH=1.f/T->GetSizeY();
    const Box P=Sprite->Pixels;
    // Runtime texture imports wrap at the page boundary. A magnified wash
    // sampled at U=1 would borrow opaque pixels from U=0, drawing a line
    // through the fighter. Keep both ends (including mirrored UVs) inside
    // the outer texel centres. A 1:1 or reduced image stays pixel-aligned.
    const float InsetU=R.W*Scale>FMath::Abs(UV.W)*P.W ? .5f : 0.f;
    const float InsetV=R.H*Scale>FMath::Abs(UV.H)*P.H ? .5f : 0.f;
    const float U0=FMath::Clamp(UV.X*P.W,InsetU,P.W-InsetU);
    const float U1=FMath::Clamp(UV.R()*P.W,InsetU,P.W-InsetU);
    const float V0=FMath::Clamp(UV.Y*P.H,InsetV,P.H-InsetV);
    const float V1=FMath::Clamp(UV.B()*P.H,InsetV,P.H-InsetV);
    HUD.DrawTexture(T,X0+R.X*Scale,Y0+R.Y*Scale,R.W*Scale,R.H*Scale,
        (P.X+U0)*IW,(P.Y+V0)*IH,(U1-U0)*IW,(V1-V0)*IH,Tint);
}

void FVigilMenus::Fit(const FString& Id,Box R,Color Tint,float AX,float AY)
{
    const FRegion* Sprite=Atlas.Find(FName(*Id,FNAME_Find));
    if (!Sprite) { if (Review) Review->Missing.Add(Id); return; }
    if (R.H<=0 || R.W<=0) return;
    const float K=FMath::Max(R.W/Sprite->Pixels.W,R.H/Sprite->Pixels.H);
    const float U=R.W/(K*Sprite->Pixels.W),V=R.H/(K*Sprite->Pixels.H);
    Image(Id,R,Tint,{(1-U)*AX,(1-V)*AY,U,V});
}

void FVigilMenus::Badge(const FString& Id,float X,float Y,float Radius,Color Tint)
{
    Image(Id,{X-Radius,Y-Radius,2*Radius,2*Radius},Tint);
}

void FVigilMenus::Fill(Box R,Color C)
{
    if (R.W<=0 || R.H<=0 || C.A<=0) return;
    HUD.DrawRect(C,X0+R.X*Scale,Y0+R.Y*Scale,FMath::Max(1.f,R.W*Scale),FMath::Max(1.f,R.H*Scale));
}

void FVigilMenus::Line(float X,float Y,float XX,float YY,Color C,float Thickness)
{
    if (C.A<=0) return;
    const float T=FMath::Max(1.f/Scale,Thickness);
    if (FMath::IsNearlyEqual(Y,YY)) Fill({FMath::Min(X,XX),Y-T*.5f,FMath::Abs(XX-X),T},C);
    else if (FMath::IsNearlyEqual(X,XX)) Fill({X-T*.5f,FMath::Min(Y,YY),T,FMath::Abs(YY-Y)},C);
    else
    {
        // FCanvasLineItem uses opaque blending. A rotated white tile keeps
        // fractional opacity on arcs, markers and the reticle.
        const float DX=XX-X,DY=YY-Y;
        FCanvasTileItem Stroke(FVector2D(X0+X*Scale,Y0+(Y-T*.5f)*Scale),
            FVector2D(FMath::Sqrt(DX*DX+DY*DY)*Scale,T*Scale),C);
        Stroke.Rotation.Yaw=FMath::RadiansToDegrees(FMath::Atan2(DY,DX));
        Stroke.PivotPoint=FVector2D(0,.5);
        Stroke.BlendMode=SE_BLEND_Translucent;
        Canvas->DrawItem(Stroke);
    }
}

void FVigilMenus::Border(Box R,Color C,float T)
{
    Fill({R.X,R.Y,R.W,T},C);
    Fill({R.X,R.B()-T,R.W,T},C);
    Fill({R.X,R.Y+T,T,R.H-2*T},C);
    Fill({R.R()-T,R.Y+T,T,R.H-2*T},C);
}

void FVigilMenus::Panel(Box R,const FString& Art,Color C,float Opacity,float Corner)
{
    const float S=FMath::Min(Corner,FMath::Min(R.W,R.H)*.45f);
    Fill({R.X+4,R.Y+10,R.W-8,R.H-6},Alpha(Shadow,.38f*Opacity));
    Fill(R.Pad(-5),Alpha(C,Opacity));
    const float XX[4]={R.X,R.X+S,R.R()-S,R.R()}, YY[4]={R.Y,R.Y+S,R.B()-S,R.B()};
    const float UV[4]={.003f,.25f,.75f,.997f};
    for (int32 I=0;I<3;++I)
        for (int32 J=0;J<3;++J)
            if (I!=1 || J!=1)
                Image(Art,{XX[I],YY[J],XX[I+1]-XX[I],YY[J+1]-YY[J]},Alpha(Color::White,Opacity),
                    {UV[I],UV[J],UV[I+1]-UV[I],UV[J+1]-UV[J]});
}

void FVigilMenus::Gem(float X,float Y,float Radius,Color C)
{
    if (Radius<=0 || C.A<.001f) return;
    const float K=Radius*.70710678f;
    FCanvasTileItem Item(FVector2D(X0+(X-K)*Scale,Y0+(Y-K)*Scale),FVector2D(K*2*Scale,K*2*Scale),C);
    Item.PivotPoint=FVector2D(.5,.5);
    Item.Rotation.Yaw=45;
    Item.BlendMode=SE_BLEND_Translucent;
    Canvas->DrawItem(Item);
}

void FVigilMenus::Rule(float X,float Y,float W,float A)
{
    if (W<52) { Line(X,Y,X+W,Y,Alpha(Bronze,A),1); return; }
    // Keep the engraved end pieces the same size at every rule length.
    const Color Tint=Alpha(Color::White,A);
    Image(TEXT("f_rule"),{X,Y-6,26,12},Tint,{0,0,26.f/320,1});
    Image(TEXT("f_rule"),{X+26,Y-6,W-52,12},Tint,{26.f/320,0,268.f/320,1});
    Image(TEXT("f_rule"),{X+W-26,Y-6,26,12},Tint,{294.f/320,0,26.f/320,1});
}

void FVigilMenus::Arc(float X,float Y,float Radius,float Amount,Color C,float Thickness,float Start)
{
    if (Amount<.002f || C.A<.01f) return;
    // A ring is a single mesh. Thin alpha bands soften both edges without
    // a rotated tile and a separate canvas transform for every segment.
    const float Physical=Radius*Scale;
    const float Half=FMath::Max(1.f,Thickness*Scale)*.5f;
    const float Sweep=2*UE_PI*FMath::Min(Amount,1.f);
    const int32 Count=FMath::Clamp(FMath::CeilToInt(.82f*FMath::Sqrt(Physical)*Sweep),3,112);
    const FVector2D Centre(X0+X*Scale,Y0+Y*Scale);
    const float Radii[]={Physical-Half-.48f,Physical-Half+.48f,Physical+Half-.48f,Physical+Half+.48f};
    const Color Ends[]={Alpha(C,0),C,C,Alpha(C,0)};
    FCanvasTriangleItem Ring(FVector2D::ZeroVector,FVector2D::ZeroVector,FVector2D::ZeroVector,GWhiteTexture);
    Ring.TriangleList.Reset(Count*6);
    Ring.BlendMode=SE_BLEND_Translucent;
    FVector2D Prior[4]{};
    for (int32 I=0;I<=Count;++I)
    {
        float Sine,Cosine;
        FMath::SinCos(&Sine,&Cosine,Start+Sweep*I/Count);
        FVector2D R[4];
        for (int32 J=0;J<4;++J) R[J]=Centre+FVector2D(Cosine,Sine)*Radii[J];
        if (I>0) for (int32 J=0;J<3;++J)
        {
            FCanvasUVTri& A=Ring.TriangleList.AddDefaulted_GetRef();
            A.V0_Pos=Prior[J]; A.V1_Pos=Prior[J+1]; A.V2_Pos=R[J+1];
            A.V0_UV=A.V1_UV=A.V2_UV=FVector2D::ZeroVector;
            A.V0_Color=Ends[J]; A.V1_Color=A.V2_Color=Ends[J+1];
            FCanvasUVTri& B=Ring.TriangleList.AddDefaulted_GetRef();
            B.V0_Pos=Prior[J]; B.V1_Pos=R[J+1]; B.V2_Pos=R[J];
            B.V0_UV=B.V1_UV=B.V2_UV=FVector2D::ZeroVector;
            B.V0_Color=B.V2_Color=Ends[J]; B.V1_Color=Ends[J+1];
        }
        for (int32 J=0;J<4;++J) Prior[J]=R[J];
    }
    Canvas->DrawItem(Ring);
}

void FVigilMenus::Fade(float Amount)
{
    Fill(Screen,Alpha(Shadow,Amount));
    Image(TEXT("g_rim"),Screen,Alpha(Shadow,.64f));
}

FSlateFontInfo FVigilMenus::Font(Face F,float PX,float Spacing) const
{
    // Canvas uses a runtime UFont as the provider for FSlateFontInfo.
    // A bare composite makes FCanvasSimpleTextItem silently skip the text.
    const float Factor=(PX>=60 ? 1.f : Magnification);
    const float Dots=FMath::Max(8.f,FMath::RoundToFloat(PX*Scale*Factor));
    return FSlateFontInfo(HUD.Fonts[int32(F)].Get(),Dots*.75f/Canvas->GetDPIScale());
}

float FVigilMenus::Width(const FString& Value,float Size,Face F,float Spacing) const
{
    if (Value.IsEmpty()) return 0;
    const FVigilTextRun Run(FVector2D::ZeroVector,FStringView(Value),Font(F,Size,Spacing),Paper);
    return float(Run.Extent(Canvas->GetDPIScale()).X)/Scale+Spacing*(Value.Len()-1);
}

void FVigilMenus::Label(const FString& Value,float X,float Y,float Size,Color C,Face F,Align A,float MaxW,float Spacing,bool bOutline)
{
    if (Value.IsEmpty() || C.A<=0) return;
    const float DPI=Canvas->GetDPIScale();
    FVigilTextRun Run(FVector2D::ZeroVector,FStringView(Value),Font(F,Size,Spacing),C);
    const FVector2D Extent=Run.Extent(DPI);
    const float NativeW=float(Extent.X)+Spacing*Scale*(Value.Len()-1);
    const float FitScale=MaxW>0 && NativeW>MaxW*Scale ? MaxW*Scale/NativeW : 1.f;
    const float AlignX=A==Mid?.5f:A==Right?1.f:0.f;
    const float L=X0+X*Scale-AlignX*NativeW*FitScale;
    const float T=Y0+Y*Scale-float(Extent.Y)*.5f*FitScale;
    Run.Scale=FVector2D(FitScale,FitScale);
    Run.HorizSpacingAdjust=Spacing*Scale;
    Run.Position=FVector2D(FMath::RoundToFloat(L)/DPI,FMath::RoundToFloat(T)/DPI);
    Run.EnableShadow(Alpha(Shadow,C.A),FVector2D(0,FMath::Max(1.f,1.55f*Scale)/DPI));
    Run.bOutlined=bOutline;
    Run.OutlineColor=Alpha(Shadow,C.A);
    Canvas->DrawItem(Run);
}

void FVigilMenus::Caps(const FString& Value,float X,float Y,float MaxW,Align A,Color C,float Size,float Tracking)
{
    Label(Value.ToUpper(),X,Y,Size,C,Strong,A,MaxW,Tracking);
}

void FVigilMenus::Paragraph(const FString& Value,Box R,float Size,Color C,Align A,Face F)
{
    if (Value.IsEmpty()) return;
    TArray<FString> Words;
    Value.ParseIntoArrayWS(Words);
    // Measure a magnitude and its unit as one word so narrow or enlarged
    // cards never leave a bare “m.” or “s,” on the next line.
    for (int32 I=Words.Num()-1;I>0;--I)
    {
        const FString& Unit=Words[I];
        if ((Unit.Len()==1 || (Unit.Len()==2 && !FChar::IsAlnum(Unit[1]))) &&
            (Unit[0]==TEXT('m') || Unit[0]==TEXT('s')) && Words[I-1].IsNumeric())
        {
            Words[I-1]+=TEXT(" ")+Unit;
            Words.RemoveAt(I);
        }
    }
    TArray<FString,TInlineAllocator<6>> Lines;
    FString Row;
    float Advance=0;
    const float Space=Width(TEXT(" "),Size,F);
    for (const FString& Word : Words)
    {
        const float Next=Width(Word,Size,F);
        if (Advance>0 && Advance+Space+Next>R.W)
        {
            Lines.Add(MoveTemp(Row)); Row.Reset(); Advance=0;
        }
        if (Advance>0) { Row+=TEXT(" "); Advance+=Space; }
        Row+=Word; Advance+=Next;
    }
    if (!Row.IsEmpty()) Lines.Add(MoveTemp(Row));
    const float Height=FMath::Min(Size*1.35f*Magnification,R.H/FMath::Max(1,Lines.Num()));
    const float DrawSize=FMath::Min(Size,Height/(1.17f*Magnification));
    const float X=A==Mid ? R.CX() : A==Right ? R.R() : R.X;
    for (int32 I=0; I<Lines.Num(); ++I)
        Label(Lines[I],X,R.CY()+(I-(Lines.Num()-1)*.5f)*Height,DrawSize,C,F,A,R.W);
}

void FVigilMenus::Keycap(FString Key,Box R,Color C)
{
    Fill(R,Ink(0x100C09,.81f));
    Border(R,Alpha(Bronze,.72f),1);
    Label(Key,R.CX(),R.CY(),20,C,Strong,Mid,R.W-12);
}

void FVigilMenus::Banner(const FString& Value,float Y,float Size)
{
    const float WidthText=FMath::Min(1100.f,Width(Value,Size,Name));
    Rule(960-WidthText/2-184,Y,150);
    Rule(960+WidthText/2+34,Y,150);
    Label(Value,960,Y,Size,Paper,Name,Mid,1100);
}

void FVigilMenus::Bar(Box R,float Progress,Color C,float Prior,const TCHAR* Art)
{
    const float F=FMath::Clamp(Progress,0.f,1.f);
    Fill(R.Pad(2),Ink(0x100B09,.96f));
    Fill(R,Ink(0x291915,.9f));
    if (Prior>F) Fill({R.X,R.Y,R.W*FMath::Min(1.f,Prior),R.H},Ink(0xFFE3B4));
    if (F>0)
    {
        Fill({R.X,R.Y,R.W*F,R.H},C);
        Fill({R.X,R.Y,R.W*F,FMath::Max(1.f,R.H*.18f)},Ink(0xFFF3CF,.35f));
        Fill({R.X,R.Y+R.H*.68f,R.W*F,R.H*.32f},Ink(0x2F0F12,.29f));
        if (R.W*F>3) Fill({R.X+R.W*F-2,R.Y,2,R.H},Ink(0xFFEFCE,.73f));
    }
    if (Art) Image(Art,{R.X-16,R.Y-7,R.W+32,R.H+14});
}

void FVigilMenus::Money(int32 Value,float X,float Y,float Size,Align A,Color C)
{
    const FString Amount=FString::FromInt(Value);
    const float W=Width(Amount,Size,Figure)+Size*1.19f;
    const float LX=X-(A==Right?W:A==Mid?W*.5f:0);
    Badge(TEXT("i_tesserae"),LX+Size*.46f,Y,Size*.47f);
    Label(Amount,LX+Size*1.19f,Y,Size,C,Figure);
}


namespace
{
    float Ratio(float Value,float Max) { return FMath::Clamp(Value/FMath::Max(.001f,Max),0.f,1.f); }
    float StaggerLevel(const FVigilBody& B,int32 Tick)
    {
        // Windup holds the actual stagger duration for both bosses and post.
        // Outside a stagger the meter fills toward the next break as usual.
        return B.Action==TEXT("staggered")?Ratio(B.ActionTick+B.Duration()-Tick,B.Duration()):
            Ratio(B.Stagger,B.MaxStagger);
    }
    float Dist(const FVigilBody& A,const FVigilBody& B)
    {
        return FMath::Sqrt(FMath::Square(A.X-B.X)+FMath::Square(A.Z-B.Z));
    }
    bool Illusion(const FVigilBody& B) { return B.Kind==TEXT("porphyry_empress") && B.Variant!=0; }
    int32 NameBearer(const FVigilFrame& D)
    {
        if (!D.Keeper || D.Watch!=12) return INDEX_NONE;
        const auto* V=VigilKeeper::NameField(D);
        return V && V->Kind==TEXT("carried_name")?V->By:INDEX_NONE;
    }
    FString Num(int32 N) { return FString::FromInt(N); }
    const TCHAR* SkillInput[]={TEXT("q"),TEXT("e"),TEXT("r")};
    struct FFirstWatch
    {
        const TCHAR* Tap;
        const TCHAR* Charged;
        const TCHAR* Guard;
    };
    FFirstWatch FirstWatchMoves(const FVigilBody& FighterBody)
    {
        const FName Hero=FighterBody.Kind;
        const FName WeaponSet=FighterBody.Build.WeaponSet;
        if (WeaponSet==TEXT("mattock")) return {TEXT("Cleave"),TEXT("Floor slam"),TEXT("Brace")};
        if (WeaponSet==TEXT("crossbow")) return {TEXT("Shoot"),TEXT("Piercing bolt"),TEXT("Brace to aim")};
        if (WeaponSet==TEXT("codex")) return {TEXT("Trace"),TEXT("Glass script"),TEXT("Ward")};
        if (Hero==TEXT("toxotes")) return {TEXT("Shoot"),TEXT("Piercing shot"),TEXT("Aim")};
        if (Hero==TEXT("kandelaptes")) return {TEXT("Ember"),TEXT("Fireball"),TEXT("Ward")};
        if (Hero==TEXT("varangian")) return {TEXT("Cleave"),TEXT("Axe sweep"),TEXT("Brace")};
        if (Hero==TEXT("spatharios")) return {TEXT("Slash"),TEXT("Lunge"),TEXT("Parry")};
        if (Hero==TEXT("melodos")) return {TEXT("Swing"),TEXT("Ground slam"),TEXT("Cross guard")};
        if (Hero==TEXT("alchemist")) return {TEXT("Fire jet"),TEXT("Fire pot"),TEXT("Focus the jet")};
        return {TEXT("Strike"),TEXT("Driving thrust"),TEXT("Guard")};
    }
    const TCHAR* Conditions[]={
        TEXT("i_burning"),TEXT("i_soaked"),TEXT("i_gilded"),TEXT("i_rung"),TEXT("i_bleeding"),TEXT("i_shielded"),
        TEXT("i_standard"),TEXT("i_invulnerable"),TEXT("i_marked"),TEXT("i_leafed"),TEXT("i_oiled"),TEXT("i_pinned")
    };
    const FVigilBody* MainBoss(const FVigilFrame& D)
    {
        for (const FVigilBody& B:D.Bodies)
            if (B.IsBoss() && B.Hp>0 && !Illusion(B)) return &B;
        return nullptr;
    }

    // Read each shot's current velocity. A reflected shot is immediately
    // friendly, and a homing bolt can leave or re-enter this 2 m corridor.
    bool ClosePass(const FVigilBody& Me,const FVigilShot& Shot)
    {
        if (Shot.Friendly) return false;
        const float SpeedSq=Shot.Vx*Shot.Vx+Shot.Vz*Shot.Vz;
        if (SpeedSq<1.e-6f) return false;
        const float X=Me.X-Shot.X,Z=Me.Z-Shot.Z;
        const float Time=(X*Shot.Vx+Z*Shot.Vz)/SpeedSq;
        if (Time<0.f || Time>1.3f) return false;
        return FMath::Square(X-Shot.Vx*Time)+FMath::Square(Z-Shot.Vz*Time)<=4.f;
    }

    // Floor directions originate at the fighter. A bolt crossing the
    // camera boom is still behind the player until it reaches the body.
    FVector2D GroundDirection(const FVigilFrame& D,const FVigilBody& Me,const FVector& Source)
    {
        const FVector Ray=FRotator(0,D.View.Yaw,0).UnrotateVector(Source-Me.World());
        return FVector2D(Ray.Y,-Ray.X).GetSafeNormal();
    }

    struct FCombatTint
    {
        float Injury=0, Healing=0, Evasion=0, Fervour=0;
    };
    FCombatTint CombatTint(const FVigilBody& Me,int32 Tick,int32 Hit,int32 Heal,int32 Evade,
                           float Flash,bool Reduced)
    {
        FCombatTint T;
        const float Gain=FMath::Clamp(Flash,0.f,1.f);
        if (!Gain) return T;
        // Low health and high fervour have steady edge colours. Suppress
        // momentary pulses and the cold dodge wash with reduced motion.
        const float Low=FMath::Clamp((.30f-Ratio(Me.Hp,Me.MaxHp))*2.f,0.f,.48f);
        const auto FadeAt=[Tick,Reduced](int32 Start,float Life) {
            return Reduced || Tick<Start ? 0.f:FMath::Max(0.f,1.f-(Tick-Start)/Life);
        };
        T.Injury=Gain*FMath::Max(Low,FadeAt(Hit,32.f));
        T.Healing=Gain*.32f*FadeAt(Heal,30.f);
        T.Evasion=Gain*.22f*FadeAt(Evade,18.f);
        if (T.Injury<=0 && T.Healing<=0 && T.Evasion<=0 && Me.Live())
            T.Fervour=Gain*.11f*FMath::Clamp((Ratio(Me.Fervour,Me.MaxFervour)-.6f)*2.5f,0.f,1.f);
        return T;
    }

    bool CheckCombatCues()
    {
        FVigilBody Me;
        Me.X=3; Me.Z=4; Me.Fervour=Me.MaxFervour=100;
        FVigilShot P;
        P.X=5; P.Z=-9; P.Vz=10;
        if (!ClosePass(Me,P)) return false; // Exactly 2 m and 1.3 seconds.
        P.X+=.02f;
        if (ClosePass(Me,P)) return false;
        P.X=3; P.Z-=.02f;
        if (ClosePass(Me,P)) return false;
        P.Z=-8; P.Friendly=true;
        if (ClosePass(Me,P)) return false;
        P.Friendly=false; P.Vz=-10;
        if (ClosePass(Me,P)) return false;
        P.Vz=0;
        if (ClosePass(Me,P)) return false;
        P.Vz=14;
        if (!ClosePass(Me,P)) return false;
        FVigilFrame View;
        View.View=FRotator(-30.,0.,6.);
        View.Camera=Me.World()+Vigil::World(0,-3.7f,2.f);
        const FVector Between=Me.World()+Vigil::World(0,-1.5f);
        if (GroundDirection(View,Me,Between).Y<.999) return false;
        View.View.Yaw=90;
        if (GroundDirection(View,Me,Between).X<.999) return false;
        View.View.Yaw=180;
        if (GroundDirection(View,Me,Between).Y>-.999) return false;
        const auto NoTint=CombatTint(Me,60,60,60,60,0,false);
        const auto Steady=CombatTint(Me,60,60,60,60,1,true);
        const auto Dodge=CombatTint(Me,60,0,0,60,1,false);
        const auto After=CombatTint(Me,78,0,0,60,1,false);
        if (NoTint.Injury || NoTint.Healing || NoTint.Evasion || NoTint.Fervour ||
            Steady.Injury || Steady.Healing || Steady.Evasion || !Steady.Fervour ||
            !Dodge.Evasion || Dodge.Fervour || After.Evasion || !After.Fervour) return false;
        Me.Hp=18;
        const auto Hurt=CombatTint(Me,60,60,0,0,1,true);
        return Hurt.Injury>0 && !Hurt.Fervour && !CombatTint(Me,60,60,0,0,0,false).Injury;
    }

    // Match the mixer ear at the camera, including the reversed game X axis.
    // A cue keeps its initial bearing even if the player turns while reading.
    FString Bearing(const FVigilFrame& D,const FVector& Source)
    {
        const FVector Ray=Source-D.Camera;
        if (Ray.SizeSquared2D()<75.*75.) return {};
        const FVector Heading=Ray.GetSafeNormal2D();
        const FRotator Planar(0,D.View.Yaw,0);
        const double Side=FVector::DotProduct(Heading,Planar.RotateVector(FVector::RightVector));
        const double Ahead=FVector::DotProduct(Heading,Planar.Vector());
        if (FMath::Abs(Side)<.30) return Ahead<0?TEXT("Behind"):TEXT("Ahead");
        if (Ahead<-.28) return Side<0?TEXT("Rear left"):TEXT("Rear right");
        return Side<0?TEXT("Left"):TEXT("Right");
    }
    const TCHAR* Audible(FName Id)
    {
        if (Id==TEXT("chain_warden")) return TEXT("Warden");
        if (Id==TEXT("porphyry_empress")) return TEXT("Empress");
        if (Id==TEXT("quadriga")) return TEXT("Quadriga");
        if (Id==TEXT("sounder")) return TEXT("Sounder");
        if (Id==TEXT("horologist")) return TEXT("Horologist");
        if (Id==TEXT("keeper")) return TEXT("Keeper");
        if (Id==TEXT("bellfounder")) return TEXT("Bellfounder");
        if (Id==TEXT("echo")) return TEXT("Echo");
        if (Id==TEXT("cinder_archer")) return TEXT("Archer");
        if (Id==TEXT("drowned_oarsman")) return TEXT("Oarsman");
        if (Id==TEXT("bronze_sentinel")) return TEXT("Sentinel");
        if (Id==TEXT("marble_mourner")) return TEXT("Mourner");
        if (Id==TEXT("lamp_moth")) return TEXT("Lamp moth");
        if (Id==TEXT("gilt_hound")) return TEXT("Hound");
        if (Id==TEXT("practice_post")) return TEXT("Guard post");
        return TEXT("Enemy");
    }
}

void FVigilMenus::Listen(const FVigilFrame& D)
{
    // Never depend on a voice being played. This also works with the mixer
    // muted, at a low channel budget or with no audio device attached.
    const auto* Me=D.Fighting() && Account().Settings.bCaptions?Spectatee(D):nullptr;
    if (!Me || D.Tick<CaptionTick || D.Watch!=CaptionWatch || CaptionListener!=Me->Id)
    {
        if (CaptionTick>=0)
        {
            Caption=Queued={};
            RepeatAfter.Reset();
            CaptionTick=CaptionLamps=-1;
        }
        if (!Me) return;
    }
    CaptionWatch=D.Watch;
    CaptionListener=Me->Id;
    CaptionTick=D.Tick;
    if (D.Tick>=Caption.Until) Caption={};
    if (D.Tick>=Queued.Until || D.Tick>Queued.LastStart) Queued={};
    FCaption Best=Queued;
    const auto Offer=[&](FName Topic,int32 Rank,FString What,FString Where=FString(),bool Alert=false,
        int32 Duration=79,int32 Cooldown=64,int32 Lands=MAX_int32)
    {
        if (Rank<=Best.Rank || RepeatAfter.FindRef(Topic)>D.Tick) return;
        // A fresh threat may interrupt immediately. A delayed tell is
        // discarded if it could start after the strike has landed.
        Best={Topic,MoveTemp(What),MoveTemp(Where),Rank,D.Tick,D.Tick+Duration,Cooldown,
            FMath::Min(D.Tick+21,Lands-1),Alert};
    };
    const bool Split=D.Bodies.ContainsByPredicate([](const FVigilBody& B){return Illusion(B) && B.Live();});
    const auto Where=[&](const FVigilBody& B)
    {
        if (B.Id==Me->Id || (Split && B.Kind==TEXT("porphyry_empress"))) return FString();
        return Bearing(D,B.World());
    };
    for (const auto& E:D.Events)
    {
        if (D.Tick-E.Tick>25) continue;
        const auto* B=D.Find(E.By);
        if (E.Type==TEXT("telegraph"))
        {
            if (E.Move==TEXT("burning_river"))
            {
                if (FMath::Abs(Me->Z-E.Z)<4.f)
                    Offer(TEXT("river"),89,TEXT("Fire roars across the floor"),Bearing(D,Vigil::World(Me->X,E.Z)),true);
                continue;
            }
            if (!B || !B->Live() || B->IsHero()) continue;
            const auto* W=D.Warnings.FindByPredicate([&](const FVigilWarning& Item){return Item.Id==E.Id;});
            if (!W || W->Lands<=D.Tick) continue;
            const float DX=Me->X-W->X,DZ=Me->Z-W->Z;
            const float S=FMath::Sin(W->Yaw),C=FMath::Cos(W->Yaw);
            const float Along=DX*S+DZ*C;
            const bool Crosses=W->Shape==TEXT("line")?
                Along>-.9f && Along<W->Length+1 && FMath::Abs(DX*C-DZ*S)<W->Width*.5f+1:
                DX*DX+DZ*DZ<FMath::Square(W->Radius+1.2f);
            if (E.Move==TEXT("sounder_port") || E.Move==TEXT("sounder_starboard"))
            {
                // The dry knock is in the gap, not in either dangerous strip.
                const float Side=E.Move==TEXT("sounder_port")?1.4f:-1.4f;
                const float PS=FMath::Sin(E.Yaw),PCos=FMath::Cos(E.Yaw);
                const FVector Gap=Vigil::World(B->X+PS*.85f+PCos*Side,B->Z+PCos*.85f-PS*Side);
                Offer(TEXT("oar"),85,TEXT("Raised oar knocks"),Bearing(D,Gap),false,60,31,W->Lands);
                continue;
            }
            if (E.Move==TEXT("hour_noon"))
            {
                Offer(TEXT("noon"),76,TEXT("Three chimes count down"));
                continue;
            }
            if (!Crosses && E.Target!=Me->Id) continue;
            const FString Direction=Where(*B);
            FVector2D Spot;
            const bool Flank=(!Direction.IsEmpty() && Direction!=TEXT("Ahead")) ||
                !PC.ProjectWorldLocationToScreen(B->World(B->Height*.65f),Spot,true) ||
                Spot.X<0 || Spot.Y<0 || Spot.X>Canvas->SizeX || Spot.Y>Canvas->SizeY;
            const bool Bow=B->Kind==TEXT("cinder_archer");
            if (!W->Red && !Flank && !Bow && !B->IsBoss() && !D.Defence) continue;
            const FName Topic=W->Red?TEXT("red"):Bow?TEXT("bow"):B->IsBoss()?TEXT("boss"):TEXT("flank");
            const int32 Rank=W->Red?88+(Flank?4:0):Bow?72:Flank?67:58;
            const FString Tell=W->Red?FString(Audible(B->Kind))+TEXT("   ·   Unblockable"):
                Bow?FString(TEXT("Archer draws")):B->Kind==TEXT("gilt_hound")?FString(TEXT("Hound snarls")):
                B->Kind==TEXT("practice_post")?FString(TEXT("Staff swings")):
                B->Kind==TEXT("marble_mourner")?FString(TEXT("Mourner wails")):
                B->Kind==TEXT("lamp_moth")?FString(TEXT("Moth wings flutter")):
                E.Move==TEXT("hook")?FString(TEXT("Hook chain rattles")):
                E.Move==TEXT("foundry_toll")?FString(TEXT("Bell tolls")):
                E.Move==TEXT("hour_sweep")?FString(TEXT("Pendulum swings")):
                E.Move==TEXT("hour_return")?FString(TEXT("Pendulum swings back")):
                FString(Audible(B->Kind))+TEXT(" winds up");
            Offer(Topic,Rank,Tell,Direction,W->Red,62,W->Red?37:53,W->Lands);
        }
        else if (E.Type==TEXT("down") || E.Type==TEXT("revived") || E.Type==TEXT("death"))
        {
            const auto* Ally=D.Find(E.Target?E.Target:E.By);
            if (!Ally || !Ally->IsHero() || Ally==Me) continue;
            const FString Who=Ally->Name.IsEmpty()?FString(TEXT("Ally")):Ally->Name;
            if (E.Type==TEXT("down"))
            {
                int32 Count=0;
                for (const auto& P:D.Bodies) if (P.Id!=Me->Id && P.IsHero() && P.DownUntil>D.Tick) ++Count;
                Offer(TEXT("allyDown"),95,Count>1?Num(Count)+TEXT(" allies down"):Who+TEXT(" calls for help"),
                    Count>1?FString():Where(*Ally),true,99,30);
            }
            else if (E.Type==TEXT("revived")) Offer(TEXT("saved"),61,Who+TEXT(" is up"),Where(*Ally));
            else Offer(TEXT("fallen"),59,Who+TEXT(" falls"),Where(*Ally));
        }
        else if (D.Keeper && E.Type==TEXT("impact") && E.Element==TEXT("light"))
        {
            const FString From=Bearing(D,Vigil::World(E.X,E.Z,E.Y));
            if (E.Move==TEXT("name_snuff") && E.Amount>0)
                Offer(TEXT("snuff"),71,TEXT("A lamp falls silent"),From);
            else if (E.Move==TEXT("name_fall"))
                Offer(TEXT("fall"),73,TEXT("A name whispers"),From);
            else if (E.Move==TEXT("name_catch"))
                Offer(TEXT("catch"),77,E.Target==Me->Id?TEXT("A whisper at your shoulder"):TEXT("A voice moves"),
                    E.Target==Me->Id?FString():From);
            else if (E.Move==TEXT("name_drop"))
                Offer(TEXT("drop"),90,TEXT("A name cries out"),From,true,68,31);
            else if (E.Move==TEXT("name_home"))
                Offer(TEXT("home"),82,TEXT("A voice returns"),From);
            else if (E.Move==TEXT("name_lost"))
                Offer(TEXT("loss"),87,TEXT("A voice breaks off"),From,true);
        }
        else if (E.Type==TEXT("bellOpen") && B)
            Offer(TEXT("bell"),84,TEXT("The rim rings"),Where(*B));
        else if (E.Type==TEXT("bellSilenced"))
            Offer(TEXT("hush"),85,TEXT("The bell falls silent"));
        else if (E.Type==TEXT("hourBroken"))
            Offer(TEXT("clock"),83,TEXT("The ticking stops"));
        else if (E.Type==TEXT("anchor") && (E.On || E.Broken))
            Offer(E.On?TEXT("pulled"):TEXT("released"),75,E.Broken?TEXT("Chain snaps"):TEXT("Chain draws taut"));
        else if (E.Type==TEXT("stagger"))
        {
            const auto* Target=D.Find(E.Target);
            if (Target && Target->IsBoss())
                Offer(TEXT("break"),78,FString(Audible(Target->Kind))+TEXT(" staggers"),Where(*Target));
        }
        else if (E.Type==TEXT("watchStart")) Offer(TEXT("start"),37,TEXT("A bell calls the Watch"));
        else if (E.Type==TEXT("waveStart")) Offer(TEXT("wave"),36,TEXT("New footsteps approach"));
    }
    if (CaptionLamps>=0 && D.Phase==TEXT("wave"))
    {
        if (D.Flood>.025f && !bTide) Offer(TEXT("tide"),49,TEXT("Water surges"));
        const auto& Sites=VigilCombat::Detail::Lamps;
        float Near=MAX_flt;
        int32 Nearest=INDEX_NONE;
        for (int32 I=0;I<int32(UE_ARRAY_COUNT(Sites));++I) if ((D.Lamps^CaptionLamps)&(1<<I))
        {
            const float Range=FMath::Square(Me->X-Sites[I].X)+FMath::Square(Me->Z-Sites[I].Z);
            if (Range<Near) { Nearest=I; Near=Range; }
        }
        if (Nearest>=0)
        {
            const bool LitNow=(D.Lamps&(1<<Nearest))!=0;
            const auto& Site=Sites[Nearest];
            Offer(LitNow?TEXT("lit"):TEXT("dark"),LitNow?56:65,LitNow?TEXT("Lamp catches"):TEXT("Lamp gutters out"),
                Near<4?FString():Bearing(D,Vigil::World(Site.X,Site.Z)));
        }
    }
    bTide=D.Flood>.025f;
    CaptionLamps=D.Lamps;
    if (!Best.Rank) return;
    // One line, one short grace period. A red attack can displace chatter
    // immediately. Consecutive impacts cannot replace every rendered frame.
    const int32 Age=D.Tick-Caption.Born;
    if (!Caption.Rank || (Best.bUrgent && !Caption.bUrgent) ||
        (Age>=19 && Best.Rank>Caption.Rank) || (Age>=47 && Best.Rank>=Caption.Rank-4))
    {
        RepeatAfter.Add(Best.Topic,D.Tick+Best.Cooldown);
        Caption=MoveTemp(Best);
        Queued={};
    }
    else if (Best.Rank>=55) Queued=MoveTemp(Best);
}

void FVigilMenus::Subtitle()
{
    if (Review && Review->bAccess) Review->bCaptionDrawn=false;
    if (!Caption.Rank) return;
    const bool Directional=!Caption.Bearing.IsEmpty();
    const Color Accent=Caption.bUrgent?(Account().Settings.bColourBlind?Gold:Rose):Lapis;
    const float BearingW=Directional?Width(Caption.Bearing,20,Strong)+39.f:0.f;
    const float MessageWidth=Width(Caption.Line,23,Strong);
    const float W=FMath::Clamp(BearingW+MessageWidth+41.f,215.f,464.f);
    const float TextW=W-BearingW-31;
    const bool Wrap=MessageWidth>TextW*1.06f;
    // At 120% four players and a noon clock can fill the whole left
    // margin. Use a second column below the purse in that case. Keep the
    // chosen slot when a moving head or marker clears the original one.
    constexpr float Top[]={28,104,182,249,321,155,225,295,365};
    for (int32 Pass=-1;Pass<int32(UE_ARRAY_COUNT(Top));++Pass)
    {
        const int32 Place=Pass<0?Caption.Placement:Pass;
        if (Place==INDEX_NONE || (Pass>=0 && Place==Caption.Placement)) continue;
        const Box R{Place<5?Screen.X+44:Screen.R()-44-W,Screen.Y+Top[Place],W,Wrap?76.f:52.f};
        if (Occupied.ContainsByPredicate([&](Box Other){return R.Pad(5).Intersects(Other);})) continue;
        Caption.Placement=Place;
        Occupied.Add(R.Pad(8));
        Fill(R,Ink(0x100B09,.94f));
        Line(R.X,R.Y,R.X,R.B(),Accent,3);
        if (Directional)
        {
            Label(Caption.Bearing,R.X+17,R.CY(),20,Accent,Strong,Left,BearingW-28);
            Line(R.X+BearingW,R.Y+11,R.X+BearingW,R.B()-11,Alpha(Accent,.55f),1);
        }
        if (Wrap) Paragraph(Caption.Line,{R.X+BearingW+17,R.Y+4,TextW,R.H-8},22,Paper,Left,Strong);
        else Label(Caption.Line,R.X+BearingW+17,R.CY(),23,Paper,Strong,Left,TextW);
        if (Review && Review->bAccess) Review->bCaptionDrawn=true;
        break;
    }
}

void FVigilMenus::Observe(const FVigilFrame& D)
{
    Listen(D);
    if (!D.Fighting()) { Numbers.Reset(); return; }
    int32 PartyCount=0;
    for (const auto& B:D.Bodies)
    {
        if (B.IsHero() && !B.Out && !B.RungOut) ++PartyCount;
        if (B.Kind==TEXT("echo") && EchoIds.Num()<4) EchoIds.AddUnique(B.Id);
    }
    WatchParty=FMath::Max(WatchParty,PartyCount);
    if (D.Tick%120==0 && Bars.Num()>64)
        for (auto It=Bars.CreateIterator();It;++It) if (!D.Find(It.Key())) It.RemoveCurrent();
    Numbers.RemoveAll([&D](const FNumber& N){ return D.Tick-N.Tick>=N.Life; });
    for (const FVigilEvent& E:D.Events)
    {
        if (E.Type==TEXT("hit") || E.Type==TEXT("tickDamage") || E.Type==TEXT("heal"))
        {
            if (Profile.Settings.bDamageNumbers) Push(E,D);
            if (E.Target==D.LocalId)
            {
                if (E.Damage>0 && E.Weight!=TEXT("guarded") && E.Weight!=TEXT("perfect")) HitAt=E.Tick;
                if (E.Type==TEXT("heal")) HealAt=E.Tick;
                if (E.Weight==TEXT("perfect"))
                {
                    PerfectText=TEXT("Perfect guard");
                    if (D.Local() && D.Local()->Kind==TEXT("kandelaptes")) PerfectText=TEXT("Perfect ward");
                    if (D.Local() && D.Local()->Kind==TEXT("spatharios")) PerfectText=TEXT("Riposte");
                    PerfectAt=E.Tick;
                }
            }
        }
        else if (E.Type==TEXT("perfectDodge") && E.By==D.LocalId)
        {
            PerfectText=TEXT("Perfect dodge"); PerfectAt=DodgeAt=E.Tick;
        }
        else if (E.Type==TEXT("guardBreak") && E.Target==D.LocalId)
        {
            PerfectText=TEXT("Guard broken"); PerfectAt=E.Tick;
        }
        else if (E.Type==TEXT("revived") && E.Target==D.LocalId)
        {
            PerfectText=TEXT("On your feet"); PerfectAt=HealAt=E.Tick;
        }
        else if (E.Type==TEXT("anchor"))
        {
            CastAt=E.Tick; CastDuration=156;
            Callout=E.Broken?TEXT("Chain broken"):E.On?TEXT("Break the taut chain"):TEXT("");
        }
        else if (E.Type==TEXT("hourBroken"))
        {
            JamAt=E.Tick;
            Callout.Reset();
        }
        else if (D.Keeper && E.Type==TEXT("impact") &&
            (E.Move==TEXT("name_lost") || E.Move==TEXT("name_home")))
        {
            const bool Lost=E.Move==TEXT("name_lost");
            CastAt=E.Tick; CastDuration=Lost?75:96;
            Callout=Lost?TEXT("Step back from the Keeper"):TEXT("Name restored");
        }
        else if (E.Type==TEXT("bossPhase"))
        {
            const FVigilBody* Enemy=D.Find(E.Id?E.Id:E.By);
            if (Enemy)
            {
                CastAt=E.Tick; CastDuration=156;
                if (Enemy->Kind==TEXT("porphyry_empress"))
                {
                    // The doubles appear 93 ticks into the phase change.
                    CastDuration=240;
                    Callout=TEXT("Look for her gold reflection");
                }
                else if (Enemy->Kind==TEXT("quadriga")) Callout=TEXT("Draw the charge into a pier");
                else if (Enemy->Kind==TEXT("sounder")) Callout=TEXT("Both oars warn of a breaker");
                else if (Enemy->Kind==TEXT("horologist")) Callout=TEXT("Watch for a second sweep");
                else if (Enemy->Kind==TEXT("keeper")) Callout=TEXT("Either smoking lamp can save a name");
                else Callout=Human(Enemy->Kind)+TEXT("   ·   Phase ")+Roman(Enemy->Phase);
            }
        }
    }
}

void FVigilMenus::Push(const FVigilEvent& E,const FVigilFrame& D)
{
    const bool Heal=E.Type==TEXT("heal"), Direct=E.Type==TEXT("hit");
    const bool Periodic=E.Type==TEXT("tickDamage");
    const FVigilBody* Viewer=Spectatee(D);
    const int32 ViewId=Viewer ? Viewer->Id:D.LocalId;
    const bool Incoming=E.Target==ViewId, Guard=E.Weight==TEXT("guarded"), Perfect=E.Weight==TEXT("perfect");
    if (Perfect && Incoming) return;
    const FVigilBody* Target=D.Find(E.Target);
    if (!Direct && !Target) return;
    const FVigilBody* Source=D.Find(E.By);
    const bool HurtHero=Incoming || (Target && Target->IsHero());
    const bool Ally=!Incoming && E.By!=ViewId && (HurtHero || (Source && Source->IsHero()));
    const bool Stamp=E.Weight==TEXT("execution");
    const float Magnitude=Heal?E.Amount:E.Damage;
    const int32 Amount=FMath::RoundToInt(Magnitude);
    if (Amount<=0 && !Guard && !Perfect) return;
    const TCHAR* Prefix=Heal?TEXT("+"):HurtHero?TEXT("−"):TEXT("");
    const int32 Credit=Ally?0:E.By;
    const bool Merge=E.Target>0 && !Guard && !Perfect && !Stamp;
    const float HitSize=Guard?25.f:Heal?30.f:Stamp?61.f:E.Crit?50.f:E.Weight==TEXT("heavy")?45.f:Direct?36.f:26.f;
    const float Size=Ally?FMath::Clamp(HitSize*.72f,20.f,31.f):HitSize;
    if (Merge)
    {
        // Work from the first impact, so damage over time cannot keep one
        // label alive indefinitely. Simultaneous allied hits share a smaller
        // total. Healing, our own hits and incoming damage stay separate.
        const int32 Window=Ally?18:10;
        for (int32 I=Numbers.Num()-1;I>=0;--I)
        {
            FNumber& Prior=Numbers[I];
            const int32 Age=E.Tick-Prior.Tick;
            if (Age<0 || Age>((Periodic || Prior.bPeriodic)?32:Window) || Prior.Target!=E.Target || Prior.Credit!=Credit ||
                Prior.bAlly!=Ally || Prior.bHeal!=Heal) continue;
            Prior.Amount+=Magnitude;
            Prior.bPeriodic|=Periodic;
            Prior.Value=FString(Prefix)+Num(FMath::RoundToInt(Prior.Amount));
            Prior.Life=FMath::Max(Prior.Life,Age+(Ally?29.f:35.f));
            Prior.Size=FMath::Max(Prior.Size,Size);
            if (E.Crit && !HurtHero && !Heal) Prior.Color=Ink(0xFFB33D);
            return;
        }
    }
    if (Numbers.Num()>=96) Numbers.RemoveAt(0,1,EAllowShrinking::No);
    FNumber& N=Numbers.AddDefaulted_GetRef();
    N.Tick=E.Tick;
    N.Target=Merge?E.Target:0;
    N.Credit=Credit; N.bAlly=Ally; N.bHeal=Heal; N.bPeriodic=Periodic;
    N.Amount=Magnitude; N.bStamp=Stamp;
    N.Anchor=Direct?Vigil::World(E.X,E.Z,E.Y):Target->World(Target->Height*.67f);
    N.Life=Ally?34:Stamp?66:Guard?33:Direct?48:42;
    N.Value=Guard && Amount==0 ? FString(TEXT("Block")) : Perfect?FString(TEXT("Parry")):
        FString(Prefix)+Num(Amount);
    N.Color=Paper;
    if (E.Element==TEXT("fire")) N.Color=Ink(0xFF9F5D);
    if (E.Element==TEXT("water")) N.Color=Lapis;
    if (E.Element==TEXT("bronze")) N.Color=Ink(0xFFB58C);
    if (E.Element==TEXT("glass")) N.Color=Ink(0xD4B8FF);
    if (E.Element==TEXT("light")) N.Color=Ink(0xFFF297);
    if (E.Crit) N.Color=Ink(0xFFB33D);
    if (HurtHero) N.Color=Profile.Settings.bColourBlind ? Ink(0xFFBA54) : Rose;
    if (Heal) N.Color=Jade;
    if (Guard) N.Color=Parchment;
    if (Perfect) N.Color=Ink(0xFFE8AA);
    if (N.bStamp) N.Color=Ink(0xFFDE68);
    N.Size=Size;
    const int32 Jitter=(E.By*13+E.Target*11+E.Tick*7+Numbers.Num()*5)%23;
    N.DX=(Incoming || Ally?-1.f:1.f)*(21.f+Jitter);
    N.DY=-68.f-Jitter*1.9f;
}

bool FVigilMenus::Project(const FVector& P,FVector2D& Location) const
{
    if (!PC.ProjectWorldLocationToScreen(P,Location,true)) return false;
    Location.X=(Location.X-X0)/Scale;
    Location.Y=(Location.Y-Y0)/Scale;
    return Screen.Contains(float(Location.X),float(Location.Y));
}

FVector2D FVigilMenus::Edge(const FVector& P,float MarginX,float MarginY) const
{
    const FVigilFrame& D=Frame();
    const FVector Relative=D.View.UnrotateVector(P-D.Camera);
    // Project in the horizontal plane so that directly rearward danger reads
    // at the bottom, not at the top of the screen when the camera pitches.
    const float X=float(Relative.Y),Y=-float(Relative.X);
    const float A=FMath::Max(1.f,Screen.W*.5f-MarginX);
    const float B=FMath::Max(1.f,Screen.H*.5f-MarginY);
    const float Den=FMath::Max(FMath::Abs(X)/A,FMath::Abs(Y)/B);
    if (Den<.001f) return FVector2D(960,540+B);
    return FVector2D(960+X/Den,540+Y/Den);
}

float FVigilMenus::Ghost(const FVigilBody& B,int32 Tick)
{
    FBar& Rail=Bars.FindOrAdd(B.Id);
    if (Rail.At<0 || Rail.At>Tick) { Rail.HP=Rail.Ghost=B.MaxHp; Rail.At=Tick; }
    const float V=FMath::Lerp(Rail.Ghost,Rail.HP,FMath::Clamp((Tick-Rail.At-13)/26.f,0.f,1.f));
    if (Rail.HP!=B.Hp)
    {
        if (B.Hp<Rail.HP) Rail.Hit=Tick;
        Rail.HP=B.Hp; Rail.At=Tick; Rail.Ghost=FMath::Max(V,B.Hp);
    }
    return Ratio(V,B.MaxHp);
}

FString FVigilMenus::ExecutionHint(const FVigilBody& Me) const
{
    const bool Charged=Me.Action==TEXT("charge");
    if (Account().Settings.bToggleCharge)
        return TEXT("Tap ")+Bind(TEXT("heavy"))+(Charged?TEXT(" again to execute"):TEXT(" twice to execute"));
    if (!Charged) return ChargeKey()+TEXT(" to execute");
    const FString Keys=bPad?Bind(TEXT("heavy")):Bind(TEXT("attack"))+TEXT(" / ")+Bind(TEXT("heavy"));
    return TEXT("Release ")+Keys+TEXT(" to execute");
}

VigilUI::FRect FVigilMenus::NearTarget(const FVector& Point,float W,float H) const
{
    FVector2D Pos;
    if (!Project(Point,Pos)) Pos=Edge(Point,70,134);
    const float PX=float(Pos.X),PY=float(Pos.Y);
    const float LeftEdge=Screen.X+27,RightEdge=Screen.R()-W-27;
    const float TopEdge=Screen.Y+33,LowEdge=Screen.B()-74-H;
    const auto Place=[&](float X,float Y)
    {
        return Box{FMath::Clamp(X,LeftEdge,RightEdge),FMath::Clamp(Y,TopEdge,LowEdge),W,H};
    };
    // Try the nearest free shelf above the weapon first. At close range a
    // crown, the archer's eye or the reticle can force a side placement.
    Box Best=Place(PX-W*.5f,PY-H-53);
    float Score=MAX_flt;
    for (int32 Row=0;Row<8;++Row)
    {
        const float Dy=49.f+Row*(H*.57f);
        for (int32 Side:{0,-1,1}) for (int32 Vertical:{-1,1})
        {
            const float DX=Side*(W*.5f+76.f);
            const Box R=Place(PX-W*.5f+DX,PY-H*.5f+Vertical*Dy);
            float Cost=FMath::Square(R.CX()-PX)+FMath::Square(R.CY()-PY);
            if (Vertical>0) Cost+=24000.f;
            for (const Box& Taken:Occupied)
            {
                if (!Taken.Intersects(R.Pad(8))) continue;
                const float Area=FMath::Max(0.f,FMath::Min(Taken.R(),R.R())-FMath::Max(Taken.X,R.X))*
                    FMath::Max(0.f,FMath::Min(Taken.B(),R.B())-FMath::Max(Taken.Y,R.Y));
                Cost+=600000.f+Area*120.f;
            }
            if (Cost<Score) { Score=Cost; Best=R; }
        }
    }
    return Best;
}

void FVigilMenus::FirstNight(const FVigilBody& Me)
{
    const auto& D=Frame();
    if (D.LocalId!=Me.Id || !Me.Live() || !D.Practice.IsNone() || !Profile.Receipts.IsEmpty()) return;
    uint8& Done=Lessons.FindOrAdd(Account().CurrentSlot());
    if (FMath::Abs(Me.Vx)+FMath::Abs(Me.Vz)>.3f) Done|=1;
    const auto& Weapon=VigilCombat::Detail::Weapon(Me.Kind,Me.Build.WeaponSet);
    if (Me.Action==TEXT("charge") || Me.Action==TEXT("execute") || Me.Action==Weapon.Heavy.Id ||
        Me.Action==Weapon.Close.Id || Me.Action==Weapon.Light[0].Id || Me.Action==Weapon.Light[1].Id ||
        Me.Action==Weapon.Light[2].Id) Done|=2;
    if (Me.Action==TEXT("guard") || Me.Action==TEXT("guard_hit") || Me.Action==TEXT("perfect_guard") ||
        Me.Action==Weapon.Close.Id || (Me.Input.Buttons&VigilButton::Guard)) Done|=4;
    if (Me.Action==TEXT("dodge")) Done|=8;
    if (D.LockId>0) Done|=16;

    float Bottom=Screen.B()-26.f;
    const float Span=FMath::Clamp(Screen.W-1042.f,464.f,783.f);
    const auto Teach=[&](const FString& LineText,Color TextColor)
    {
        const float W=FMath::Min(Span,Width(LineText,21,Strong)+38.f);
        const Box R{960-W*.5f,Bottom-42,W,42};
        Fill(R,Ink(0x100C09,.87f));
        Label(LineText,960,R.CY(),21,TextColor,Strong,Mid,W-24);
        Occupied.Add(R.Pad(6));
        Bottom-=48.f;
    };
    if (Done!=31)
    {
        const auto Moves=FirstWatchMoves(Me);
        FString Tip;
        const auto Add=[&](int32 Bit,const FString& KeyText,const TCHAR* Verb)
        {
            if (Done&Bit) return;
            if (!Tip.IsEmpty()) Tip+=TEXT("     ·     ");
            Tip+=KeyText+TEXT("  ")+Verb;
        };
        const FString Move=bPad?FString(TEXT("Left stick")):
            Bind(TEXT("forward"))+TEXT(" ")+Bind(TEXT("left"))+TEXT(" ")+Bind(TEXT("back"))+TEXT(" ")+Bind(TEXT("right"));
        Add(1,Move,TEXT("Move"));
        Add(2,Bind(TEXT("attack")),Moves.Tap);
        Add(4,Bind(TEXT("guard")),Moves.Guard);
        Add(8,Bind(TEXT("dodge")),TEXT("Dodge"));
        Add(16,Bind(TEXT("lock")),TEXT("Lock on"));
        Teach(Tip,Paper);
    }
    // No tutor clock is consumed in a network lobby. The opening warning
    // also returns when an actual red attack is winding up.
    const bool Start=D.Watch==1 && (D.Phase==TEXT("breath") || (D.Wave==1 && D.Tick-D.WaveStart<180));
    const bool Red=D.Warnings.ContainsByPredicate([&](const FVigilWarning& W){ return W.Red && W.Lands>=D.Tick; });
    if (Start || Red)
    {
        const bool Aims=Weapon.bAim;
        FString RuleText=Aims?TEXT("You cannot guard. Dodge ivory and red attacks."):
            TEXT("Red attacks cannot be guarded.");
        if (Done&8) RuleText+=TEXT("    ")+Bind(TEXT("dodge"))+TEXT("  Dodge");
        Teach(RuleText,Lit);
    }
}

void FVigilMenus::Fight()
{
    const FVigilFrame& D=Frame();
    if (Review && Review->bAccess) Review->ArrowMarks=Review->AllyNeedles=Review->JamReadout=0;
    const FVigilBody* Me=Spectatee(D);
    if (!Me) return;
    const bool Accessible=Profile.Settings.bColourBlind;
    const float Base=Screen.B();
    Image(TEXT("g_wash"),{Screen.X,Screen.Y,Screen.W,161},Ink(0x100806,.54f));
    Image(TEXT("g_wash"),{Screen.X,Base-262,Screen.W,262},Ink(0x0B0807,.67f),{0,1,1,-1});
    const FCombatTint Tint=CombatTint(*Me,D.Tick,HitAt,HealAt,DodgeAt,D.Flash,Account().Settings.bReducedMotion);
    if (Tint.Fervour>0) Image(TEXT("g_rim"),Screen,Ink(0xE49743,Tint.Fervour));
    if (Tint.Evasion>0)
    {
        Fill(Screen,Ink(0x6499CF,Tint.Evasion*.18f));
        Image(TEXT("g_rim"),Screen,Ink(0x82C6FF,Tint.Evasion));
    }
    if (Tint.Injury>0)
    {
        // Keep the floor, second-wave lanes and attacker readable. The two
        // edge fades meet only at the corners, under the health and kit HUD.
        const float Horizontal=FMath::Min(Screen.W*.08f,Screen.H*.116f);
        const float Vertical=Screen.H*.10f;
        const Color HurtEdge=Ink(Accessible?0xCC6F12:0xBF281D,Tint.Injury*.49f);
        Image(TEXT("g_side"),{Screen.X,Screen.Y,Horizontal,Screen.H},HurtEdge);
        Image(TEXT("g_side"),{Screen.R()-Horizontal,Screen.Y,Horizontal,Screen.H},HurtEdge,{1,0,-1,1});
        Image(TEXT("g_wash"),{Screen.X,Screen.Y,Screen.W,Vertical},HurtEdge);
        Image(TEXT("g_wash"),{Screen.X,Screen.B()-Vertical,Screen.W,Vertical},HurtEdge,{0,1,1,-1});
    }
    if (Tint.Healing>0) Image(TEXT("g_rim"),Screen,Alpha(Jade,Tint.Healing));

    Reticle=FVector2D(960,540);
    const FVigilBody* Locked=D.Find(D.LockId);
    if (Locked && Locked->Live())
    {
        FVector2D Pos;
        if (Project(Locked->World(FMath::Min(1.4f,Locked->Height*.58f)),Pos)) Reticle=Pos;
    }
    Occupied.Reset();
    RescuePanels.Reset();
    Occupied.Add({float(Reticle.X)-52,float(Reticle.Y)-52,104,104});
    Occupied.Add({Screen.X,Base-234,533,237});
    const float SkillsHeight=Me->Boons.Num()>18?305.f:Me->Boons.Num()>9?268.f:232.f;
    Occupied.Add({Screen.R()-420,Base-SkillsHeight,420,SkillsHeight});
    RescuePanels.Add({Screen.X+31,Base-199,466,178});
    RescuePanels.Add({Screen.R()-410,Base-179,363,154});
    // Claim the header before placing the archer's eye, prompts, names and
    // damage. Never cover the gaps between lanes or the Empress's reflection.
    const bool HasPlate=BossPlate();
    if (!HasPlate) Occupied.Add({711,Screen.Y,498,116});
    // The last reservation is the actual header. Keep its extent and
    // the solid panels apart from allies' transparent label margins.
    RescuePanels.Add(Occupied.Last());
    RescuePanels.Add({Screen.R()-298,Screen.Y+26,253,58});
    const bool Gentle=D.GentleTiming && !D.Online;
    const float PurseBottom=91.f+37.f*FMath::DivideAndRoundUp(FMath::Min(17,D.Oaths.Num()),7);
    Occupied.Add({Screen.R()-321,Screen.Y,321,PurseBottom+(Gentle?51.f:10.f)});
    if (Gentle) RescuePanels.Add({Screen.R()-267,Screen.Y+PurseBottom+3,222,38});
    const bool Post=D.Practice==TEXT("practice_post");
    if (Post)
    {
        Occupied.Add({Screen.X,Screen.Y,540,170});
        Occupied.Add(D.Defence?Box{671,Base-132,578,117}:Box{679,Base-80,562,67});
    }
    if (WatchParty>1) Occupied.Add({Screen.X,Base-558,350,334});
    const FVigilBody* Self=D.Local();
    const bool Watching=bSpectating || (Self && (Self->RungOut || Self->Out));
    const Box WatchBox{Screen.X+42,Screen.Y+30,FMath::Min(539.f,(HasPlate?474.f:639.f)-Screen.X),61};
    if (Watching) Occupied.Add(WatchBox.Pad(10));
    else if (Me->DownUntil>D.Tick) Occupied.Add({577,438,766,198});
    // A killing blow can still be rising when the next countdown appears.
    // Keep the wave number, clock and revival prompt clear of combat text.
    const bool InBreath=D.Phase==TEXT("breath");
    const int32 ToStart=(InBreath?D.Until:D.NextWave)-D.Tick;
    if (ToStart>0 && ToStart<=180)
    {
        if (InBreath)
        {
            const float Half=D.Boss?369.f:173.f;
            Occupied.Add({960-Half,203,Half*2,78});
            Occupied.Add({867,281,186,126});
            if ((D.Sounding && D.Watch==6) || (D.Hour && D.Watch==9) || (D.Keeper && D.Watch==12))
                Occupied.Add({572,392,776,64});
        }
        else if (D.Tick-PerfectAt>=59 && D.Tick-CastAt>=CastDuration) Occupied.Add({745,Screen.Y+116,430,59});
    }
    else if (!InBreath && D.WaveStart>0 && D.Tick>=D.WaveStart && D.Tick-D.WaveStart<35)
        Occupied.Add({777,254,366,66});
    // Keep the archer's glass eye visible above a marked target. Project the
    // same camera-facing extent as the world effect, including its full bob.
    for (const FVigilBody& B:D.Bodies)
    {
        if (!(B.Conditions & VigilCondition::Marked) || !B.Live()) continue;
        const FVector At=B.World(B.Height+.22f);
        const float Depth=float(FVector::DotProduct(At-D.Camera,D.View.Vector()));
        if (Depth<=0) continue;
        const float S=VigilEffectPlacement::EyeScale(Depth);
        const FVector Up=D.View.RotateVector(FVector::UpVector);
        const FVector Centre=At+Up*VigilEffectPlacement::EyeGap(Depth);
        const FVector Extent=D.View.RotateVector(FVector::RightVector)*(S*VigilEffectPlacement::EyeHalfWidth)
            +Up*(S*VigilEffectPlacement::EyeHalfHeight+VigilEffectPlacement::EyeBob);
        FVector2D A,Bot;
        if (!PC.ProjectWorldLocationToScreen(Centre-Extent,A,true) || !PC.ProjectWorldLocationToScreen(Centre+Extent,Bot,true)) continue;
        const Box R{float((A.X-X0)/Scale),float((Bot.Y-Y0)/Scale),float((Bot.X-A.X)/Scale),float((A.Y-Bot.Y)/Scale)};
        if (Screen.Intersects(R)) Occupied.Add(R.Pad(6));
    }
    const auto Noon=D.Hour && D.Watch==9 ? VigilNoon::Describe(D,FVigilNave::SurfaceCm(D)) : VigilNoon::FLayout{};
    ReserveBossHeads(Noon);
    const auto* Keeper=D.Keeper && D.Watch==12?MainBoss(D):nullptr;
    const bool Returning=Keeper && Keeper->Kind==TEXT("keeper") && VigilKeeper::LockedLamps(D)!=0;
    if (!Returning) RescueSlot=INDEX_NONE;
    if (!Watching && Returning && Me->Live()) NameHint(*Me,*Keeper);
    int32 JamRemaining=0;
    if (D.Hour && D.Watch==9 && JamAt!=INDEX_NONE && D.Tick>=JamAt && D.Tick-JamAt<VigilHour::JamTicks)
    {
        const auto* Clock=MainBoss(D);
        if (Clock && Clock->Kind==TEXT("horologist") && Clock->Action==TEXT("staggered") && Clock->ActionTick==JamAt)
            JamRemaining=JamAt+VigilHour::JamTicks-D.Tick;
    }
    if (!Watching && (Noon.Count || JamRemaining) && Me->Live()) NoonHint(*Me,Noon,JamRemaining);
    else if (!Watching) FirstNight(*Me);
    const auto* Caster=(D.Bellfounder || D.Sounding)?MainBoss(D):nullptr;
    const bool Winding=Caster && Caster->Live() && D.Tick<Caster->ActionTick+Caster->Windup;
    const bool Foundry=Winding && Caster->Kind==TEXT("bellfounder");
    const bool Breaker=Winding && Caster->Kind==TEXT("sounder") && Caster->Action==TEXT("sounder_breaker");
    const bool Rim=Foundry && Caster->Action==TEXT("foundry_echo");
    const bool Toll=Foundry && Caster->Action==TEXT("foundry_toll");
    if (Toll && FirstToll==INDEX_NONE) FirstToll=Caster->ActionTick;
    const bool Lanes=Toll && FirstToll==Caster->ActionTick;
    const FVigilBody* Finisher=nullptr;
    if (!Watching && Me->Live())
    {
        // Check every visible boss body alike, including both doubles.
        // Only a stagger and a legal heavy are allowed to reveal an opening.
        for (const auto& B:D.Bodies)
        {
            if (!B.IsBoss() || B.Action!=TEXT("staggered") || !VigilCombat::CanExecute(D,*Me,B)) continue;
            if (!Finisher || B.Id==D.LockId || (Finisher->Id!=D.LockId && Dist(*Me,B)<Dist(*Me,*Finisher)))
                Finisher=&B;
        }
    }
    const bool Timed=Finisher || Rim || Lanes || Breaker;
    const bool Personal=!D.Defence && !Timed && D.Tick-PerfectAt<59 && !PerfectText.IsEmpty();
    const bool ShowNotice=!Watching && Noon.Count==0 && Me->DownUntil<=D.Tick && (!Returning || Timed || Personal) &&
        (Timed || Personal || (!Callout.IsEmpty() && D.Tick-CastAt<CastDuration));
    const FString Notice=Finisher?ExecutionHint(*Me):Rim?FString(TEXT("Strike the glowing rim")):
        Breaker?FString(TEXT("Both oars down. Step clear of the middle.")):
        Lanes?FString(TEXT("Step between the lanes")):Personal?PerfectText:Callout;
    const float NoticeSize=Timed?26.f:Personal?27.f:30.f;
    Box NoticeBox{};
    if (ShowNotice)
    {
        const float W=FMath::Clamp(Width(Notice,NoticeSize,Name)+(Personal?55.f:74.f),184.f,810.f);
        const float H=Personal?46.f:56.f;
        NoticeBox={960-W*.5f,Screen.Y+(HasPlate&&EchoIds.Num()>1?160.f:129.f),W,H};
        if (Lanes)
        {
            // The first toll raises the hammer through the space beside the
            // chest. Keep this instruction still, immediately below the rail.
            NoticeBox={960-W*.5f,Screen.Y+108,W,50};
            if (Occupied.ContainsByPredicate([&](Box Other){return NoticeBox.Intersects(Other);}))
                NoticeBox={Screen.X+46,Screen.Y+112,FMath::Min(W,462.f-Screen.X),50};
        }
        else if (Timed)
        {
            const auto& Subject=Finisher?*Finisher:*Caster;
            FVector Point=Subject.World(Subject.Height*.5f);
            FVector Lip;
            if (Rim && PC.ActorSocket(Subject.Id,TEXT("rim"),Lip) && !Lip.ContainsNaN()) Point=Lip;
            NoticeBox=NearTarget(Point,FMath::Min(W,478.f),53);
        }
        else if (Occupied.ContainsByPredicate([NoticeBox](Box Other){return NoticeBox.Intersects(Other);}))
        {
            const float AltW=FMath::Min(W,(HasPlate?465.f:636.f)-Screen.X);
            NoticeBox={Screen.X+47,Screen.Y+(Post?182.f:33.f),AltW,H};
        }
        Occupied.Add(NoticeBox.Pad(9));
    }
    Subtitle();
    Combatants(*Me);
    Threats(*Me);
    if (Profile.Settings.bDamageNumbers) Feedback();
    Aiming(*Me);
    Vitals(*Me);
    Skills(*Me);
    CountIn(HasPlate);
    if (!D.Practice.IsNone()) PracticeOverlay();
    else
    {
        const int32 Loot=Self ? (Self->RungOut?Self->Banked:Self->Tesserae) : Me->Tesserae;
        const Box P{Screen.R()-298,Screen.Y+26,253,58};
        Fill(P,Ink(0x100B08,.84f)); Line(P.X,P.Y,P.R(),P.Y,Bronze); Line(P.X,P.B(),P.R(),P.B(),Alpha(Bronze,.8f));
        Gem(P.X,P.CY(),7,Gold);
        Money(Loot,P.X+20,P.CY(),30,Left);
        Line(P.X+153,P.Y+12,P.X+153,P.B()-12,Alpha(Bronze,.6f),1);
        Label(FString::Printf(TEXT("×%.2f"),D.RewardNow),P.R()-14,P.CY(),21,Leaf,Strong,Right,78);
        for (int32 I=0;I<FMath::Min(17,D.Oaths.Num());++I)
            Badge(TEXT("i_")+D.Oaths[I].ToString(),P.R()-18-37*(I%7),P.B()+26+37*(I/7),16);
    }
    if (Gentle)
    {
        const Box Assist{Screen.R()-267,Screen.Y+PurseBottom+3,222,38};
        Fill(Assist,Ink(0x130E0C,.9f));
        Badge(TEXT("i_trial_guard"),Assist.X+22,Assist.CY(),15);
        Caps(TEXT("Gentle timing"),Assist.X+47,Assist.CY(),Assist.W-56,Left,Lapis,16,1.5f);
    }
    if (Watching)
    {
        Fill(WatchBox,Ink(0x120C09,.88f));
        Line(WatchBox.X,WatchBox.B(),WatchBox.R(),WatchBox.B(),Bronze);
        Label(TEXT("Watching ")+Me->Name+Prompt(TEXT("   ·   Esc for results"),TEXT("   ·   B for results")),
            WatchBox.CX(),WatchBox.CY(),23,Leaf,Strong,Mid,WatchBox.W-24);
    }
    else if (Me->DownUntil>D.Tick)
    {
        const bool Wind=Me->SecondWind && WatchParty==1;
        const int32 Remaining=FMath::Max(0,(Wind?Me->DeathTick+108:Me->DownUntil)-D.Tick);
        Image(TEXT("g_halo"),{501,359,918,315},Ink(0x130A09,.92f));
        Label(Wind?TEXT("Second wind"):TEXT("Waiting for help"),960,480,53,Lit,Name,Mid,730,0,true);
        Label(Num(FMath::DivideAndRoundUp(Remaining,Vigil::Rate))+TEXT(" s"),960,554,34,Paper,Strong,Mid);
        Bar({793,602,334,10},Wind?1.f-FMath::Clamp(Remaining/108.f,0.f,1.f):Me->ReviveProgress,Jade);
    }
    else if (ShowNotice)
    {
        const int32 Duration=Finisher?Finisher->Duration():Timed?Caster->Windup:Personal?59:CastDuration;
        const int32 Started=Finisher?Finisher->ActionTick:Timed?Caster->ActionTick:Personal?PerfectAt:CastAt;
        const int32 Remaining=Started+Duration-D.Tick;
        const float A=Timed?1.f:FMath::Clamp(Remaining/16.f,0.f,1.f);
        Fill(NoticeBox,Alpha(Shadow,.84f*A));
        Line(NoticeBox.X+12,NoticeBox.B(),NoticeBox.R()-12,NoticeBox.B(),Alpha(Bronze,.78f*A),1.5f);
        if (Timed)
            Line(NoticeBox.X+12,NoticeBox.B(),NoticeBox.X+12+(NoticeBox.W-24)*Ratio(Remaining,Duration),
                NoticeBox.B(),Alpha(Gold,A),3.f);
        Gem(NoticeBox.X+12,NoticeBox.B(),4,Alpha(Gold,A));
        Gem(NoticeBox.R()-12,NoticeBox.B(),4,Alpha(Gold,A));
        Label(Notice,NoticeBox.CX(),NoticeBox.CY(),NoticeSize,Alpha(Lit,A),Name,Mid,NoticeBox.W-34,0,true);
    }
}

void FVigilMenus::PracticeOverlay()
{
    const auto& D=Frame();
    const bool Post=D.Practice==TEXT("practice_post");
    const Box Corner{Screen.R()-297,Screen.Y+26,251,57};
    Fill(Corner,Ink(0x100B08,.84f));
    Line(Corner.X,Corner.B(),Corner.R(),Corner.B(),Alpha(Bronze,.77f));
    if (!Post)
    {
        // Keep the boss telegraphs clear. The full breakdown is in pause.
        Label(FString::Printf(TEXT("%d %s    ·    %d damage"),D.PracticeHits,
            D.PracticeHits==1?TEXT("hit"):TEXT("hits"),FMath::RoundToInt(D.PracticeDamage)),
            Corner.CX(),Corner.CY(),21,Leaf,Strong,Mid,Corner.W-26);
        return;
    }
    Label(Prompt(TEXT("Esc    Pause and retry"),TEXT("Menu    Pause and retry")),
        Corner.CX(),Corner.CY(),21,Leaf,Strong,Mid,Corner.W-27);
    const Box PanelBox{Screen.X+44,Screen.Y+26,472,128};
    Fill(PanelBox,Ink(0x100B08,.86f));
    Line(PanelBox.X,PanelBox.Y,PanelBox.R(),PanelBox.Y,Bronze);
    PracticeTotals({PanelBox.X+9,PanelBox.Y+10,PanelBox.W-18,69},true);
    constexpr int32 RestTicks=5*Vigil::Rate;
    const bool Fresh=D.PracticeHits>0 && D.Tick-D.PracticeEnd>=RestTicks;
    const FString Hint=D.PracticeHits==0?(D.Defence?TEXT("Strike back to measure your hits."):TEXT("Strike the post to start.")):
        Fresh?TEXT("Next hit starts a new combo."):TEXT("Rest for 5 s to reset your combo.");
    Label(Hint,PanelBox.CX(),PanelBox.Y+100,20,Fresh?Jade:Parchment,Read,Mid,PanelBox.W-28);
    const float Time=D.PracticeHits>0?FMath::Clamp(1.f-(D.Tick-D.PracticeEnd)/float(RestTicks),0.f,1.f):0.f;
    Fill({PanelBox.X,PanelBox.B()-3,PanelBox.W,3},Bronze);
    if (Time>0) Fill({PanelBox.X,PanelBox.B()-3,PanelBox.W*Time,3},Gold);

    const auto* Me=D.Local();
    if (!Me || !Me->Live()) return;
    if (D.Defence) { DefenceOverlay(*Me); return; }
    const auto Moves=FirstWatchMoves(*Me);
    const FString Attack=Bind(TEXT("attack"));
    const FString Charged=ChargeKey();
    const FString Tip=Attack+TEXT("  ")+Moves.Tap+TEXT("      ")+Charged+TEXT("  ")+Moves.Charged+
        TEXT("      ")+Bind(TEXT("guard"))+TEXT("  ")+Moves.Guard;
    const float W=FMath::Min(546.f,Width(Tip,21,Strong)+41);
    Fill({960-W*.5f,Screen.B()-69,W,45},Ink(0x0E0A08,.83f));
    Label(Tip,960,Screen.B()-47,21,Paper,Strong,Mid,W-25);
}

void FVigilMenus::DefenceOverlay(const FVigilBody& Me)
{
    const auto& D=Frame();
    const auto* Post=D.Bodies.FindByPredicate([](const FVigilBody& B){ return B.Kind==TEXT("practice_post"); });
    if (!Post) return;
    const bool Ward=Me.Kind==TEXT("kandelaptes");
    const bool AimOnly=VigilCombat::Detail::Weapon(Me.Kind,Me.Build.WeaponSet).bAim;
    const bool Overhead=Post->Action==TEXT("post_overhead");
    const int32 Age=FMath::Max(D.Tick,Post->FrozenUntil)-Post->ActionTick;
    const bool Stroke=Overhead || Post->Action==TEXT("post_sweep");
    const bool Winding=Stroke && Age<Post->Windup;
    const bool Recent=!D.DefenceResult.IsNone() && D.Tick-D.DefenceTick<78;
    // The ivory tip crosses the entire arc over nine active ticks.
    // Keep the instruction up through contact, even after the tell ends.
    const bool InFlight=Stroke && Age>=Post->Windup && Age<Post->Windup+Post->Active &&
        !(Recent && D.DefenceTick>=Post->ActionTick);
    const Color Warning=Profile.Settings.bColourBlind?Ink(0xFFBA54):Ink(0xFF9A84);
    FString Heading,Help;
    Color Accent=Leaf;
    if (Winding || InFlight)
    {
        const bool Dodge=Overhead || AimOnly;
        const FString KeyText=Dodge?Bind(TEXT("dodge")):
            (Profile.Settings.bToggleGuard?Bind(TEXT("guard")):TEXT("Hold ")+Bind(TEXT("guard")));
        const FString Move=Dodge?TEXT("Dodge"):Ward?TEXT("Ward"):TEXT("Guard");
        Heading=FString(Overhead?TEXT("Red slam"):TEXT("Ivory sweep"))+TEXT("    ·    ")+KeyText+TEXT("   ")+Move;
        Help=Overhead?TEXT("You cannot guard this attack. Leave the lane."):
            AimOnly?TEXT("You aim with this weapon. Dodge as the arm swings."):
            Ward?TEXT("Raise your ward just before contact for a perfect ward."):
            TEXT("Guard just before contact for a perfect guard.");
        Accent=Overhead?Warning:Paper;
    }
    else if (Recent)
    {
        const FName Result=D.DefenceResult;
        Heading=Result==TEXT("perfect")?(Ward?TEXT("Perfect ward"):TEXT("Perfect guard")):
            Result==TEXT("guarded")?(Ward?TEXT("Warded"):TEXT("Guarded")):
            Result==TEXT("dodge")?TEXT("Dodged"):Result==TEXT("clear")?TEXT("Clear of the swing"):TEXT("Hit");
        Accent=Result==TEXT("hit")?Warning:Result==TEXT("perfect")?Lit:Jade;
        Help=Result==TEXT("hit")?(Overhead || AimOnly?TEXT("Dodge as the staff falls or move outside its reach."):
            TEXT("Face the post and guard before the arm reaches you.")):
            TEXT("Strike back now or step away to rest.");
    }
    else if (Post->Action==TEXT("staggered"))
    {
        Heading=TEXT("The staff is down");
        Help=TEXT("Strike while the post recovers.");
    }
    else
    {
        Heading=Dist(Me,*Post)>2.55f+Me.Radius?TEXT("Step closer to resume"):TEXT("Watch the arm");
        Help=AimOnly?TEXT("Dodge both the ivory sweep and the red slam."):
            TEXT("Guard the ivory sweep. Dodge the red slam.");
    }
    const bool Compact=Recent && !Winding && !InFlight && D.DefenceResult!=TEXT("hit");
    const Box R=Compact?Box{790,Screen.B()-80,340,55}:Box{681,Screen.B()-118,558,94};
    Fill(R,Ink(0x0D0B0A,.89f));
    Label(Heading,960,R.Y+29,27,Accent,Strong,Mid,R.W-32);
    if (!Compact) Label(Help,960,R.Y+64,21,Parchment,Read,Mid,R.W-32);
    Line(R.X+12,R.B(),R.R()-12,R.B(),Bronze,2);
    if (Winding)
        Line(R.X+12,R.B(),R.X+12+(R.W-24)*Ratio(Post->Windup-Age,Post->Windup),R.B(),Accent,4);
}

void FVigilMenus::NoonHint(const FVigilBody& Me,const VigilNoon::FLayout& Noon,int32 JamRemaining)
{
    // Anyone may use any crescent. The teeth report the best progress
    // across the party, while the instruction follows this fighter's feet.
    bool Shaded=false;
    const FVector Feet=Me.World();
    for (int32 I=0;I<Noon.Count;++I)
    {
        const auto& Dial=Noon.Dials[I];
        const float X=float((Dial.D.Y-Feet.Y)*.01), Z=float((Feet.X-Dial.D.X)*.01);
        if (VigilHour::Shadow(X,Z,Dial.Angle)) Shaded=true;
    }
    // The dials disappear on success. Reuse the same corner for the entire
    // three-second opening, ending early if someone executes the boss.
    const bool Stopped=JamRemaining>0;
    const auto* Leader=Stopped?nullptr:&Noon.Dials[Noon.BestIndex];
    const bool Held=Noon.Best==15;
    // Each tooth covers two ticks. Allow a hidden odd tick before
    // advising a late fighter to seek cover instead of a perfect stop.
    const bool Late=Leader && VigilHour::Release-Leader->Age+Noon.Best*2<VigilHour::Hold-1;
    const TCHAR* Title=Stopped?TEXT("Clock stopped"):Held?TEXT("Clock held"):Late?TEXT("Avoid the flash"):
        Shaded?TEXT("Stand still"):TEXT("Find the crescent");
    const TCHAR* Advice=Stopped?TEXT("Strike before the clock restarts."):Late?TEXT("Stay in the shade or leave the dial."):
        Held && !Shaded?TEXT("One fighter must stay still until the last star."):
        Shaded?TEXT("Hold until the last star goes out."):
        TEXT("Stand still in the shade until the last star.");
    // Leave the feet, stars and both hands of the clock visible. Try the
    // empty corner first and move only if a projected marker is there.
    const float W=FMath::Min(489.f,655.f-Screen.X);
    Box R{Screen.X+38,Screen.Y+31,W,102};
    const auto Free=[&](Box Test){
        return !Occupied.ContainsByPredicate([Test](Box Other){ return Test.Intersects(Other); });
    };
    if (!Free(R))
    {
        const Box LeftSlot{R.X,Screen.Y+157,W,102},RightSlot{Screen.R()-W-38,Screen.Y+184,W,102};
        if (Free(LeftSlot)) R=LeftSlot;
        else if (Free(RightSlot)) R=RightSlot;
        else return;
    }
    Occupied.Add(R.Pad(9));
    Fill(R,Ink(0x100D13,.91f));
    Line(R.X,R.Y,R.R(),R.Y,Alpha(Bronze,.86f),1);
    Badge(TEXT("i_trial_hour"),R.X+45,R.Y+43,30);
    Label(Title,R.X+89,R.Y+27,27,Lit,Name,Left,W-209);
    const FString Count=Stopped?FString::Printf(TEXT("%.1f s"),FMath::DivideAndRoundUp(JamRemaining,6)*.1):
        Num(Leader->Stars)+(Leader->Stars==1?TEXT(" star"):TEXT(" stars"));
    Label(Count,R.R()-19,R.Y+28,21,Leaf,Strong,Right,90);
    Label(Advice,R.X+89,R.Y+62,21,Paper,Read,Left,W-105);
    const float Gap=4,Step=(W-34+Gap)/15.f;
    const int32 Teeth=Stopped?FMath::DivideAndRoundUp(JamRemaining*15,VigilHour::JamTicks):Noon.Best;
    if (Review && Review->bAccess && Stopped) Review->JamReadout=Teeth;
    for (int32 I=0;I<15;++I)
        Fill({R.X+17+I*Step,R.B()-14,Step-Gap,5},
             I<Teeth?(Stopped || Held?Lit:Gold):Ink(0x665144,.78f));
}

void FVigilMenus::NameMarker(const FVector& Point,bool Lamp,FVector2D& Marked)
{
    // Match the object named in the instruction. A destination keeps a
    // round seal to distinguish it from incoming blows.
    const auto& D=Frame();
    FVector2D HitPoint=FVector2D::ZeroVector;
    const bool Projected=Project(Point,HitPoint);
    const bool Visible=Projected && Screen.Pad(-22).Contains(float(HitPoint.X),float(HitPoint.Y));
    const float RX=Lamp?19.f:32.f,RY=Lamp?24.f:43.f;
    const Box Glow{float(HitPoint.X)-RX,float(HitPoint.Y)-RY,2*RX,2*RY};
    const bool Covered=Projected && RescuePanels.ContainsByPredicate([Glow](Box PanelBox){return Glow.Intersects(PanelBox);});
    if (Visible && !Covered && !VigilArena::Blocked(D,float(-.01*D.Camera.Y),float(.01*D.Camera.X),
        float(-.01*Point.Y),float(.01*Point.X))) return;
    // The runner can pass a lamp that is still in front of their trailing
    // camera. Aim from the fighter, so "behind you" points down in that case.
    const auto* Runner=D.Local();
    const FVector Ray=FRotator(0,D.View.Yaw,0).UnrotateVector(Point-(Runner?Runner->World():D.Camera));
    FVector2D Direction=FVector2D(Ray.Y,-Ray.X).GetSafeNormal();
    if (Direction.IsNearlyZero()) Direction=FVector2D(0,-1);
    // A nearby bearing already gives the right route. Avoid stacking two
    // arrows for a pair of lamps less than fifteen degrees apart.
    const bool Second=!Marked.IsNearlyZero();
    if (Second && (Direction-Marked).SizeSquared()<.06814835) return;
    FVector2D Side(-Direction.Y,Direction.X);
    const double Den=FMath::Max(FMath::Abs(Direction.X)/(Screen.W*.5-58.),FMath::Abs(Direction.Y)/(Screen.H*.5-58.));
    const FVector2D Anchor=FVector2D(960,540)+Direction/Den;
    const Box Safe=Screen.Pad(-48.f);
    FVector2D Mark=Anchor;
    const auto Free=[&](FVector2D P)
    {
        const float X=float(P.X),Y=float(P.Y);
        if (!Safe.Contains(X,Y)) return false;
        const Box Bounds{X-46,Y-46,92,92};
        return !Occupied.ContainsByPredicate([&](Box Other){return Bounds.Intersects(Other);});
    };
    bool Found=false;
    if (Covered)
    {
        // Stay by the covered flame. Search outward from its projection,
        // preferring the same column directly below the boss strip.
        const FVector2D Offsets[]={{0,1},{0,-1},{1,0},{-1,0},
            {.707,.707},{-.707,.707},{.707,-.707},{-.707,-.707}};
        for (int32 RadiusPx=72;RadiusPx<=504 && !Found;RadiusPx+=18)
            for (const FVector2D& Offset:Offsets)
            {
                const FVector2D Candidate=HitPoint+Offset*RadiusPx;
                if (Free(Candidate)) { Mark=Candidate; Found=true; break; }
            }
    }
    for (int32 Step=0;Step<=7 && !Found;++Step)
        for (const float Offset:{0.f,-57.f,57.f,-115.f,115.f})
        {
            Mark=Anchor-Direction*(Step*42.f)+Side*Offset;
            if (Free(Mark)) { Found=true; break; }
        }
    if (!Found)
    {
        // A full party and the corner card can fill an entire side. Search
        // the next free part of the rim without changing the arrow's angle.
        double Best=1.e30;
        const auto TryRim=[&](double X,double Y)
        {
            const FVector2D P(X,Y);
            const double Distance=(P-Anchor).SizeSquared();
            if (Distance<Best && Free(P)) { Mark=P; Best=Distance; Found=true; }
        };
        for (float Inset:{58.f,120.f,182.f})
        {
            const Box Rim=Screen.Pad(-Inset);
            for (float X=Rim.X;X<=Rim.R();X+=40) { TryRim(X,Rim.Y); TryRim(X,Rim.B()); }
            for (float Y=Rim.Y;Y<=Rim.B();Y+=40) { TryRim(Rim.X,Y); TryRim(Rim.R(),Y); }
        }
    }
    if (!Found) return;
    Marked=Direction;
    if (Covered)
    {
        Direction=(HitPoint-Mark).GetSafeNormal();
        Side=FVector2D(-Direction.Y,Direction.X);
    }
    const float X=float(Mark.X),Y=float(Mark.Y);
    Occupied.Add({X-46,Y-46,92,92});
    Image(TEXT("g_halo"),{X-56,Y-56,112,112},Alpha(Shadow,.89f));
    const float Radius=Second?21.f:25.f;
    Badge(Lamp?TEXT("i_lamp"):TEXT("i_flame"),X,Y,Radius-2);
    Arc(X,Y,Radius,1,Shadow,5);
    Arc(X,Y,Radius,1,Lit,1.8f);
    const FVector2D Tip=Mark+Direction*(Radius+16),Stem=Mark+Direction*(Radius-1);
    const auto Pointer=[&](Color Tint,float Weight)
    {
        Line(float(Stem.X),float(Stem.Y),float(Tip.X),float(Tip.Y),Tint,Weight);
        for (double Wing:{-1.,1.})
        {
            const FVector2D End=Tip-Direction*11+Side*(Wing*9);
            Line(float(Tip.X),float(Tip.Y),float(End.X),float(End.Y),Tint,Weight);
        }
    };
    Pointer(Shadow,8);
    Pointer(Lit,4);
}

void FVigilMenus::NameHint(const FVigilBody& Me,const FVigilBody& Keeper)
{
    const auto& D=Frame();
    const auto* V=VigilKeeper::NameField(D);
    const bool Carrying=V && V->Kind==TEXT("carried_name");
    const bool Mine=Carrying && V->By==Me.Id;
    const bool Falling=V && !Carrying && D.Tick<V->Start;
    const bool Dropped=V && !Carrying && V->Warn==V->Start;
    const auto* Carrier=Carrying?D.Find(V->By):nullptr;
    const uint16 Locked=VigilKeeper::LockedLamps(D);
    const bool Pair=(Locked&(Locked-1))!=0;
    const bool Choosing=RescueSlot==INDEX_NONE;
    // Keep the shoulder, white flame and the vertical line of smoke visible
    // when selecting a corner. Never put instructions across the arena.
    TArray<Box,TInlineAllocator<4>> Clear;
    for (int32 I=0;Choosing && I<int32(UE_ARRAY_COUNT(VigilKeeper::Lamps));++I)
    {
        if (!(Locked&(1<<I))) continue;
        const auto& Lamp=VigilKeeper::Lamps[I];
        FVector2D A,B;
        if (!PC.ProjectWorldLocationToScreen(Vigil::World(Lamp.X,Lamp.Z,VigilKeeper::Surface(D)),A,true) ||
            !PC.ProjectWorldLocationToScreen(Vigil::World(Lamp.X,Lamp.Z,VigilKeeper::Wick),B,true)) continue;
        Clear.Add({float((FMath::Min(A.X,B.X)-X0)/Scale)-26,float((FMath::Min(A.Y,B.Y)-Y0)/Scale)-12,
            float(FMath::Abs(A.X-B.X)/Scale)+52,float(FMath::Abs(A.Y-B.Y)/Scale)+24});
    }
    FVector2D Chest;
    if (Choosing && Project(Me.World(1.25f),Chest)) Clear.Add({float(Chest.X)-71,float(Chest.Y)-58,142,116});
    FVector Goal=FVector::ZeroVector;
    bool HasGoal=false;
    if (Mine)
    {
        Goal=Vigil::World(V->Tx,V->Tz,VigilKeeper::Surface(D)+.72f);
        HasGoal=true;
    }
    else if (V && !Carrying)
    {
        float X=0,Z=0,Y=0;
        HasGoal=VigilKeeper::GazePoint(D,Keeper,X,Z,Y);
        Goal=Vigil::World(X,Z,Y);
    }
    FVector2D Flame=FVector2D::ZeroVector;
    const bool InView=HasGoal && Project(Goal,Flame);
    if (InView) Clear.Add({float(Flame.X)-38,float(Flame.Y)-49,76,98});
    const FString Heading=Mine?FString(TEXT("Return the name")):
        Carrying?FString(TEXT("Name in hand")):Dropped?FString(TEXT("Catch it again")):
        !V?FString(TEXT("A lamp goes dark")):Falling?FString(TEXT("Follow the flame")):FString(TEXT("Catch the name"));
    const FString Advice=Mine?FString(Pair?TEXT("Run under either smoking lamp."):TEXT("Run under the smoking lamp.")):
        Carrying?(Carrier?Carrier->Name+TEXT(" carries the flame."):FString(TEXT("Protect the carrier."))):
        !V?FString(TEXT("Watch for the falling flame.")):
        Falling?FString(TEXT("Catch it when it lands.")):FString(TEXT("Walk through the white flame."));
    constexpr float W=462.f, H=92.f;
    const float L=Screen.X+40,R=Screen.R()-W-40;
    const Box Placements[]={{L,Screen.Y+(Screen.W>=1864?30.f:153.f),W,H},{L,Screen.Y+153,W,H},{R,Screen.Y+209,W,H},
        {L,Screen.Y+262,W,H},{R,Screen.Y+319,W,H}};
    // Use one corner for the whole rescue. Crossing the smoke, catching a
    // name, dropping it or losing a second lamp must never move the text.
    if (Choosing)
    {
        for (int32 I=0;I<int32(UE_ARRAY_COUNT(Placements));++I)
        {
            const auto Touches=[&](Box Other){return Placements[I].Pad(6).Intersects(Other);};
            if (Occupied.ContainsByPredicate(Touches)) continue;
            if (RescueSlot==INDEX_NONE) RescueSlot=I;
            if (!Clear.ContainsByPredicate(Touches)) { RescueSlot=I; break; }
        }
        if (RescueSlot==INDEX_NONE) RescueSlot=1;
    }
    {
        const Box& Card=Placements[RescueSlot];
        RescuePanels.Add(Card);
        Occupied.Add(Card.Pad(8));
        Fill(Card,Ink(0x0C1517,.93f));
        Line(Card.X,Card.Y,Card.R(),Card.Y,Alpha(Bronze,.91f),1);
        Badge(!V || Carrying?TEXT("i_lamp"):TEXT("i_flame"),Card.X+41,Card.Y+44,27);
        Label(Heading,Card.X+82,Card.Y+27,27,Lit,Name,Left,W-171);
        Label(Advice,Card.X+82,Card.Y+61,21,Paper,Read,Left,W-98);
        if (V)
        {
            const int32 Ticks=FMath::Max(0,V->Until-D.Tick);
            const Color Sand=Ticks<=Vigil::Rate?Gold:Lapis;
            Label(Num(FMath::DivideAndRoundUp(Ticks,Vigil::Rate))+TEXT(" s"),
                Card.R()-19,Card.Y+27,22,Sand,Strong,Right,66);
            // Each division is exactly one second. A rescue after a drop
            // keeps its original deadline and must not refill this bar.
            constexpr int32 Sections=(VigilKeeper::Carry+VigilKeeper::CornerGrace+Vigil::Rate-1)/Vigil::Rate;
            constexpr float Step=(W-16)/Sections;
            for (int32 I=0;I<Sections;++I)
            {
                const Box BarPart{Card.X+10+I*Step,Card.B()-8,Step-4,4};
                const float Fraction=FMath::Clamp(float(Ticks-I*Vigil::Rate)/Vigil::Rate,0.f,1.f);
                Fill(BarPart,Ink(0x665144,.72f));
                if (Fraction>0) Fill({BarPart.X,BarPart.Y,BarPart.W*Fraction,BarPart.H},Sand);
            }
        }
    }
    FVector2D Marked=FVector2D::ZeroVector;
    if (HasGoal) NameMarker(Goal,Mine,Marked);
    if (Mine && Pair)
    {
        // Tx/Tz is the simulation's preferred return point. The carrier may
        // use the other locked lamp too. Show it only if it cannot be seen.
        for (int32 I=0;I<int32(UE_ARRAY_COUNT(VigilKeeper::Lamps));++I)
        {
            if (!(Locked&(1<<I))) continue;
            const auto& Other=VigilKeeper::Lamps[I];
            if (FMath::Abs(Other.X-V->Tx)<.05f && FMath::Abs(Other.Z-V->Tz)<.05f) continue;
            const FVector Alternate=Vigil::World(Other.X,Other.Z,VigilKeeper::Surface(D)+.72f);
            NameMarker(Alternate,true,Marked);
            break;
        }
    }
    if (InView) Occupied.Add(Clear.Last());
}

void FVigilMenus::ReserveBossHeads(const VigilNoon::FLayout& Noon)
{
    const auto& D=Frame();
    const FVector RightAxis=D.View.RotateVector(FVector::RightVector);
    const FVector UpAxis=D.View.RotateVector(FVector::UpVector);
    // Project an upright, camera-facing rectangle in world centimetres. A
    // distant crown needs only a small clearance. A nearby giant needs more.
    const auto Reserve=[&](const FVector& Point,float HalfWidth,float HalfHeight)
    {
        const FVector Extent=RightAxis*HalfWidth+UpAxis*HalfHeight;
        FVector2D A,B;
        if (!PC.ProjectWorldLocationToScreen(Point-Extent,A,true) ||
            !PC.ProjectWorldLocationToScreen(Point+Extent,B,true)) return;
        const Box Bounds{float((A.X-X0)/Scale),float((B.Y-Y0)/Scale),float((B.X-A.X)/Scale),float((A.Y-B.Y)/Scale)};
        if (Screen.Intersects(Bounds)) Occupied.Add(Bounds.Pad(7));
    };
    for (int32 I=0;I<Noon.Count;++I)
    {
        const auto& Dial=Noon.Dials[I];
        // The rendered tide can trail the target by up to 13 cm.
        Reserve(Dial.Hint,Dial.HintRadius,Dial.HintRadius+13.f);
        Reserve(Dial.G,48.f,38.f);
    }
    for (const auto& B:D.Bodies)
    {
        // Give all three Empresses exactly the same clearance, even when
        // enemy health bars are hidden. A name must not expose a decoy.
        if (!B.Live() || B.Action==TEXT("spawn") || B.Kind==TEXT("practice_post")) continue;
        FVector Head;
        const bool Tracked=PC.ActorSocket(B.Id,TEXT("head"),Head) && !Head.ContainsNaN();
        if (B.Kind==TEXT("bellfounder"))
        {
            FVector Mallet;
            if (PC.ActorSocket(B.Id,TEXT("mallet_head"),Mallet) && !Mallet.ContainsNaN())
                Reserve(Mallet,42.f,42.f);
        }
        if (!B.IsBoss())
        {
            // Stagger can lower a helmet through the projected height of a
            // neighbour's nameplate. Protect animated heads in the crowd too.
            if (!Tracked) Head=B.World(FMath::Max(.25f,B.Height-.22f));
            Reserve(Head,24.f,22.f);
            continue;
        }
        if (B.Kind==TEXT("horologist"))
        {
            Reserve(Tracked?Head:B.World(2.52f),52.f,50.f);
            FVector Sun,Moon,Needle;
            if (PC.ActorSocket(B.Id,TEXT("sun"),Sun) && !Sun.ContainsNaN()) Reserve(Sun,37.f,37.f);
            else Reserve(B.World(3.15f),104.f,103.f);
            if (PC.ActorSocket(B.Id,TEXT("moon"),Moon) && !Moon.ContainsNaN()) Reserve(Moon,34.f,34.f);
            if ((B.Action==TEXT("hour_sweep") || B.Action==TEXT("hour_return") || B.Action==TEXT("hour_sight")) &&
                PC.ActorSocket(B.Id,TEXT("needle"),Needle) && !Needle.ContainsNaN())
                Reserve(Needle,33.f,29.f);
            continue;
        }
        if (B.Kind==TEXT("quadriga"))
        {
            // The group socket follows the moving chest. Apply the four
            // bridle offsets from the model and skip the severed branches.
            const float U=FMath::Sin(B.Yaw),V=FMath::Cos(B.Yaw);
            const bool Free=FMath::CountBits(uint32(B.Variant&15))>=3;
            const bool Low=B.Action==TEXT("staggered") || B.Action==TEXT("chariot_charge");
            const float S=Free?.8f:1.f;
            if (!Tracked) Head=B.World(3.85f*S)+Vigil::World(2.024f*U*S,2.024f*V*S);
            for (int32 I=0;I<4;++I)
            {
                if (B.Variant&(1<<I)) continue;
                const bool Outer=I<2;
                const float X=(I&1?1.f:-1.f)*(Free?.08f:Outer?1.29f:.32f)*S;
                const float Z=(.15f+(Low?.23f:0.f))*S;
                const float Y=((Outer?-.48f:-.04f)-(Low?.26f:0.f))*S;
                Reserve(Head+Vigil::World(V*X+U*Z,V*Z-U*X,Y),(Outer?69.f:57.f)*S,91.f*S);
            }
            continue;
        }
        const bool Warden=B.Kind==TEXT("chain_warden"),Founder=B.Kind==TEXT("bellfounder");
        const bool Echo=B.Kind==TEXT("echo");
        if (!Tracked) Head=B.World(B.Height-(Warden?.99f:Founder?.77f:Echo?.18f:.4f));
        const float Lift=Warden?21.f:Founder?17.f:Echo?0.f:4.f;
        Reserve(Head+FVector(0,0,Lift),Warden?74.f:Founder?65.f:Echo?33.f:50.f,
            Warden?79.f:Founder?70.f:Echo?34.f:53.f);
        if (Founder && B.Action==TEXT("foundry_echo") && D.Tick<B.ActionTick+B.Windup)
        {
            FVector Rim;
            if (!PC.ActorSocket(B.Id,TEXT("rim"),Rim) || Rim.ContainsNaN()) Rim=B.World(1.30f);
            Reserve(Rim,126.f,39.f);
        }
        // The opening follows the raised oar. Keep damage numbers and ally
        // labels off both the blade and the pennant above it during the tell.
        if (B.Kind==TEXT("sounder") && D.Tick<B.ActionTick+B.Windup &&
            (B.Action==TEXT("sounder_port") || B.Action==TEXT("sounder_starboard")))
        {
            const bool Port=B.Action==TEXT("sounder_port");
            FVector Pennant,Blade;
            if (PC.ActorSocket(B.Id,Port?TEXT("vaneL"):TEXT("vaneR"),Pennant) && !Pennant.ContainsNaN())
                Reserve(Pennant,45.f,52.f);
            if (PC.ActorSocket(B.Id,Port?TEXT("bladeL"):TEXT("bladeR"),Blade) && !Blade.ContainsNaN())
                Reserve(Blade,41.f,53.f);
        }
    }
}

bool FVigilMenus::BossPlate()
{
    const auto& D=Frame();
    const bool Accessible=Profile.Settings.bColourBlind;
    const Color HP=Accessible?Ink(0xF8A753):Ink(0xD14C3E);
    const FVigilBody* Boss=MainBoss(D);
    if (Boss && Profile.Settings.bEnemyBars && D.Phase==TEXT("wave"))
    {
        // Shared boss strip only. No individual bars or target labels disclose
        // which member of the Empress triptych is the original.
        const bool Multiple=Boss->Kind==TEXT("echo") && EchoIds.Num()>1;
        const bool Foundry=Boss->Kind==TEXT("bellfounder");
        const int32 Members=Multiple?EchoIds.Num():1;
        const float W=FMath::Clamp(Screen.W-800.f,596.f,796.f);
        const float Top=Screen.Y+(Foundry?26.f:38.f),L=960-W*.5f;
        const float Y=Top+(Multiple?69.f:Foundry?25.f:32.f);
        const float Cell=(W-(Members-1)*16)/Members;
        Image(TEXT("g_halo"),{L-137,Screen.Y-117,W+274,Multiple?375.f:309.f},Ink(0x0D0807,.85f));
        const FString Stage=(D.Practice.IsNone()?FString(TEXT("Watch ")):FString(TEXT("Practice   ")))+Roman(D.Watch);
        const FString BossState=Multiple || D.EnemiesLeft>1 ? Num(FMath::Max(1,D.EnemiesLeft))+TEXT(" left") :
            Boss->Phases>1?TEXT("Phase ")+Roman(FMath::Clamp(Boss->Phase,1,Boss->Phases)):Human(D.Difficulty);
        const float Side=FMath::Min(150.f,W*.185f);
        Caps(Stage,L+15,Top+1,Side,Left,Leaf,17,1.6f);
        Caps(BossState,L+W-15,Top+1,Side,Right,Leaf,17,1.6f);
        Gem(L+Side+29,Top,4,Gold); Gem(L+W-Side-29,Top,4,Gold);
        Label(Human(Boss->Kind),960,Top,Foundry?31:35,Lit,Name,Mid,W-2*Side-92,0,true);
        // Echoes are separate bosses. Keep each segment in its original place
        // after a kill, even after that actor has left the server snapshot.
        for (int32 J=0;J<Members;++J)
        {
            const FVigilBody* Part=Multiple?D.Find(EchoIds[J]):Boss;
            const float X=L+J*(Cell+16);
            if (!Part || Part->Hp<=0)
            {
                Bar({X,Y,Cell,15},0,HP,0,TEXT("f_boss"));
                Badge(TEXT("i_check"),X+Cell*.5f,Y-26,14);
                continue;
            }
            if (Multiple)
            {
                Badge(Seal(Part->EchoOf),X+20,Y-29,17);
                Label(Human(Part->EchoOf),X+45,Y-29,21,Part->Id==D.LockId?Lit:Paper,Strong,Left,Cell-51,0,true);
                if (Part->Id==D.LockId) Gem(X-9,Y+7,6,Lit);
            }
            Bar({X,Y,Cell,15},Ratio(Part->Hp,Part->MaxHp),HP,Ghost(*Part,D.Tick),TEXT("f_boss"));
            for (int32 I=1;I<Part->Phases;++I)
            {
                const float Mark=X+Cell*(I==1?.5f:.2f);
                Gem(Mark,Y+8,8,Shadow); Gem(Mark,Y+8,5,Leaf);
            }
            Bar({X+12,Y+(Foundry?23.f:27.f),Cell-24,Part->Action==TEXT("staggered")?9.f:6.f},StaggerLevel(*Part,D.Tick),Gold);
        }
        Occupied.Add({L-24,Screen.Y,W+48,Y-Screen.Y+49.f});
        return true;
    }
    return false;
}

void FVigilMenus::Combatants(const FVigilBody& Me)
{
    const auto& D=Frame();
    const Color HP=Profile.Settings.bColourBlind?Ink(0xF8A753):Ink(0xD14C3E);

    // Protect rescues before assigning space to ordinary enemy bars, even
    // when the player has disabled enemy health in display settings.
    Party(Me);
    struct FRail { const FVigilBody* Actor; float X,Y,Prior; int32 Rank; };
    TArray<FRail,TInlineAllocator<28>> Rails;
    if (!Profile.Settings.bEnemyBars) return;
    for (const FVigilBody& B:D.Bodies)
    {
        if (B.IsHero() || B.IsBoss() || !B.Live() || B.Action==TEXT("spawn") || B.Kind==TEXT("practice_post")) continue;
        const bool Locked=B.Id==D.LockId;
        if (!Locked && B.Hp>=B.MaxHp && !B.Stagger && B.Conditions==0) continue;
        FVector2D Pos;
        if (!Project(B.World(B.Height+.22f),Pos)) continue;
        const float Prior=Ghost(B,D.Tick);
        const FBar* Log=Bars.Find(B.Id);
        const int32 Rank=Locked?100000:B.Action==TEXT("staggered")?10000:Log?Log->Hit-D.Tick:-10000;
        Rails.Add({&B,float(Pos.X),float(Pos.Y),Prior,Rank});
    }
    Rails.Sort([](const FRail& A,const FRail& B){ return A.Rank==B.Rank ? A.Actor->Id<B.Actor->Id : A.Rank>B.Rank; });
    bool PromptShown=false;
    for (const FRail& Rail:Rails)
    {
        const FVigilBody& B=*Rail.Actor;
        const bool Locked=B.Id==D.LockId, Stunned=B.Action==TEXT("staggered");
        const bool CanFinish=Stunned && !PromptShown && D.LocalId==Me.Id && VigilCombat::CanExecute(D,Me,B);
        const bool ShowText=CanFinish || (Stunned && Locked);
        const float WidthBar=Locked?156.f:119.f;
        // A remapped execution prompt is often wider than the health bar.
        // Reserve the full line so names and damage cannot draw through it.
        const float Footprint=CanFinish?219.f:WidthBar;
        const float Inset=FMath::Max(105.f,Footprint*.5f+12);
        const float X=FMath::Clamp(Rail.X,Screen.X+Inset,Screen.R()-Inset);
        const float Above=ShowText || (!Stunned && B.Conditions)?38.f:6.f;
        float Y=FMath::Clamp(Rail.Y,Screen.Y+48,Screen.B()-33);
        bool Placed=false;
        for (int32 Try=0;Try<=(Locked || Stunned?3:0) && Y>=Screen.Y+Above;++Try,Y-=19.f)
        {
            const Box Bounds{X-Footprint/2-9,Y-Above,Footprint+18,Above+23};
            if (Occupied.ContainsByPredicate([Bounds](Box Other){return Bounds.Intersects(Other);})) continue;
            Occupied.Add(Bounds);
            Placed=true;
            break;
        }
        if (!Placed) continue;
        Bar({X-WidthBar/2,Y,WidthBar,Locked?9.f:7.f},Ratio(B.Hp,B.MaxHp),HP,Rail.Prior);
        if (B.Stagger>0 || Locked || Stunned) Bar({X-WidthBar/2,Y+13,WidthBar,Stunned?6.f:3.5f},StaggerLevel(B,D.Tick),Gold);
        if (Locked) { Gem(X-WidthBar/2-11,Y+4,6,Gold); Gem(X+WidthBar/2+11,Y+4,6,Gold); }
        if (ShowText)
        {
            PromptShown|=CanFinish;
            Label(CanFinish?ExecutionHint(Me):FString(TEXT("Staggered")),
                X,Y-24,20,Lit,Strong,Mid,219,0,true);
        }
        else if (!Stunned)
        {
            int32 At=0;
            for (int32 Flag:{8,9,10,11,0,2,3,1})
                if ((B.Conditions&(1<<Flag))!=0 && At<4)
                    Badge(Conditions[Flag],X-WidthBar*.5f+13+At++*24,Y-18,12);
        }
    }
}

void FVigilMenus::Feedback()
{
    const bool Reduced=Profile.Settings.bReducedMotion;
    const int32 Tick=Frame().Tick;
    // One ordinary readout per foe. On a boss, leave room for the party's
    // smaller combined total. Newest hits and our own get the first claim.
    TArray<int32,TInlineAllocator<8>> LocalTargets,AllyTargets;
    for (int32 Pass=0;Pass<2;++Pass)
    for (int32 Ndx=Numbers.Num()-1;Ndx>=0;--Ndx)
    {
        FNumber& Number=Numbers[Ndx];
        if (Number.bAlly!=(Pass==1)) continue;
        const float Age=FMath::Max(0,Tick-Number.Tick)/Number.Life;
        if (Age>=1) continue;
        const FVigilBody* Victim=Number.Target>0?Frame().Find(Number.Target):nullptr;
        const bool Outgoing=Number.Target>0 && !Number.bHeal && (!Victim || !Victim->IsHero());
        auto& Drawn=Number.bAlly?AllyTargets:LocalTargets;
        if (Outgoing && (Drawn.Contains(Number.Target) || Drawn.Num()>=(Number.bAlly?3:5) ||
            (Number.bAlly && LocalTargets.Contains(Number.Target) && (!Victim || !Victim->IsBoss())))) continue;
        if (!Number.bPlaced || !Reduced)
        {
            FVector2D Start;
            if (!Project(Number.Anchor,Start)) continue;
            Number.Point=Start; Number.bPlaced=true;
        }
        const float A=FMath::Clamp((1-Age)*3.2f,0.f,1.f)*(Number.bAlly?.81f:1.f);
        const float Motion=Reduced?0.f:Age*(2-Age);
        const float P=Reduced || Number.bAlly?0.f:FMath::Max(0.f,1-Age*5.f);
        const float Size=Number.Size*(1.f+.18f*P);
        const float W=Width(Number.Value,Size,Figure)+14,H=Size*1.04f+5;
        const float X=float(Number.Point.X)+Number.DX*(.54f+.75f*Motion);
        const float Y=float(Number.Point.Y)+Number.DY*Motion-22;
        const float Gap=Number.DX>0?1.f:-1.f;
        bool Placed=false;
        Box Chosen;
        // Try the previous lane first. Expired neighbours must not cause a
        // live number to snap back over the player or jump between columns.
        const int32 Lanes=Number.bAlly?13:25;
        for (int32 Attempt=-1;Attempt<Lanes;++Attempt)
        {
            const int32 I=Attempt<0?Number.Lane:Attempt;
            if (I<0 || (Attempt>=0 && I==Number.Lane)) continue;
            const int32 Col=I==0?0:(I%3==1?1:I%3==2?-1:0);
            const int32 Row=I==0?0:(I+2)/3;
            const float Offset=Col*Gap*(W*.56f+44)*(1+(Row/3)*.6f);
            const float Rise=Row==0?0.f:(Row%2 ? -1.f:1.f)*(Row/2+1)*H*.82f;
            Box R{X+Offset-W*.5f,Y+Rise-H*.5f,W,H};
            R.X=FMath::Clamp(R.X,Screen.X+10,Screen.R()-R.W-10);
            R.Y=FMath::Clamp(R.Y,Screen.Y+15,Screen.B()-R.H-10);
            if (Occupied.ContainsByPredicate([R](Box Other){return Other.Intersects(R);})) continue;
            Chosen=R; Number.Lane=I; Placed=true; break;
        }
        if (!Placed)
        {
            // Never pile multiple labels onto the reticle. A burst may make
            // a total briefly disappear until a neighbouring value fades.
            continue;
        }
        Occupied.Add(Chosen);
        if (Outgoing) Drawn.Add(Number.Target);
        if (Number.bStamp && !Number.bAlly)
        {
            Image(TEXT("g_halo"),Chosen.Pad(36),Ink(0x9D5309,.57f*A));
            Gem(Chosen.X-6,Chosen.CY(),6,Alpha(Gold,A)); Gem(Chosen.R()+6,Chosen.CY(),6,Alpha(Gold,A));
        }
        Label(Number.Value,Chosen.CX(),Chosen.CY(),Size,Alpha(Number.Color,A),Figure,Mid,W,0,true);
    }
}


void FVigilMenus::Needle(FVector2D Centre,FVector2D Dir,float Radius,Color BrightHalf,Color Shade)
{
    // Two enamel facets and a dark rim keep both the large shafted arrow
    // and the small party compass legible against bright stone or a flame.
    const FVector2D Side(-Dir.Y,Dir.X);
    const FVector2D Origin(X0+Centre.X*Scale,Y0+Centre.Y*Scale);
    FCanvasTriangleItem Head(FVector2D::ZeroVector,FVector2D::ZeroVector,FVector2D::ZeroVector,GWhiteTexture);
    Head.TriangleList.Reset(4);
    Head.BlendMode=SE_BLEND_Translucent;
    const auto Facet=[&](float R,float Hand,Color Tone)
    {
        const float K=R*Scale;
        FCanvasUVTri& Wing=Head.TriangleList.AddDefaulted_GetRef();
        Wing.V0_Pos=Origin+Dir*K;
        Wing.V1_Pos=Origin-Dir*(.23*K);
        Wing.V2_Pos=Origin-Dir*(.64*K)+Side*(.71*K*Hand);
        Wing.V0_UV=Wing.V1_UV=Wing.V2_UV=FVector2D::ZeroVector;
        Wing.V0_Color=Wing.V1_Color=Wing.V2_Color=Tone;
    };
    Facet(Radius+3,-1,Shadow);
    Facet(Radius+3,1,Shadow);
    Facet(Radius,-1,BrightHalf);
    Facet(Radius,1,Shade);
    Canvas->DrawItem(Head);
}

void FVigilMenus::Threats(const FVigilBody& Me)
{
    if (!Me.Live()) return;
    const auto& D=Frame();
    const bool Accessible=Profile.Settings.bColourBlind;
    TArray<FVector2D,TInlineAllocator<16>> Markers;
    const auto Mark=[&](const FVector& Origin,bool Red,int32 LeftTicks,int32 Duration,bool Arrow)
    {
        FVector2D Projected;
        if (Project(Origin,Projected) && (Arrow || Screen.Pad(-18).Contains(float(Projected.X),float(Projected.Y)))) return;
        const FVector2D Dir=GroundDirection(D,Me,Origin);
        if (Dir.IsNearlyZero()) return;
        const FVector2D SideDir(-Dir.Y,Dir.X);
        const auto AtEdge=[&](float MarginY)
        {
            const double A=Screen.W*.5-58.,B=Screen.H*.5-MarginY;
            const double Den=FMath::Max(FMath::Abs(Dir.X)/A,FMath::Abs(Dir.Y)/B);
            return FVector2D(960,540)+Dir/Den;
        };
        FVector2D Point=AtEdge(69);
        // Preserve the attack bearing while moving its marker inwards past
        // health, abilities, party and boss bars at the edge of the viewport.
        if (Point.X<Screen.X+513 && Point.Y>Screen.B()-258)
            Point=AtEdge(275);
        if (Point.X>Screen.R()-447 && Point.Y>Screen.B()-242)
            Point=AtEdge(247);
        if (Point.X>Screen.R()-338 && Point.Y<Screen.Y+145)
            Point=AtEdge(167);
        if (Point.X<Screen.X+386 && Point.Y>Screen.B()-581 && WatchParty>1)
            Point.X=Screen.X+393;
        if (FMath::Abs(Point.X-960)<292 && Point.Y<Screen.Y+148)
            Point=AtEdge(159);
        // Collapse a volley on one bearing into a single mark. Never paint
        // two identical arrows farther and farther down the same trajectory.
        if (Markers.ContainsByPredicate([Point](const FVector2D& V){ return (V-Point).SizeSquared()<2600; })) return;
        const FVector2D Anchor=Point;
        bool Free=false;
        for (int32 Try=0;Try<=9 && !Free;++Try)
        for (const float Offset:{0.f,83.f,-83.f})
        {
            const FVector2D Candidate=Anchor-Dir*(39.f*Try)+SideDir*Offset;
            if (!Screen.Pad(-41).Contains(float(Candidate.X),float(Candidate.Y))) continue;
            const Box Marker{float(Candidate.X)-41,float(Candidate.Y)-41,82,82};
            if (Occupied.ContainsByPredicate([Marker](Box Other){return Marker.Intersects(Other);})) continue;
            Point=Candidate;
            Free=true;
            break;
        }
        if (!Free && Arrow) return;
        Markers.Add(Anchor);
        const float X=float(Point.X),Y=float(Point.Y);
        Occupied.Add({X-41,Y-41,82,82});
        Image(TEXT("g_halo"),{X-68,Y-68,136,136},Alpha(Shadow,.88f));
        if (Arrow)
        {
            const FVector2D Tail=Point-Dir*31;
            const FVector2D Tip=Point+Dir*9;
            Line(float(Tail.X),float(Tail.Y),float(Tip.X),float(Tip.Y),Shadow,9);
            Line(float(Tail.X),float(Tail.Y),float(Tip.X),float(Tip.Y),Paper,4);
            Needle(Tip,Dir,21.f,Lit,Gold);
            if (Review && Review->bAccess) ++Review->ArrowMarks;
            return;
        }
        const Color Threat=Red ? (Accessible?Ink(0xFFD34A):Ink(0xFF5350)) : Lit;
        const float Size=LeftTicks<20?24.f:20.f;
        for (int32 I=0;I<(Red?2:1);++I)
        {
            const FVector2D V=Point+Dir*(13-I*16);
            const FVector2D A=V-Dir*Size+SideDir*Size*.8;
            const FVector2D B=V-Dir*Size-SideDir*Size*.8;
            Line(float(A.X),float(A.Y),float(V.X),float(V.Y),Threat,5);
            Line(float(B.X),float(B.Y),float(V.X),float(V.Y),Threat,5);
        }
        Arc(X,Y,35,1-Ratio(float(LeftTicks),float(Duration)),Threat,2.5f);
    };
    for (const FVigilWarning& W:D.Warnings)
    {
        const int32 LeftTicks=W.Lands-D.Tick;
        if (LeftTicks<0 || LeftTicks>100) continue;
        const FVigilBody* Source=D.Find(W.By);
        const FVector Origin=Source ? Source->World(Source->Height*.65f) : Vigil::World(W.X,W.Z,.6f);
        const float DX=Me.X-W.X,DZ=Me.Z-W.Z;
        const float Forward=FMath::Sin(W.Yaw)*DX+FMath::Cos(W.Yaw)*DZ;
        const float Side=FMath::Abs(FMath::Cos(W.Yaw)*DX-FMath::Sin(W.Yaw)*DZ);
        if (W.Shape==TEXT("line"))
        {
            if (Forward<-1.2f || Forward>W.Length+2.f || Side>W.Width*.5f+1.8f) continue;
        }
        else if (W.Radius>0 && DX*DX+DZ*DZ>FMath::Square(W.Radius+2.2f)) continue;
        Mark(Origin,W.Red,LeftTicks,W.Lands-W.Tick,false);
    }
    for (const FVigilShot& Shot:D.Shots)
        if (ClosePass(Me,Shot)) Mark(Vigil::World(Shot.X,Shot.Z,Shot.Y),false,0,0,true);
}

void FVigilMenus::Party(const FVigilBody& Me)
{
    const auto& D=Frame();
    const bool Playing=Me.Live() && D.LocalId==Me.Id && D.Fighting();
    const int32 Carrier=NameBearer(D);
    // Let the loose name show through the party backing as it falls.
    // Downed allies keep the full contrast of their timer and revive cue.
    FVector2D Spirit=FVector2D::ZeroVector;
    const auto* Loose=D.Keeper && D.Watch==12?VigilKeeper::NameField(D):nullptr;
    const auto* Keeper=Loose && Loose->Kind==TEXT("lost_name")?D.Find(Loose->By):nullptr;
    float NameX=0,NameZ=0,NameY=0;
    const bool Falling=Keeper && VigilKeeper::GazePoint(D,*Keeper,NameX,NameZ,NameY) &&
        Project(Vigil::World(NameX,NameZ,NameY),Spirit);
    bool Helping=false;
    int32 At=0;
    for (const FVigilBody& B:D.Bodies)
    {
        if (!B.IsHero() || B.Id==Me.Id) continue;
        const bool Down=B.DownUntil>D.Tick;
        const float Y=Screen.B()-281-83*At++;
        const float X=Screen.X+53;
        const float Proximity=Falling && !Down?
            FMath::Clamp((76.f-FMath::Abs(float(Spirit.Y)-Y))/42.f,0.f,1.f)*
            FMath::Clamp((X+320.f-float(Spirit.X))/56.f,0.f,1.f):0.f;
        Image(TEXT("g_halo"),{X-95,Y-68,432,135},Ink(0x100B09,.82f-.68f*Proximity));
        Badge(Seal(B.Kind),X+16,Y,24,Alpha(FLinearColor::White,1.f-.5f*Proximity));
        if (Carrier==B.Id) Badge(TEXT("i_lamp"),X-3,Y-17,15);
        // A name owns the entire first line. The second line reserves a
        // fixed trailing cell for distance or the downed ally's deadline.
        Label(B.Name,X+54,Y-13,23,Alpha(Carrier==B.Id?Lit:Parchment,1.f-.38f*Proximity),Name,Left,196,0,true);
        if (B.RungOut || B.Out) Label(B.RungOut?TEXT("Rang out"):TEXT("Fallen"),X+54,Y+15,18,Leaf,Strong,Left,181,0,true);
        else
        {
            const float M=Dist(Me,B);
            const FString Countdown=Down?Num(FMath::DivideAndRoundUp(B.DownUntil-D.Tick,Vigil::Rate))+TEXT(" s"):FString();
            Label(Down?Countdown:Num(FMath::RoundToInt(M))+TEXT(" m"),X+250,Y+15,18,Down?Lit:Leaf,Strong,Right,53,0,true);
            if (!Down) Bar({X+54,Y+12,130,7},Ratio(B.Hp,B.MaxHp),Profile.Settings.bColourBlind?Ink(0xEDA949):Rose,Ghost(B,D.Tick));
            if (Down)
            {
                // Match combat's body order, two-metre reach and wall test.
                const bool Close=Playing && M<=2.f;
                const bool Blocked=Close && VigilArena::Blocked(D,Me.X,Me.Z,B.X,B.Z);
                const bool Near=Close && !Blocked && !Helping;
                Helping|=Near;
                FVector2D P;
                const bool OnScreen=Project(B.World(.81f),P);
                if (!OnScreen) P=Edge(B.World(.81f),143,134);
                // Several allies can fall in the same strike. Prefer the
                // closest clear slot to each body over stacking prompts.
                const float AimX=FMath::Clamp(float(P.X),Screen.X+161,Screen.R()-161);
                const float AimY=FMath::Clamp(float(P.Y)-64,Screen.Y+110,Screen.B()-83);
                float PX=AimX,PY=AimY,Best=MAX_flt;
                for (int32 Row=-5;Row<=5;++Row)
                for (int32 Col=-4;Col<=4;++Col)
                {
                    const float CX=FMath::Clamp(AimX+Col*305.f,Screen.X+161,Screen.R()-161);
                    const float CY=FMath::Clamp(AimY+Row*132.f,Screen.Y+110,Screen.B()-83);
                    const float Cost=FMath::Square(CX-AimX)+FMath::Square(CY-AimY);
                    if (Cost>=Best) continue;
                    const Box Slot{CX-148,CY-63,296,126};
                    if (Occupied.ContainsByPredicate([Slot](Box Other){ return Slot.Intersects(Other); })) continue;
                    PX=CX; PY=CY; Best=Cost;
                }
                // The party strip always carries the timer and actionable
                // prompt if every nearby slot is occupied.
                const bool Compact=Best==MAX_flt && Near;
                if (Compact) Label(UseKey(),X+54,Y+13,17,Lit,Strong,Left,76,0,true);
                Bar({X+(Compact?139.f:54.f),Y+12,Compact?45.f:130.f,7},B.ReviveProgress,Jade);
                if (Best==MAX_flt) continue;
                Occupied.Add({PX-148,PY-63,296,126});
                Fill({PX-137,PY-56,274,112},Ink(0x130C0A,.88f));
                Border({PX-137,PY-56,274,112},Alpha(Gold,.72f),1);
                Label(B.Name+TEXT("   ·   ")+Countdown,PX,PY-23,23,Lit,Strong,Mid,251);
                const TCHAR* Duration=Me.Build.Talents.Contains(TEXT("steady_voice"))?TEXT("   ·   2 s"):TEXT("   ·   3 s");
                const FString Instruction=Near ? UseKey()+Duration :
                    Blocked?FString(TEXT("Path blocked")):Num(FMath::RoundToInt(M))+TEXT(" m away");
                Label(Instruction,PX,PY+11,21,Paper,Read,Mid,249);
                Bar({PX-109,PY+34,218,5},B.ReviveProgress,Jade);
                if (!OnScreen) Gem(PX+(PX<960?-146:146),PY,8,Gold);
            }
            else if (B.Live())
            {
                FVector2D P;
                if (Project(B.World(B.Height+.18f),P))
                {
                    // The socket can be visible before there is enough room
                    // above it for the name, especially looking up at a boss.
                    const bool Marked=Carrier==B.Id;
                    const float W=Marked?213.f:160.f;
                    const Box R{FMath::Clamp(float(P.X)-W*.5f,Screen.X+9,Screen.R()-W-9),
                        FMath::Clamp(float(P.Y)-29,Screen.Y+9,Screen.B()-58),W,49};
                    if (!Occupied.ContainsByPredicate([R](Box Other){ return R.Intersects(Other); }))
                    {
                        if (Marked) Badge(TEXT("i_lamp"),R.X+20,R.Y+17,16);
                        Label(B.Name,R.CX()+(Marked?13.f:0.f),R.Y+12,19,Marked?Lit:Lapis,Strong,Mid,150,0,true);
                        Bar({R.CX()-56,R.Y+32,112,5},Ratio(B.Hp,B.MaxHp),Lapis);
                        Occupied.Add(R);
                    }
                }
                else if (!Project(B.World(B.Height*.55f),P))
                {
                    // A fixed dial next to the distance keeps long names
                    // off the battlefield, leaving the edge for urgent cues.
                    const FVector2D Dir=GroundDirection(D,Me,B.World());
                    if (!Dir.IsNearlyZero())
                    {
                        const float CX=X+275,CY=Y;
                        Badge(TEXT("g_halo"),CX,CY,26,Alpha(Shadow,.94f));
                        Arc(CX,CY,16,1,Alpha(Lapis,.67f),1.6f);
                        Needle(FVector2D(CX,CY),Dir,12,Lapis,Ink(0x62ADD7));
                        if (Review && Review->bAccess) ++Review->AllyNeedles;
                    }
                }
            }
        }
    }

    // A reachable downed companion takes priority over an unlit lamp.
    if (!Playing || Helping || D.Lamps==4095 || Me.FrozenUntil>D.Tick ||
        Me.Action==TEXT("charge") || D.Tick-Me.ActionTick<Me.Duration()) return;
    const auto& Sites=VigilCombat::Detail::Lamps;
    const uint16 Reserved=D.Keeper?VigilKeeper::LockedLamps(D):0;
    for (int32 I=0;I<int32(UE_ARRAY_COUNT(Sites));++I)
    {
        if (((D.Lamps|Reserved)&(1<<I)) || FMath::Square(Me.X-Sites[I].X)+FMath::Square(Me.Z-Sites[I].Z)>4.f) continue;
        const FString Hint=UseKey()+TEXT("    Relight lamp");
        const float W=FMath::Min(394.f,Width(Hint,23,Strong)+82);
        const float Y=Screen.B()-58.f;
        const Box R{960-W*.5f,Y-24,W,48};
        if (Occupied.ContainsByPredicate([R](Box Other){return R.Intersects(Other);})) return;
        Occupied.Add(R.Pad(8));
        Fill(R,Ink(0x100B09,.88f));
        Badge(TEXT("i_lamp"),R.X+28,Y,17);
        Label(Hint,R.X+58,Y,23,Lit,Strong,Left,W-74,0,true);
        break;
    }
}

void FVigilMenus::Vitals(const FVigilBody& Me)
{
    const bool Safe=Profile.Settings.bColourBlind;
    const float L=Screen.X+57, Base=Screen.B()-126;
    const float X=L+73,W=349;
    Image(TEXT("g_halo"),{L-172,Base-185,789,372},Ink(0x120A09,.8f));
    Label(Me.Name,X+6,Base-50,29,Paper,Name,Left,209,0,true);
    Label(FString::Printf(TEXT("%d / %d"),FMath::CeilToInt(Me.Hp),FMath::CeilToInt(Me.MaxHp)),X+W,Base-52,21,Paper,Strong,Right,140,0,true);
    Bar({X,Base-17,W,17},Ratio(Me.Hp,Me.MaxHp),Safe?Ink(0xE38745):Ink(0xC94235),Ghost(Me,Frame().Tick),TEXT("f_health"));
    if (Me.Shield>0)
    {
        Bar({X,Base-26,W,4},Ratio(Me.Shield,Me.MaxHp),Lit);
        Label(TEXT("+")+Num(FMath::RoundToInt(Me.Shield)),X+W+21,Base-12,21,Lit,Strong,Left,88,0,true);
    }
    Bar({X,Base+15,W-54,8},Ratio(Me.Stamina,Me.MaxStamina),Safe?Lapis:Ink(0x7BC390),0,TEXT("f_stamina"));
    const float FervourWidth=W-87;
    Bar({X,Base+41,FervourWidth,10},Ratio(Me.Fervour,Me.MaxFervour),Gold,0,TEXT("f_fervour"));
    for (int32 I=1;I<10;++I) Fill({X+FervourWidth*I*.1f,Base+40,2,12},Alpha(Shadow,.88f));
    Label(Num(FMath::FloorToInt(Me.Fervour)),X+FervourWidth+22,Base+45,22,Leaf,Strong,Left,64,0,true);
    Badge(Seal(Me.Kind),L+30,Base+10,50);
    if (NameBearer(Frame())==Me.Id) Badge(TEXT("i_lamp"),L-4,Base-29,19);
    Label(Bind(TEXT("flask")),X-5,Base+86,19,Leaf,Strong,Mid,86,0,true);
    const int32 Count=Frame().Oaths.Contains(TEXT("dry_throat"))?2:3;
    for (int32 I=0;I<Count;++I)
    {
        const float LX=X+70+I*43;
        Badge(TEXT("i_flask"),LX+1,Base+88,20,Alpha(Shadow,.94f));
        Badge(TEXT("i_flask"),LX,Base+86,19,I<Me.Flasks?Color::White:Ink(0x796F6B,.73f));
    }
    int32 At=0;
    for (int32 I=0;I<12;++I) if (Me.Conditions&(1<<I))
        Badge(Conditions[I],L+24+At++*34,Base-101,15);
    // Only one signature can be equipped. Show the current jet or recovery
    // window next to the flasks, leaving the centre of combat untouched.
    if (!Me.Live()) return;
    const auto& C=Me.Combat;
    const bool Tanks=Me.Kind==TEXT("alchemist") && Me.Boons.Contains(TEXT("two_tanks"));
    const int32 Remaining=FMath::Max(C.PaidUntil,C.BorrowedUntil)-Frame().Tick;
    if (Tanks || Remaining>0)
    {
        const Box R{X+187,Base+68,168,37};
        const bool Paid=C.PaidUntil>Frame().Tick;
        const Color Accent=Tanks?(C.bBrine?Lapis:Ink(0xFFB56F)):Paid?Jade:Ink(0xD8C6FF);
        const TCHAR* Cue=Tanks?(C.bBrine?TEXT("Brine jets"):TEXT("Fire jets")):
            Paid?TEXT("Strike to heal"):TEXT("Riposte ready");
        Fill(R,Ink(0x120D0B,.89f));
        Label(Cue,R.CX(),R.CY(),20,Accent,Strong,Mid,R.W-14,0,true);
        const float Time=Tanks?1.f:Ratio(Remaining,3*Vigil::Rate);
        Line(R.X+5,R.B(),R.X+5+(R.W-10)*Time,R.B(),Accent,2);
    }
}

void FVigilMenus::Skills(const FVigilBody& Me)
{
    const auto& D=Frame();
    const FVigilKit& Kit=VigilCombat::Kit(Me.Kind,Me.Build.WeaponSet);
    const float X=Screen.R()-353,Y=Screen.B()-121;
    Image(TEXT("g_halo"),{X-131,Y-127,552,268},Ink(0x100B09,.75f));
    for (int32 I=0;I<3;++I)
    {
        const auto& Skill=Kit.Skills[I];
        const int32 Cost=VigilCombat::Cost(Me,I);
        const bool HasResource=Me.Fervour>=Cost;
        const float PX=X+I*124;
        const int32 Cooldown=FMath::Max(0,Me.Cooldowns[I]-D.Tick);
        if (!Cooldown && HasResource) Badge(TEXT("g_halo"),PX,Y,88,Ink(0xFFAC36,.51f));
        Badge(TEXT("f_socket"),PX,Y,54);
        Badge(SkillIcon(Skill.Id),PX,Y,41,Cooldown?Ink(0x716258):HasResource?Color::White:Ink(0xAB9784));
        if (Cooldown)
        {
            Arc(PX,Y,42,1-Ratio(Cooldown,Vigil::Ticks(Skill.CooldownMs)),Leaf,3);
            Label(Num(FMath::DivideAndRoundUp(Cooldown,Vigil::Rate)),PX,Y,32,Paper,Figure,Mid,65,0,true);
        }
        if (!I && Me.Kind==TEXT("kandelaptes") && Me.Boons.Contains(TEXT("spare_oil")))
        {
            const int32 Stored=FMath::Clamp(Me.Combat.OilCharges,0,2);
            const int32 Refill=FMath::Max(0,Me.Combat.OilRecharge-D.Tick);
            const float CX=PX+39,CY=Y+32;
            Badge(TEXT("f_socket"),CX,CY,21);
            const float Progress=Refill?1-Ratio(Refill,Vigil::Ticks(Skill.CooldownMs)):1.f;
            Arc(CX,CY,17,Progress,Leaf,2.5f);
            Label(Num(Stored),CX,CY,22,Stored?Lit:Parchment,Figure,Mid,24,0,true);
        }
        const FString Tip=Bind(SkillInput[I])+TEXT(" · ")+Num(Cost);
        Label(Tip,PX,Y+74,21,HasResource?Lit:Parchment,Strong,Mid,106,0,true);
    }
    const int32 N=FMath::Min(21,Me.Boons.Num());
    for (int32 I=0;I<N;++I) Badge(TEXT("i_")+Me.Boons[I].ToString(),Screen.R()-69-(I%9)*37,Y-87-(I/9)*37,16);
}

void FVigilMenus::CountIn(bool HasPlate)
{
    const FVigilFrame& D=Frame();
    const bool Breath=D.Phase==TEXT("breath");
    const float Top=Screen.Y+43;
    const bool Post=D.Practice==TEXT("practice_post");
    if (HasPlate && !Breath) return;
    const FString TitleText=D.Practice.IsNone()?TEXT("Watch ")+Roman(D.Watch):
        D.Defence?FString(TEXT("Guard post")):Post?FString(TEXT("Practice post")):FString(TEXT("Practice"));
    Image(TEXT("g_halo"),{615,Screen.Y-98,690,252},Ink(0x140C08,.69f));
    const float W=Width(TitleText,38,Name);
    Rule(960-W/2-134,Top,107,.87f);
    Rule(960+W/2+27,Top,107,.87f);
    Label(TitleText,960,Top,38,Paper,Name,Mid,320,0,true);
    if (Post)
    {
        for (const FVigilBody& Body:D.Bodies) if (Body.Kind==D.Practice)
        {
            const bool Stunned=Body.Action==TEXT("staggered");
            const bool CanFinish=Stunned && D.Local() && VigilCombat::CanExecute(D,*D.Local(),Body);
            const FString Hint=CanFinish?ExecutionHint(*D.Local()):
                Stunned?FString(TEXT("Staggered")):FString(TEXT("Stagger"));
            Label(Hint,960,Top+39,22,Stunned?Lit:Paper,Strong,Mid,475,0,true);
            Bar({804,Top+62,312,9},StaggerLevel(Body,D.Tick),Gold);
            break;
        }
        return;
    }
    const FString WaveText=D.Boss ? FString(TEXT("Boss Watch")):FString::Printf(TEXT("Wave %d / %d"),D.Wave,D.Waves);
    const FString StateLine=D.Phase==TEXT("boon")?FString(TEXT("Your party is choosing blessings")):
        D.Phase==TEXT("choice")?FString(TEXT("Your party is deciding whether to stay")):
        (Breath || !D.Practice.IsNone())?Human(D.State)+TEXT("    ·    ")+Human(D.Difficulty):
        WaveText+FString::Printf(TEXT("    ·    %d left"),D.EnemiesLeft);
    Label(StateLine,960,Top+42,22,Paper,Strong,Mid,512,0,true);
    if (!D.Fighting()) return;
    const int32 ToStart=(Breath?D.Until:D.NextWave)-D.Tick;
    if (ToStart>0 && ToStart<=180)
    {
        const int32 Seconds=FMath::DivideAndRoundUp(ToStart,Vigil::Rate);
        const float Beat=Profile.Settings.bReducedMotion?0.f:FMath::Max(0.f,1-(Seconds*60-ToStart)/14.f);
        if (!Breath)
        {
            if (D.Tick-PerfectAt>=59 && D.Tick-CastAt>=CastDuration)
                Label(TEXT("Next wave in ")+Num(Seconds),960,Top+103,28,Lit,Strong,Mid,418,0,true);
            return;
        }
        Image(TEXT("g_halo"),{522,149,876,305},Ink(0x100805,.74f));
        const FString Boss=D.Original?TEXT("The Chain-Warden"):
            D.Watch==3 && D.Bellfounder?TEXT("The Bellfounder"):
            D.Watch==6 && D.Sounding?TEXT("The Sounder of the Bosporus"):
            D.Watch==9 && D.Hour?TEXT("The Horologist"):
            D.Watch==12 && D.Keeper?TEXT("The Keeper of Lost Names"):
            D.Watch%12==0?TEXT("The Echo"):D.Watch%12==9?TEXT("The Quadriga"):
            D.Watch%12==6?TEXT("The Porphyry Empress"):TEXT("The Chain-Warden");
        Label(D.Boss?Boss:WaveText,960,243,42,Lit,Name,Mid,718,0,true);
        Label(Num(Seconds),960,334,86+Beat*10,Paper,Figure,Mid,161,0,true);
        if (D.Boss && D.Sounding && D.Watch==6)
        {
            Fill({610,396,700,55},Alpha(Shadow,.81f));
            Label(TEXT("Follow the raised oar. Switch sides for wave two."),960,423,25,Lit,Strong,Mid,660);
        }
        else if (D.Boss && D.Hour && D.Watch==9)
        {
            Fill({574,396,772,55},Alpha(Shadow,.81f));
            Label(TEXT("Stand still in the crescent until the last star goes out."),960,423,25,Lit,Strong,Mid,748);
        }
        else if (D.Boss && D.Keeper && D.Watch==12)
        {
            Fill({574,396,772,55},Alpha(Shadow,.81f));
            Label(TEXT("Catch the walking flame. Run under a smoking lamp."),960,423,25,Lit,Strong,Mid,748);
        }
    }
    else if (!Breath && D.WaveStart>0 && D.Tick>=D.WaveStart && D.Tick-D.WaveStart<35)
    {
        const float A=FMath::Clamp(1-(D.Tick-D.WaveStart)/35.f,0.f,1.f);
        Caps(TEXT("Begin"),960,287,346,Mid,Alpha(Lit,A),26,6);
    }
}

void FVigilMenus::Aiming(const FVigilBody& Me)
{
    if (!Me.Live()) return;
    const float X=float(Reticle.X), Y=float(Reticle.Y);
    if (Frame().LockId && Frame().Find(Frame().LockId))
    {
        Gem(X,Y,9,Shadow); Gem(X,Y,7,Lit); Gem(X,Y,4,Shadow);
    }
    else if (Me.Kind==TEXT("toxotes") || Me.Kind==TEXT("kandelaptes") || Me.Kind==TEXT("alchemist"))
    {
        const bool Tight=Me.Action==TEXT("guard") || Me.Action==TEXT("charge");
        const float R=Tight?9:14;
        for (int32 I : {-1,1})
        {
            Line(X+R*I,Y,X+(R+8)*I,Y,Shadow,4);
            Line(X+R*I,Y,X+(R+8)*I,Y,Paper,2);
        }
        Gem(X,Y,4,Shadow); Gem(X,Y,2.6f,Paper);
    }
    // The latch is midway through recovery. A roll shot has to finish
    // reloading, while a normal bolt can be dodged out of after the latch.
    if (Me.Build.WeaponSet==TEXT("crossbow") && Me.Recovery>0 &&
        (Me.Action==TEXT("bolt_1") || Me.Action==TEXT("bolt_2") || Me.Action==TEXT("bolt_3") ||
         Me.Action==TEXT("quarrel") || Me.Action==TEXT("pinning_roll")))
    {
        const int32 Reload=Frame().Tick-Me.ActionTick-Me.Windup-Me.Active;
        if (Reload>=0 && Reload<Me.Recovery)
        {
            const bool Latched=Reload>=Me.Recovery/2;
            const bool Mobile=Latched && Me.Action!=TEXT("pinning_roll");
            const float End=X-30.f+60.f*Ratio(Reload+1,Me.Recovery);
            Line(X-31,Y+32,X+31,Y+32,Alpha(Shadow,.92f),7);
            Line(X-30,Y+32,X+30,Y+32,Bronze,3);
            Line(X-30,Y+32,End,Y+32,Mobile?Lit:Paper,3);
            Gem(X,Y+32,5,Shadow);
            Gem(X,Y+32,3.5f,Latched?Lit:Bronze);
        }
    }
    if (Me.Charge>.02f && Me.Action==TEXT("charge"))
    {
        Arc(X,Y,39,.35f,Alpha(Shadow,.93f),7,.15f*UE_PI);
        Arc(X,Y,39,.35f*Me.Charge,Me.Charge>=.99f?Gold:Paper,4,.15f*UE_PI);
        if (Me.Charge>=.99f) Gem(X,Y+43,5,Lit);
    }
}


// A data-driven walk through the real menus. Each row in Review.txt names
// an existing control and its expected destination. Render at least three
// settled frames before a capture so character swaps and atlas uploads land.
void FVigilMenus::BeginReview()
{
    FString Run,Slot;
    if (!FParse::Value(FCommandLine::Get(),TEXT("VigilUIReview="),Run)) return;
    Review=MakeUnique<FReview>();
    Review->Started=Review->At=Now;
    Review->bExit=FParse::Param(FCommandLine::Get(),TEXT("VigilUIExit"));
    if (!FParse::Value(FCommandLine::Get(),TEXT("VigilProfile="),Slot) || Slot.IsEmpty() ||
        Slot.Equals(TEXT("Default"),ESearchCase::IgnoreCase))
        return EndReview(TEXT("Set -VigilProfile to a separate review slot."));
    if (Run.IsEmpty() || Run.Len()>56)
        return EndReview(TEXT("Use a short, alphanumeric review label."));
    for (TCHAR C:Run) if (!FChar::IsAlnum(C) && C!=TEXT('-') && C!=TEXT('_'))
        return EndReview(TEXT("Invalid review label."));
    Review->Directory=FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("UIReview"),Run));
    if (!IFileManager::Get().MakeDirectory(*Review->Directory,true))
        return EndReview(TEXT("Cannot create review directory."));
    TArray<FString> Lines;
    if (!FFileHelper::LoadFileToStringArray(Lines,*FPaths::Combine(InterfaceDir(),TEXT("Review.txt"))))
        return EndReview(TEXT("Missing staged Interface/Review.txt."));
    const bool IncludeFaces=FParse::Param(FCommandLine::Get(),TEXT("VigilUIFaces"));
    const bool IncludeStudy=IncludeFaces && FParse::Param(FCommandLine::Get(),TEXT("VigilUIStudy"));
    Review->bRecovery=FParse::Param(FCommandLine::Get(),TEXT("VigilUIRecovery"));
    Review->bRewards=FParse::Param(FCommandLine::Get(),TEXT("VigilUIRewards"));
    Review->bRefit=FParse::Param(FCommandLine::Get(),TEXT("VigilUIRefit"));
    Review->bDawn=FParse::Param(FCommandLine::Get(),TEXT("VigilUIDawn"));
    Review->bAccess=FParse::Param(FCommandLine::Get(),TEXT("VigilUIAccess"));
    Review->bOrigin=FParse::Param(FCommandLine::Get(),TEXT("VigilUIOrigin"));
    if (int32(Review->bRecovery)+int32(Review->bRewards)+int32(Review->bRefit)+int32(Review->bDawn)+
        int32(Review->bAccess)+int32(Review->bOrigin)>1)
        return EndReview(TEXT("Run recovery, rewards, dawn, access, origin and refit separately."));
    if (Review->bAccess)
    {
        if (!CheckCombatCues()) return EndReview(TEXT("Invalid arrow, compass or hit feedback."));
        FVigilFrame Ear;
        Ear.Camera=FVector(156,-227,180);
        const auto CueAt=[&](float X,float Z){return Bearing(Ear,Ear.Camera+Vigil::World(X,Z,-1));};
        if (CueAt(2,1)!=TEXT("Left") || CueAt(-2,1)!=TEXT("Right") ||
            CueAt(0,-3)!=TEXT("Behind") || CueAt(0,3)!=TEXT("Ahead") ||
            CueAt(-2,-2)!=TEXT("Rear right") || CueAt(2,-2)!=TEXT("Rear left") || !CueAt(.6f,0).IsEmpty())
            return EndReview(TEXT("Invalid caption direction."));
        Ear.View=FRotator(-45.,90.,0.);
        if (CueAt(0,2)!=TEXT("Left") || CueAt(0,-2)!=TEXT("Right"))
            return EndReview(TEXT("Caption disagrees with a quarter turn."));
        Ear.View.Yaw=180.;
        if (CueAt(2,-1)!=TEXT("Right") || CueAt(-2,-1)!=TEXT("Left"))
            return EndReview(TEXT("Caption disagrees with a half turn."));
    }
    if (Review->bRefit) Review->RefitSlot=Slot;
    for (FString& Row:Lines)
    {
        Row.TrimStartAndEndInline();
        if (Row.RemoveFromStart(TEXT("#recovery "))!=Review->bRecovery) continue;
        if (Row.RemoveFromStart(TEXT("#rewards "))!=Review->bRewards) continue;
        if (Row.RemoveFromStart(TEXT("#refit "))!=Review->bRefit) continue;
        if (Row.RemoveFromStart(TEXT("#dawn "))!=Review->bDawn) continue;
        if (Row.RemoveFromStart(TEXT("#access "))!=Review->bAccess) continue;
        if (Row.RemoveFromStart(TEXT("#origin "))!=Review->bOrigin) continue;
        if (IncludeFaces) Row.RemoveFromStart(TEXT("#faces "));
        if (IncludeStudy) Row.RemoveFromStart(TEXT("#study "));
        if (!Row.IsEmpty() && !Row.StartsWith(TEXT("#"))) Review->Steps.Add(MoveTemp(Row));
    }
    if (Review->Steps.IsEmpty()) return EndReview(TEXT("Empty review script."));
    // Test grouping through the same presentation path as a live four-player
    // burst. This local frame never enters the game or the player profile.
    {
        FVigilFrame Probe;
        Probe.LocalId=1;
        const TCHAR* Kinds[]={TEXT("martim"),TEXT("toxotes"),TEXT("melodos"),TEXT("chain_warden"),TEXT("quadriga")};
        for (int32 I=0;I<int32(UE_ARRAY_COUNT(Kinds));++I)
        {
            auto& Body=Probe.Bodies.AddDefaulted_GetRef();
            Body.Id=I+1; Body.Kind=Kinds[I];
        }
        auto Impact=[&](int32 Tick,int32 By,int32 Target,int32 Amount,bool Heal=false)
        {
            FVigilEvent E;
            E.Type=Heal?TEXT("heal"):TEXT("hit");
            E.Tick=Tick; E.By=By; E.Target=Target;
            E.Damage=E.Amount=float(Amount);
            Push(E,Probe);
        };
        Impact(0,1,4,12); Impact(0,2,4,13); Impact(8,1,4,15);
        Impact(8,1,5,31); Impact(11,1,4,18); Impact(13,4,1,9);
        Impact(14,3,4,9); Impact(15,1,1,13,true);
        const bool Valid=Numbers.Num()==6 && Numbers[0].Value==TEXT("27") && Numbers[1].Value==TEXT("22") &&
            Numbers[1].bAlly && Numbers[1].Size<Numbers[0].Size && Numbers[2].Value==TEXT("31") &&
            Numbers[3].Value==TEXT("18") && Numbers[4].Value==TEXT("−9") && Numbers[5].Value==TEXT("+13");
        Numbers.Reset();
        if (!Valid) return EndReview(TEXT("Damage, ally totals and healing were not separated correctly."));
        for (int32 T:{0,15,30})
            for (int32 Id:{4,5})
            {
                FVigilEvent E;
                E.Type=TEXT("tickDamage"); E.Tick=T; E.By=1; E.Target=Id; E.Damage=14;
                Push(E,Probe);
            }
        const bool Grouped=Numbers.Num()==2 && Numbers[0].Value==TEXT("42") && Numbers[1].Value==TEXT("42");
        Numbers.Reset();
        if (!Grouped) return EndReview(TEXT("Repeated damage did not group per target."));
    }
    // Confirm that the dial with the highest reading follows warning ID
    // order even when the network delivered the four warnings out of order.
    {
        FVigilFrame Probe;
        Probe.Hour=true; Probe.Watch=9;
        FVigilBody& Clock=Probe.Bodies.AddDefaulted_GetRef();
        Clock.Id=5; Clock.Kind=TEXT("horologist"); Clock.Variant=0x4f82;
        Clock.Hp=Clock.MaxHp=3900; Clock.Action=TEXT("hour_noon");
        for (int32 WId:{4,3,1,2})
        {
            auto& W=Probe.Warnings.AddDefaulted_GetRef();
            W.Id=WId; W.By=Clock.Id; W.Move=Clock.Action; W.Lands=VigilHour::Release;
            W.AimLockTick=VigilHour::Settle; W.Shape=TEXT("ring"); W.Radius=VigilHour::DialRadius;
        }
        for (const int32 Tick:{0,47,48,87,88,127,128,167,168})
        {
            Probe.Tick=Tick;
            const auto Sample=VigilNoon::Describe(Probe,0);
            if (Tick==168)
            {
                if (Sample.Count) return EndReview(TEXT("The clock remains after noon."));
                continue;
            }
            if (Sample.Count!=4 || Sample.Dials[0].Stars!=(Tick<88?3:Tick<128?2:1) ||
                (Tick<48 ? Sample.Best!=0 : Sample.BestIndex!=2 || Sample.Best!=15 || Sample.Dials[2].Id!=3))
                return EndReview(TEXT("Noon stars or shared progress are out of step."));
        }
    }
    // Late join, drop and expiry must use the same frame clocks as the
    // walking name. Never leave a carrier badge on a historical owner.
    {
        FVigilFrame Probe;
        Probe.Keeper=true; Probe.Watch=12;
        auto& Keeper=Probe.Bodies.AddDefaulted_GetRef();
        Keeper.Id=5; Keeper.Kind=TEXT("keeper"); Keeper.Variant=0x321;
        auto& V=Probe.Fields.AddDefaulted_GetRef();
        V.Kind=TEXT("lost_name"); V.By=5; V.Warn=180; V.Start=228; V.End=255; V.Until=435;
        Probe.Tick=179;
        if (VigilKeeper::NameField(Probe) || VigilKeeper::LockedLamps(Probe)!=3 || NameBearer(Probe)!=INDEX_NONE)
            return EndReview(TEXT("Lamp reservations or fall start disagree."));
        Probe.Tick=180;
        float X=0,Z=0,Y=0;
        if (!VigilKeeper::GazePoint(Probe,Keeper,X,Z,Y) || X!=VigilKeeper::Lamps[0].X || Y!=VigilKeeper::Wick)
            return EndReview(TEXT("Lost name did not begin at its own lamp."));
        V.Kind=TEXT("carried_name"); V.By=2; V.Start=Probe.Tick=260;
        V.End=V.Until=Probe.Tick+VigilKeeper::Carry;
        if (NameBearer(Probe)!=2) return EndReview(TEXT("Missing name carrier."));
        V.Kind=TEXT("lost_name"); V.By=Keeper.Id; V.Warn=V.Start=V.End=Probe.Tick=360;
        if (NameBearer(Probe)!=INDEX_NONE) return EndReview(TEXT("Nameplate survived a drop."));
        V.Kind=TEXT("carried_name"); V.By=4; V.Start=Probe.Tick=421; V.End=V.Until;
        if (NameBearer(Probe)!=4 || V.Until-Probe.Tick!=79) return EndReview(TEXT("Rescue changed the deadline."));
        Probe.Tick=V.Until;
        if (NameBearer(Probe)!=INDEX_NONE) return EndReview(TEXT("Nameplate survived expiry."));
    }
    UE_LOG(LogTemp,Display,TEXT("VIGIL_UI_REVIEW start %d steps, %s"),Review->Steps.Num(),*Review->Directory);
}

void FVigilMenus::UpdateReview()
{
    FReview& R=*Review;
    if (!R.Next) R.At=R.Started=Now;
    if (PC.Frame().Phase!=TEXT("hub")) return EndReview(TEXT("UI review requires the hub."));
    if (!R.Next && R.bRefit && R.RefitUIDs.IsEmpty())
    {
        // BeginPlay may precede controller profile setup. Take the snapshot
        // on the first drawn frame, before executing any navigation command.
        R.RefitFunds=Profile.Tesserae;
        for (const auto& Player:Profile.Roster) R.RefitUIDs.Add(Player.Equipped.FindRef(TEXT("weapon")));
        if (!CheckRefit(false)) return EndReview(TEXT("Refit requires a fresh, isolated UI_Refit_<guid> roster."));
    }
    if (Now-R.At>45) return EndReview(TEXT("Timed out waiting for the viewport or pending assets."));
    if (FScreenshotRequest::IsScreenshotRequested()) return;
    if (!R.Pending.IsEmpty())
    {
        if (IFileManager::Get().FileSize(*R.Pending)<=0) return EndReview(TEXT("Missing capture ")+R.Pending);
        ++R.Captures;
        R.Pending.Reset();
    }
    if (!R.Expected.IsEmpty())
    {
#if WITH_EDITOR
        // Editor -game can present the default material while a new actor's
        // textures and shaders are compiling. Leave the real game unblocked
        // and require four clean frames only for an automated capture.
        if (!R.Shot.IsEmpty() && FAssetCompilingManager::Get().GetNumRemainingAssets()>0)
        {
            R.Draws=0;
            R.ReadyAt=-1;
            return;
        }
#endif
        ++R.Draws;
        if (!R.Shot.IsEmpty() && (R.Draws<4 || Now-R.At<(R.Next==1 || InspectFace()?1.2:.43))) return;
        FString ExpectedPage=R.Expected,ExpectedFocus;
        R.Expected.Split(TEXT("/"),&ExpectedPage,&ExpectedFocus);
        if (Page!=FName(*ExpectedPage) || (!ExpectedFocus.IsEmpty() && Focus!=ExpectedFocus))
            return EndReview(FString::Printf(TEXT("Expected %s, saw %s/%s"),*R.Expected,*Page.ToString(),*Focus));
        TSet<FString> IDs;
        for (const Control& C:Controls)
        {
            if (IDs.Contains(C.Id)) return EndReview(TEXT("Duplicate action ")+C.Id);
            if (R.bRecovery && Account().bLoadFailed &&
                (C.Id==TEXT("quick") || C.Id.StartsWith(TEXT("visit ")) || C.Id.StartsWith(TEXT("hero "))))
                return EndReview(TEXT("Game action exposed on a blocked profile: ")+C.Id);
            IDs.Add(C.Id);
            if (C.Rect.X<0 || C.Rect.Y<0 || C.Rect.R()>1920 || C.Rect.B()>1080 || C.Rect.W<=0 || C.Rect.H<=0)
                return EndReview(TEXT("Action outside safe area ")+C.Id);
        }
        if (R.bAccess && R.Shot==TEXT("120_assists") &&
            (IDs.Contains(TEXT("setting shake")) || !IDs.Contains(TEXT("setting rumble"))))
            return EndReview(TEXT("Reduced motion must disable camera shake and leave controller vibration adjustable."));
        if (R.bAccess && R.Shot==TEXT("156_clock_jam"))
        {
            if (Page!=TEXT("fight") || !IDs.IsEmpty() || R.JamReadout!=5)
                return EndReview(TEXT("Jam help did not survive the expired dials."));
        }
        else if (R.bAccess && R.Shot==TEXT("132_flight"))
        {
            if (Page!=TEXT("fight") || !IDs.IsEmpty() || R.ArrowMarks!=1 || R.AllyNeedles!=3)
                return EndReview(TEXT("Expected one incoming arrow and three offscreen ally bearings."));
        }
        else if (R.bAccess && R.RewardFrame)
        {
            const bool Help=Frame().Online;
            if (Page!=TEXT("fight") || !IDs.IsEmpty() || !R.bCaptionDrawn || !Caption.bUrgent ||
                Caption.Bearing!=(Help?TEXT("Rear right"):TEXT("Left")) ||
                Caption.Topic!=(Help?TEXT("allyDown"):TEXT("red")) || Frame().GentleTiming==Help)
                return EndReview(TEXT("Muted captions or offline assistance did not match the fixture."));
        }
        else if (!IDs.Contains(Focus)) return EndReview(TEXT("Invalid focus ")+Focus);
        if (R.bOrigin && R.RewardFrame)
        {
            if (!R.Sandbox || bStarting || PC.Frame().Phase!=TEXT("hub"))
                return EndReview(TEXT("Original review left the sandbox."));
            if (Page==TEXT("night") && Dialog.Action.IsEmpty())
            {
                if (!IDs.Contains(TEXT("format original")) || !IDs.Contains(TEXT("format expanded")) ||
                    !IDs.Contains(TEXT("host")) || !IDs.Contains(TEXT("solo")) || !IDs.Contains(TEXT("visit coop")))
                    return EndReview(TEXT("Missing Original launch or switch control."));
                for (const TCHAR* Id:{TEXT("firstboss"),TEXT("secondboss"),TEXT("thirdboss"),TEXT("lastboss")})
                    if (IDs.Contains(Id)==bOriginalNight) return EndReview(TEXT("Unexpected boss selector for this night."));
                if (IDs.Contains(TEXT("originalhero"))!=(bOriginalNight && Fighter().Hero==TEXT("varangian")))
                    return EndReview(TEXT("Wrong Original roster shortcut."));
            }
            if (Page==TEXT("result") && (!DawnShot() || !IDs.Contains(TEXT("return")) || IDs.Contains(TEXT("skipdawn"))))
                return EndReview(TEXT("Original Watch IX did not reach the settled dawn card."));
        }
        if (R.bDawn && R.RewardFrame)
        {
            const bool Showing=Frame().DawnSeconds>=0 && Frame().DawnSeconds<5.f;
            if (Showing && ((R.Shot==TEXT("111_dawn_pad"))!=bPad || (R.Shot==TEXT("116_dawn_mouse"))!=bMouse))
                return EndReview(TEXT("Dawn skip hint did not match the active input device."));
            if (Page!=TEXT("result") || !R.Sandbox || Showing!=IDs.Contains(TEXT("skipdawn")) ||
                (Showing && IDs.Num()!=1) || (!Showing && !IDs.Contains(TEXT("return"))))
                return EndReview(TEXT("Dawn and result inputs must stay separate."));
            if (Frame().DawnSeconds>=5.f)
            {
                if (!DawnKey(EKeys::LeftMouseButton,IE_DoubleClick))
                    return EndReview(TEXT("A double click could dismiss the dawn summary."));
                for (const Control& C:Controls) if (C.Rect.X<1100 || C.Rect.R()>1860 || C.Rect.Y<90 || C.Rect.B()>990)
                    return EndReview(TEXT("Dawn summary left the right-hand panel."));
            }
            if (R.Shot==TEXT("148_party_continues") && (!IDs.Contains(TEXT("watch")) || !HostingParty() ||
                Frame().Watch!=10 || Account().Last.Watch!=9 || DawnShot()))
                return EndReview(TEXT("An early party exit must keep the Watch IX receipt and Watch on."));
            if ((R.Shot==TEXT("113_spoils_two") && Index!=1) || (R.Shot==TEXT("114_spoils_last") && Index!=2) ||
                (R.Shot==TEXT("115_spoils_back") && Index!=1) || (R.Shot==TEXT("152_purse_repeat") && Index!=1) ||
                (R.Shot==TEXT("153_last_loss") && Index!=2))
                return EndReview(TEXT("The dawn gear page did not change."));
        }
        if (R.bRewards && R.RewardFrame && (Page==TEXT("boon") || Page==TEXT("choice")))
        {
            const auto& Fixture=*R.RewardFrame;
            const auto* Member=Fixture.Local();
            if (!Member || (Fixture.Until>0)!=Fixture.Online ||
                Deadline(*Member).IsEmpty()==Fixture.Online ||
                (!Fixture.Online && (!ChosenBoon.IsNone() || !SentBoon.IsNone())))
                return EndReview(TEXT("Solo and company choices disagree about the deadline."));
            if (Dialog.Action.IsEmpty())
            {
                const bool Boon=Page==TEXT("boon");
                const int32 Expected=Boon && Fixture.Oaths.Contains(TEXT("narrow_choice"))?2:3;
                int32 Count=0;
                for (const auto& Id:IDs) if (Id.StartsWith(Boon?TEXT("boon "):TEXT("oath "))) ++Count;
                if (Count!=Expected) return EndReview(TEXT("Unexpected card count."));
            }
        }
        if ((R.Shot==TEXT("90_horologist") && PracticeTarget!=TEXT("horologist")) ||
            (R.Shot==TEXT("130_keeper") && PracticeTarget!=TEXT("keeper")) ||
            (R.Shot==TEXT("131_watch_twelve") && (!bBellfounder || !bSounder || !bHour || !bKeeper)) ||
            (R.Shot==TEXT("91_watch_nine") && (!bBellfounder || !bSounder || !bHour)) ||
            (R.Shot==TEXT("18_drowned") && (bBellfounder || bSounder || bHour || bKeeper)))
            return EndReview(TEXT("The selected Watch route does not match ")+R.Shot);
        if (R.bRefit)
        {
            const bool ModelShot=!R.Shot.IsEmpty() && (Page==TEXT("fighters") || Page==TEXT("refit"));
            if (!CheckRefit(ModelShot))
                return EndReview(TEXT("Refit changed identity, gear, funds, Q or preview at ")+R.Expected);
            if (ModelShot)
            {
                // Confirm the preview actually has a live weapon rig. Allow
                // asynchronous first use of a new mesh on a cold launch.
                FVector Tip,BasePoint;
                const int32 Id=Frame().LocalId;
                if (!PC.ActorSocket(Id,TEXT("weaponTip"),Tip) || !PC.ActorSocket(Id,TEXT("weaponBase"),BasePoint) ||
                    Tip.ContainsNaN() || BasePoint.ContainsNaN() || FVector::DistSquared(Tip,BasePoint)<1.)
                {
                    if (Now-R.At<2.5) return;
                    return EndReview(TEXT("Unresolved held weapon in ")+R.Shot);
                }
            }
        }
        FString PortraitReport;
        if (Page==TEXT("fighters") && !R.Shot.IsEmpty())
        {
            // Measure the posed mesh, not the camera's intended anchor. A
            // late mesh swap must not pass with the previous fighter's face.
            const FVigilBody* Model=PC.Frame().Local();
            FVector Eyes;
            FVector2D Position(-1,-1);
            const bool Close=R.Shot.Contains(TEXT("_face_"));
            const bool Matched=Model && Model->Kind==Hero && Close==InspectFace() &&
                Focus.Equals(FString(TEXT("hero "))+Hero.ToString(),ESearchCase::IgnoreCase);
            const bool Resident=Matched && PC.ActorPreviewReady(Model->Id);
            const bool Located=Close && Matched &&
                PC.ActorSocket(Model->Id,TEXT("portraitEyes"),Eyes) && !Eyes.ContainsNaN() && Project(Eyes,Position);
            const double EyeX=(Position.X-Screen.X)/Screen.W, EyeY=(Position.Y-Screen.Y)/Screen.H;
            const float Angle=Model?FMath::RadiansToDegrees(Model->Yaw):999.f;
            // FramePortrait aims for (.665,.43). Allow natural movement but
            // leave headroom, the roster rail and the caption unobstructed.
            const bool Framed=!Close || (Located && EyeX>=.58 && EyeX<=.75 && EyeY>=.33 && EyeY<=.53 &&
                Position.X>760 && Position.Y>236 && Position.Y<606 &&
                FMath::Abs(Angle-FMath::RadiansToDegrees(Turn))<4.5f);
            if (!Resident || !Framed) R.ReadyAt=-1;
            else if (R.ReadyAt<0) R.ReadyAt=Now;
            const double Stable=R.ReadyAt<0?0.:Now-R.ReadyAt;
            const double Hold=Close?1.:.08;
            const bool Settled=R.ReadyAt>=0 && Stable>=Hold;
            if (!Settled && Now-R.At<8.+Hold) return;
            PortraitReport=FString::Printf(TEXT(" | ready %.3f"),Stable);
            if (Close) PortraitReport+=FString::Printf(TEXT(" | eyes %.5f %.5f %.2f"),EyeX,EyeY,Angle);
            if (!Settled)
            {
                ++R.Errors;
                UE_LOG(LogTemp,Error,TEXT("VIGIL_UI_PORTRAIT %s page=%s hero=%s matched=%d resident=%d located=%d framed=%d%s"),
                    *R.Shot,*Page.ToString(),*Hero.ToString(),int32(Matched),int32(Resident),int32(Located),
                    int32(Framed),*PortraitReport);
            }
        }
        R.Log+=FString::Printf(TEXT("%02d | %-20s | %-12s | %-20s | %d controls%s\n"),
            R.Next,*R.Shot,*Page.ToString(),*Focus,Controls.Num(),*PortraitReport);
        R.Expected.Reset();
        if (!R.Shot.IsEmpty())
        {
            R.Pending=FPaths::Combine(R.Directory,R.Shot+TEXT(".png"));
            FScreenshotRequest::RequestScreenshot(R.Pending,false,false);
            R.Shot.Reset(); R.At=Now;
            return;
        }
    }
    if (!R.Steps.IsValidIndex(R.Next))
    {
        if (R.bRecovery && R.Recoveries!=5) return EndReview(TEXT("Incomplete recovery sequence."));
        if (R.bAccess && (R.Swaps!=4 || R.RewardFrame || R.Sandbox))
            return EndReview(TEXT("Controller bindings were not restored in the sandbox."));
        if (R.bDawn && (R.DawnSkips!=3 || R.RewardFrame || R.Sandbox))
            return EndReview(TEXT("Dawn review did not finish exactly three skips."));
        if (R.bOrigin && (bOriginalNight || R.RewardFrame || R.Sandbox || NightRoute()!=TEXT("gilded lamplight")))
            return EndReview(TEXT("Original review did not restore Expanded defaults."));
        if (R.bRefit && (R.RefitSteps!=9 || !CheckRefit(false)))
            return EndReview(TEXT("The original three weapons and fighter were not restored."));
        return EndReview();
    }
    TArray<FString> Columns;
    R.Steps[R.Next++].ParseIntoArray(Columns,TEXT("|"),false);
    if (Columns.Num()!=3 || Columns[1].IsEmpty()) return EndReview(TEXT("Invalid review row."));
    R.At=Now; R.Draws=0; R.ReadyAt=-1;
    R.Expected=Columns[1]; R.Shot=Columns[2];
    if (R.Shot==TEXT("47_face_eudokia_study")) Turn=FMath::DegreesToRadians(30.f);
    else if (R.Shot==TEXT("48_face_yusuf_study")) Turn=FMath::DegreesToRadians(-30.f);
    else if (Page==TEXT("fighters")) Turn=0;
    for (TCHAR C:R.Shot) if (!FChar::IsAlnum(C) && C!=TEXT('-') && C!=TEXT('_'))
        return EndReview(TEXT("Invalid capture label."));
    FString Action=Columns[0];
    if (R.bOrigin)
    {
        if (!Action.RemoveFromStart(TEXT("sample ")) || !SampleOrigin(Action))
            return EndReview(TEXT("Invalid Original fixture: ")+Action);
        return;
    }
    if (R.bAccess && Action.RemoveFromStart(TEXT("sample ")))
    {
        if (Action==TEXT("resume"))
        {
            R.RewardFrame.Reset();
            bPad=false;
            Go(TEXT("settings"));
        }
        else if (!SampleAccess(Action)) return EndReview(TEXT("Invalid assists fixture or bindings."));
        return;
    }
    if (R.bDawn)
    {
        if (Action.RemoveFromStart(TEXT("sample ")))
        {
            if (!SampleDawn(Action)) return EndReview(TEXT("Unknown dawn sample."));
            return;
        }
        if (Action==TEXT("next") || Action==TEXT("prev"))
        {
            if (!Controls.ContainsByPredicate([&](const Control& C){return C.Id==Action;}))
                return EndReview(TEXT("Missing gear page action."));
            Select(Action,false);
            Execute(Action);
            return;
        }
        if (!DawnShot() || !bShowingDawn || (Action!=TEXT("skip enter") &&
            Action!=TEXT("skip pad") && Action!=TEXT("skip click"))) return EndReview(TEXT("Unexpected dawn action."));
        const FKey K=Action==TEXT("skip pad")?EKeys::Gamepad_FaceButton_Bottom:
            Action==TEXT("skip click")?EKeys::LeftMouseButton:EKeys::Enter;
        const int32 Before=R.DawnSkips;
        Key(K,IE_Released); Key(K,IE_Repeat); Key(K,IE_DoubleClick);
        if (Before!=R.DawnSkips) return EndReview(TEXT("A stale input skipped dawn."));
        Key(K,IE_Pressed); Key(K,IE_Repeat); Key(K,IE_Released); Key(K,IE_Pressed);
        if (R.DawnSkips!=Before+1 || Frame().DawnSeconds<5 || R.Errors)
            return EndReview(TEXT("Dawn needs one fresh press, consumed before the result."));
        return;
    }
    if (R.bRefit && Action.RemoveFromStart(TEXT("sample fighter ")))
    {
        if (!Change(TEXT("active"),Action)) return EndReview(TEXT("Invalid refit roster transition."));
        Hero=Fighter().Hero;
        // Refresh this station without losing the title's return selection.
        Enter(TEXT("narthex"),FString(),false);
        return;
    }
    if (R.bRewards && Action.RemoveFromStart(TEXT("sample ")))
    {
        if (!SampleRewards(Action)) return EndReview(TEXT("Unknown reward sample."));
        return;
    }
    if (R.bRecovery && Action.RemoveFromStart(TEXT("sample ")))
    {
        // The real QA slot stays valid. The menu alone sees an unreadable
        // profile, absent roster or pending edits for this sequence.
        R.Sandbox=MakeShared<FVigilProfile>(Profile);
        R.bHasAlternative=Action==TEXT("alternate");
        ToastUntil=0;
        if (Action==TEXT("empty") || R.bHasAlternative)
        {
            R.Sandbox->bLoadFailed=true;
            R.Sandbox->Roster.Reset();
            R.Sandbox->Message=TEXT("Vigil could not read this profile. Check the drive and try again.");
            StartRecovery();
        }
        else
        {
            const bool Conflict=Action==TEXT("conflict");
            R.Sandbox->bSaveFailed=Action==TEXT("pending") || Action==TEXT("unsaved") || Conflict;
            R.Sandbox->Issue=Conflict?EVigilProfileIssue::Conflict:R.Sandbox->bSaveFailed?
                EVigilProfileIssue::Write:EVigilProfileIssue::None;
            R.Sandbox->bBackupFailed=Action==TEXT("backup");
            bRecovering=false;
            if (Action==TEXT("ready") || Action==TEXT("unsaved")) Go(TEXT("title"));
            else if (Action==TEXT("pending") || Action==TEXT("backup") || Conflict) Go(TEXT("narthex"));
            else return EndReview(TEXT("Unknown recovery sample."));
        }
        return;
    }
    if (Action==TEXT("hold")) return;
    if (Action==TEXT("escape")) { Key(EKeys::Escape,IE_Pressed); return; }
    if (Action==TEXT("dpad down")) { Key(EKeys::Gamepad_DPad_Down,IE_Pressed); return; }
    if (Action==TEXT("dpad left")) { Key(EKeys::Gamepad_DPad_Left,IE_Pressed); return; }
    if (Action==TEXT("dpad right")) { Key(EKeys::Gamepad_DPad_Right,IE_Pressed); return; }
    if (Action==TEXT("dpad up")) { Key(EKeys::Gamepad_DPad_Up,IE_Pressed); return; }
    const bool OnlyFocus=Action.RemoveFromStart(TEXT("focus "));
    if (!Controls.ContainsByPredicate([&](const Control& C){return C.Id==Action;}))
        return EndReview(TEXT("Missing action ")+Action+TEXT(" on ")+Page.ToString());
    bPad=bMouse=false;
    Select(Action,false);
    if (OnlyFocus) return;
    if (R.bAccess && R.Sandbox && Page==TEXT("settings") && (Action.StartsWith(TEXT("choosepad ")) ||
        Action.StartsWith(TEXT("padbind ")) || Action==TEXT("padreset")))
    {
        Execute(Action);
        if (R.Errors) return EndReview(TEXT("Invalid physical button swap."));
        return;
    }
    if (R.bRefit && Action==TEXT("refit"))
    {
        Execute(Action);
        if (R.Errors) return EndReview(TEXT("The projected weapon could not be fitted."));
        return;
    }
    if (R.bRewards && R.RewardFrame && (Action==TEXT("boon clear_pane") || Action==TEXT("oath twin_hounds") ||
        Action==TEXT("boon undertow") || Action==TEXT("boon gold_answer") ||
        Action==TEXT("boon carry_standard") || Action==TEXT("boon open_eye") || Action==TEXT("oath all_at_once") ||
        Action==TEXT("oath short_wick") || Action==TEXT("ring")))
    {
        Execute(Action); // Open the real confirmation. Acceptance is never permitted.
        return;
    }
    if (R.bRecovery && R.Sandbox && (Action==TEXT("retryload") || Action==TEXT("retrysave") ||
        Action==TEXT("newprofile") || Action==TEXT("useprofile 0") || Action==TEXT("savecopy") ||
        (Action==TEXT("yes") && (Dialog.Action==TEXT("newprofile") || Dialog.Action==TEXT("useprofile 0") ||
            Dialog.Action==TEXT("savecopy")))))
    {
        Execute(Action);
        return;
    }
    // Whitelist navigation and dismissals. This fixture deliberately cannot
    // confirm, spend, rename, save, join a server or start a night.
    if (!(Action.StartsWith(TEXT("visit ")) || Action.StartsWith(TEXT("section ")) ||
          Action.StartsWith(TEXT("state ")) || Action.StartsWith(TEXT("difficulty ")) ||
          Action.StartsWith(TEXT("trial ")) || Action==TEXT("firstboss") || Action==TEXT("secondboss") ||
          Action==TEXT("thirdboss") || Action==TEXT("lastboss") || Action==TEXT("inspect") ||
          Action.StartsWith(TEXT("slot ")) || Action==TEXT("back") || Action==TEXT("finish") ||
          Action==TEXT("address") || Action==TEXT("rename") || Action==TEXT("cancel") ||
          Action==TEXT("quit") || Action==TEXT("no")))
        return EndReview(TEXT("Review action is not read-only: ")+Action);
    Execute(Action);
}

void FVigilMenus::EndReview(FString Reason)
{
    FReview& R=*Review;
    if (!Reason.IsEmpty()) { R.Log+=TEXT("ERROR ")+Reason+TEXT("\n"); ++R.Errors; }
    for (const FString& Missing:R.Missing) { R.Log+=TEXT("Missing sprite ")+Missing+TEXT("\n"); ++R.Errors; }
    const FString Summary=FString::Printf(TEXT("VIGIL_UI_REVIEW %s steps=%d/%d captures=%d errors=%d duration=%.2fs"),
        R.Errors?TEXT("FAIL"):TEXT("PASS"),R.Next,R.Steps.Num(),R.Captures,R.Errors,Now-R.Started);
    if (R.Errors) { UE_LOG(LogTemp,Error,TEXT("%s\n%s"),*Summary,*R.Log); }
    else { UE_LOG(LogTemp,Display,TEXT("%s"),*Summary); }
    if (!R.Directory.IsEmpty()) FFileHelper::SaveStringToFile(Summary+TEXT("\n")+R.Log,*FPaths::Combine(R.Directory,TEXT("Report.txt")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    const bool ExitAfter=R.bExit;
    Review.Reset();
    if (ExitAfter) FPlatformMisc::RequestExit(false);
}
