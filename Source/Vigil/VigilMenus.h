#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "InputCoreTypes.h"
#include "VigilTypes.h"

class AVigilHUD;
class AVigilController;
class UCanvas;
class UTexture2D;
struct FSlateFontInfo;
struct FVigilProfile;
struct FVigilGear;
struct FVigilItem;
struct FVigilFighter;
namespace VigilNoon { struct FLayout; }

namespace VigilUI
{
    // Design space for menus is a centered 1920 by 1080 safe area. In combat
    // the margins move to the real edges of the viewport, including ultrawide.
    struct FRect
    {
        float X=0, Y=0, W=0, H=0;
        float CX() const { return X+W*.5f; }
        float CY() const { return Y+H*.5f; }
        float R() const { return X+W; }
        float B() const { return Y+H; }
        bool Contains(float PX, float PY) const { return PX>=X && PX<R() && PY>=Y && PY<B(); }
        bool Intersects(FRect Other) const { return X<Other.R() && R()>Other.X && Y<Other.B() && B()>Other.Y; }
        FRect Pad(float N) const { return {X-N,Y-N,W+2*N,H+2*N}; }
    };

    struct FRegion
    {
        FString File;
        FRect Pixels;
    };

    struct FControl
    {
        FString Id;
        FRect Rect;
        bool Dial=false;
        float Low=0, High=0;
    };

    struct FPage
    {
        FName Page;
        FString Focus;
        FName Tab;
        int32 Slot=0;
        int32 Index=0;
    };

    struct FDialog
    {
        FString Action, Title, Message, Yes, Image, FocusBefore;
        bool bDanger=false;
    };

    struct FNumber
    {
        FString Value;
        FLinearColor Color;
        FVector Anchor=FVector::ZeroVector;
        FVector2D Point=FVector2D::ZeroVector;
        float Size=0, Life=0, DX=0, DY=0;
        int32 Tick=0, Lane=-1, Target=0, Credit=0;
        float Amount=0;
        bool bStamp=false, bPlaced=false, bAlly=false, bHeal=false, bPeriodic=false;
    };

    struct FBar
    {
        float HP=0, Ghost=0;
        int32 At=-1, Hit=-1000;
    };

    enum class EFace : uint8 { Read, Strong, Name, Quote, Figure, Count };
    enum class EAlign : uint8 { Left, Middle, Right };
    enum class EKind : uint8 { DefaultButton, Primary, Quiet, Selected, Destructive, Tab, Tile };
    inline FLinearColor Ink(uint32 RGB, float Opacity=1.f)
    {
        FLinearColor C = FLinearColor::FromSRGBColor(FColor(uint8(RGB>>16),uint8(RGB>>8),uint8(RGB),255));
        C.A=Opacity;
        return C;
    }
    inline FLinearColor Alpha(FLinearColor C,float Opacity) { C.A*=Opacity; return C; }
    inline const FLinearColor Paper=Ink(0xFFF2D9), Parchment=Ink(0xE3D3B8), Leaf=Ink(0xEFD199),
        Lit=Ink(0xFFE7A9), Gold=Ink(0xF9C16D), Bronze=Ink(0xB48D56), Shadow=Ink(0x100B0A),
        Night=Ink(0x150F0E), Rose=Ink(0xFF917C), Jade=Ink(0x90D9A4), Lapis=Ink(0xA4E1FF);
    inline constexpr EFace Read=EFace::Read, Strong=EFace::Strong, Name=EFace::Name, Quote=EFace::Quote, Figure=EFace::Figure;
    inline constexpr EAlign Left=EAlign::Left, Mid=EAlign::Middle, Right=EAlign::Right;
    inline constexpr EKind DefaultButton=EKind::DefaultButton, Primary=EKind::Primary, Quiet=EKind::Quiet,
        Selected=EKind::Selected, Destructive=EKind::Destructive, Tab=EKind::Tab, Tile=EKind::Tile;

    FString Human(FName Id);
    FString Roman(int32 N);
    FString Seal(FName Kind);
    FString Portrait(FName Kind);
    FString SkillIcon(FName Move);
    FString KeyName(FName Key);
    FString ItemArt(const FVigilItem& Item);
    FLinearColor Dye(const FString& Id);
    const FVigilBody* Spectatee(const FVigilFrame& Frame);
}

// Actions and layout are built by the same code. Focus is stored by stable
// action, never an array index. Rebuilding a shop or reflowing cannot retarget
// a confirmation to a different item.
class FVigilMenus
{
    using Box=VigilUI::FRect;
    using Face=VigilUI::EFace;
    using Align=VigilUI::EAlign;
    using Kind=VigilUI::EKind;
    using Color=FLinearColor;
    using Control=VigilUI::FControl;
public:
    explicit FVigilMenus(AVigilHUD& InOwner, AVigilController& InController);
    void Draw(UCanvas& InCanvas);
    bool Key(FKey K,EInputEvent E);
    bool Character(TCHAR C);
    void CancelInput();
    bool IsMenu() const;
    bool Reviewing() const { return Review.IsValid(); }
    FName Preview() const;
    float PreviewYaw() const { return Turn; }
    bool InspectFace() const;
    bool CreatingFighter() const { return Page==TEXT("fighters") && bNewFighter; }
private:
    AVigilHUD& HUD;
    AVigilController& PC;
    FName& Page;
    FVigilProfile& Profile;
    const FVigilProfile& Account() const;
    UCanvas* Canvas=nullptr;
    const FVigilFrame& Frame() const;
    const FVigilFighter& Fighter() const;

    // Canvas primitives, font metrics and sprites.
    float Scale=1, X0=0, Y0=0, Magnification=1;
    Box Screen;
    double Now=0, Since=0, LastHover=0;
    TMap<FName,VigilUI::FRegion> Atlas;
    void ReadArt();
    UTexture2D* Texture(const FString& File);
    void Image(const FString& Id,Box R,Color Tint=FLinearColor::White,Box UV={0,0,1,1});
    void Fit(const FString& Id,Box R,Color Tint=FLinearColor::White,float AX=.5f,float AY=.5f);
    void Badge(const FString& Id,float X,float Y,float Radius,Color Tint=FLinearColor::White);
    void Fill(Box R,Color C);
    void Line(float X,float Y,float XX,float YY,Color C,float Width=1.5f);
    void Border(Box R,Color C,float Width=1.5f);
    void Panel(Box R,const FString& Art=TEXT("f_panel"),Color C=VigilUI::Night,float Opacity=.97f,float Corner=24);
    void Gem(float X,float Y,float Radius,Color C);
    void Rule(float X,float Y,float Width,float A=.9f);
    void Arc(float X,float Y,float Radius,float Amount,Color C,float Thickness=2,float Start=-HALF_PI);
    void Fade(float Amount=.55f);
    FSlateFontInfo Font(Face F,float PX,float Spacing=0) const;
    float Width(const FString& Value,float Size,Face F=VigilUI::Read,float Spacing=0) const;
    void Label(const FString& Value,float X,float Y,float Size,Color C=VigilUI::Paper,Face F=VigilUI::Read,
               Align A=VigilUI::Left,float MaxW=0,float Spacing=0,bool bOutline=false);
    void Caps(const FString& Value,float X,float Y,float MaxW,Align A=VigilUI::Left,Color C=VigilUI::Leaf,float Size=18,float Tracking=2.1f);
    void Paragraph(const FString& Value,Box R,float Size,Color C=VigilUI::Parchment,Align A=VigilUI::Left,Face F=VigilUI::Read);
    void Keycap(FString Key,Box R,Color C=VigilUI::Leaf);
    void Banner(const FString& Value,float Y,float Size=52);
    void Bar(Box R,float Progress,Color C,float Prior=0,const TCHAR* Art=nullptr);
    void Money(int32 Value,float X,float Y,float Size,Align A=VigilUI::Right,Color C=VigilUI::Lit);
    void Header(const FString& Title,bool bBack=true);
    void Footer(const FString& Hint=FString());
    void Speaker(FName Id);
    void Stats(Box R);
    bool Hit(const FString& Id,Box R,bool Enabled=true,bool Dial=false);
    bool Button(const FString& Id,const FString& Value,Box R,Kind Style=VigilUI::DefaultButton,bool Enabled=true,float Size=29);
    void Highlight(Box R,bool Selected=false);
    void Toast(const FString& Value);

    // Input and routing. Modal input is consumed before navigation.
    TArray<Control> Controls;
    TArray<VigilUI::FPage> History;
    TArray<FString> PlayerSaves;
    FString ActiveSave;
    bool bRecovering=false;
    void StartRecovery();
    void SaveStatus();
    FString Focus, Default, Text, Original, EditAction, Address, Message, OldNotice;
    FName Hero, State=TEXT("gilded"), Difficulty=TEXT("lamplight"), Section, Rebind, PadChoice;
    // Practice keeps its own selections and never changes the next paid night.
    FName PracticeTarget=TEXT("practice_post"), PracticeState=TEXT("gilded"), PracticeDifficulty=TEXT("lamplight");
    bool bReturnToPractice=false;
    bool bBellfounder=false,bSounder=false,bHour=false,bKeeper=false;
    bool bOriginalNight=false;
    FString NightRoute() const;
    FName ActiveWeaponSet() const;
    FName ChosenBoon, SentBoon;
    FString Deadline(const FVigilBody& Player) const;
    void SettleBoon();
    int32 Category=0, Index=0, TilePath=0, Tier=0, LastTick=-1, LastWatch=-1;
    float MX=-1000, MY=-1000;
    bool bMouse=false, bPad=false, bEditing=false, bReplace=false, bUpper=false;
    bool bSpectating=false, bNewFighter=false, bStarting=false, bCouldStart=false;
    bool bEditingConnection=false;
    Control Drag;
    float DragValue=0;
    void DragTo(float X);
    bool bTurning=false, bIgnoreRepeats=false;
    bool bPortraitView=false;
    float Turn=0;
    bool CanTurn() const;
    bool CanInspect() const;
    void TurnHint();
    double ToastUntil=0, StartedAt=0, AcceptAfter=0;
    bool CanWatch() const;
    bool HostingParty() const;
    void GuardSelection();
    bool DawnShot() const;
    bool DawnKey(FKey K,EInputEvent E);
    bool bShowingDawn=false;
    FName OldPhase, KnownPage;
    VigilUI::FDialog Dialog;

    // Review is read-only except for the explicit disposable refit fixture.
    // Its exact slot, roster and allowed command order are checked on every
    // mutation. Recovery uses only the in-memory sandbox.
    struct FReview
    {
        FString Directory, Expected, Shot, Pending, Log;
        TSharedPtr<FVigilProfile> Sandbox;
        TSharedPtr<FVigilFrame> RewardFrame;
        int32 Recoveries=0;
        int32 RefitSteps=0, RefitFunds=0;
        FString RefitSlot;
        TArray<int32> RefitUIDs;
        bool bRefit=false;
        bool bRecovery=false, bHasAlternative=false, bRewards=false;
        bool bDawn=false;
        int32 DawnSkips=0;
        bool bAccess=false, bCaptionDrawn=false;
        bool bOrigin=false;
        int32 ArrowMarks=0, AllyNeedles=0;
        int32 JamReadout=0;
        int32 Swaps=0;
        TArray<FString> Steps;
        TSet<FString> Missing;
        double At=0, Started=0, ReadyAt=-1;
        int32 Next=0, Captures=0, Draws=0, Errors=0;
        bool bExit=false;
    };
    TUniquePtr<FReview> Review;
    void BeginReview();
    bool SampleRewards(const FString& Scenario);
    bool SampleDawn(const FString& Scenario);
    bool SampleAccess(const FString& Scenario);
    bool SampleOrigin(const FString& Scenario);
    bool ReviewSwap(const FString& Arg);
    bool CheckRefit(bool CheckPreview) const;
    bool ChangeRefit(FName Command,const FString& Arg);
    void UpdateReview();
    void EndReview(FString Reason=FString());
    void Enter(FName Next,const FString& Initial=FString(),bool Push=true);
    void Back();
    void Go(FName Next,const FString& Initial=FString());
    void Sync();
    void Hover();
    void Select(const FString& Id,bool Audio=true);
    void RequireFocus();
    void Traverse(int32 D);
    void Navigate(int32 X,int32 Y);
    void Execute(FString Action,int32 Delta=0,bool Confirmed=false);
    void Ask(const FString& Action,const FString& Title,const FString& Message,const FString& Yes,const FString& Art,bool Danger=false);
    void CloseDialog();
    void BeginText(const FString& Action,const FString& Existing);
    void FinishText(bool Commit);
    void Cue(FName Sound);
    bool Change(FName Command,const FString& Argument=FString());
    FString Bind(FName Action) const;
    FString ChargeKey() const;
    FString UseKey() const;
    FString Prompt(const TCHAR* Keyboard,const TCHAR* Pad) const;
    void Adjust(const FString& Action,int32 Step);

    // Narthex and campaign.
    void DrawMenu();
    void Title();
    void Fighters();
    void Narthex();
    void Night();
    void Practice();
    void MoveList();
    void PracticeBreak(bool Paused);
    void PracticeTotals(Box R,bool Compact);
    void PracticeOverlay();
    void DefenceOverlay(const FVigilBody& Me);
    void ReserveBossHeads(const VigilNoon::FLayout& Noon);
    void NoonHint(const FVigilBody& Me,const VigilNoon::FLayout& Noon,int32 JamRemaining);
    void NameHint(const FVigilBody& Me,const FVigilBody& Keeper);
    void NameMarker(const FVector& Point,bool Lamp,FVector2D& Marked);
    void Company();
    void Waiting();
    void Settings();
    void ControllerSettings();
    void SavedProfiles();
    void Pause();
    void Mirror();
    void Customise();
    void Dress();
    void Armoury();
    void FighterStage(const FString& Heading);
    void Refit();
    void Market();
    void Stash();
    void Inventory(const TArray<FVigilGear>& Source,bool FromStash);
    void ItemSocket(const FVigilItem& Data,Box R);
    void Item(const FVigilItem& Data,const FVigilGear* Gear,Box R);
    void Talents();
    void Offers();
    void Results();
    void Confirmation();
    void TextEntry();
    void Status();

    // Combat overlay. All time here follows the rendered simulation, including
    // pauses. Nothing in these caches modifies an entity or predicts an event.
    struct FCaption
    {
        FName Topic;
        FString Line, Bearing;
        int32 Rank=0, Born=0, Until=0, Cooldown=0, LastStart=0;
        bool bUrgent=false;
        int32 Placement=INDEX_NONE;
    };
    FCaption Caption, Queued;
    TMap<FName,int32> RepeatAfter;
    int32 CaptionTick=-1, CaptionWatch=-1, CaptionLamps=-1, CaptionListener=0;
    bool bTide=false;
    void Listen(const FVigilFrame& Data);
    void Subtitle();
    TArray<VigilUI::FNumber> Numbers;
    TArray<Box> Occupied;
    TArray<Box,TInlineAllocator<8>> RescuePanels;
    TMap<int32,VigilUI::FBar> Bars;
    int32 HitAt=-200, PerfectAt=-200, DodgeAt=-200, HealAt=-200, CastAt=-200, WatchParty=0;
    int32 CastDuration=156;
    int32 JamAt=INDEX_NONE;
    int32 FirstToll=INDEX_NONE;
    int32 RescueSlot=INDEX_NONE;
    TMap<FString,uint8> Lessons;
    TArray<int32,TInlineAllocator<4>> EchoIds;
    FString PerfectText, Callout;
    FVector2D Reticle=FVector2D::ZeroVector;
    void Observe(const FVigilFrame& Data);
    void Push(const FVigilEvent& E,const FVigilFrame& Data);
    float Ghost(const FVigilBody& B,int32 Tick);
    bool Project(const FVector& P,FVector2D& Location) const;
    FVector2D Edge(const FVector& P,float MarginX,float MarginY) const;
    void Fight();
    void FirstNight(const FVigilBody& Me);
    FString ExecutionHint(const FVigilBody& Me) const;
    Box NearTarget(const FVector& Point,float W,float H) const;
    bool BossPlate();
    void Combatants(const FVigilBody& Me);
    void Feedback();
    void Threats(const FVigilBody& Me);
    void Needle(FVector2D Centre,FVector2D Dir,float Radius,Color BrightHalf,Color Shade);
    void Party(const FVigilBody& Me);
    void Vitals(const FVigilBody& Me);
    void Skills(const FVigilBody& Me);
    void CountIn(bool HasPlate);
    void Aiming(const FVigilBody& Me);
};

