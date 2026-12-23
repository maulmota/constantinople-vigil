#include "VigilController.h"
#include "VigilClient.h"
#include "VigilHUD.h"
#include "VigilMode.h"
#include "VigilBot.h"
#include "VigilDeck.h"
#include "Misc/Parse.h"
#include "Misc/CommandLine.h"
#include "VigilWire.h"
#include "VigilCompany.h"
#include "VigilDrill.h"
#include "VigilCombat.h"
#include "VigilArena.h"
#include "VigilKeeper.h"
#include "VigilSkills.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/Pawn.h"
#include "Framework/Application/SlateApplication.h"

bool FVigilClient::FTrigger::Update(bool Axis,float Value,float Threshold,bool& Down,bool& Duplicate)
{
    // Some pads report one squeeze twice, first as an axis and then a key.
    const bool Before=Digital || Analog;
    const bool WasHigh=Axis ? Analog : Digital;
    if (Axis) Analog=Value>(Analog ? Threshold-.08f : Threshold);
    else Digital=Value>0;
    Down=Digital || Analog;
    // A backend may batch all axis reports before the digital key reports.
    // Mirror the held level, but count the second stream's pulse only once.
    const uint8 Source=Axis ? 1 : 2;
    Duplicate=!Before && Down && Sources && !(Sources&Source);
    if (!WasHigh && (Axis ? Analog : Digital)) Sources|=Source;
    return Before!=Down;
}

void FVigilClient::ResetAccess()
{
    // A neutral sample would release a live heavy on the host. Preserve the
    // cancellation across pause and resume even when neither advances a tick.
    const bool Cancel=Access.Cancel || Access.SentHeavy || Access.SawCharge;
    Access=FAccess();
    Access.Cancel=Cancel;
    Access.Flicked=true;
    LeftTrigger.Sources=RightTrigger.Sources=0;
    Guard=Sprint=false;
    Edges=PadPresses=0;
    InputClock=0;
    Guest.Release();
}

namespace
{
    namespace Button=VigilButton;
    // Local roles. Only the combat buttons and the validated interaction
    // payload are written to an intent.
    constexpr int32 Modifier=1<<11, LockButton=1<<12;
    constexpr int32 Faces=Button::SkillQ|Button::SkillE|Button::SkillR;
    constexpr int32 MaxTarget=Button::InteractTargetMask>>Button::InteractTargetShift;

    float Stick(const UPlayerInput* Input,const FKey& Key,float DeadZone)
    {
        // GetKeyValue applies a second engine dead zone. Rescale the raw
        // input once, preserving full deflection at either end.
        const float Raw=Input ? Input->GetRawKeyValue(Key) : 0.f;
        if (!FMath::IsFinite(Raw)) return 0.f;
        const float V=FMath::Clamp(Raw,-1.f,1.f);
        const float D=FMath::Clamp(DeadZone,.04f,.35f);
        return FMath::Abs(V)<=D ? 0.f : (V-D*FMath::Sign(V))/(1.f-D);
    }

    bool CanControl(FVigilClient& C,const FVigilFrame& F,int32 Id,APawn* Pawn,bool Menu)
    {
        const auto* P=Id ? F.Find(Id) : nullptr;
        const bool Enabled=P && P->Live() && F.Fighting() && !F.Paused && !Menu && !C.Menu && !C.bFreezeControls;
        if (C.ControlId!=Id || C.ControlPawn.Get()!=Pawn || C.ControlPawn.IsStale() || (!Enabled && C.Access.Active))
        {
            C.ResetAccess();
            if (C.ControlId!=Id)
            {
                C.Access.Cancel=false;
                C.CancelSequence=0;
            }
            C.ControlId=Id;
            C.ControlPawn=Pawn;
        }
        C.Access.Active=Enabled;
        return Enabled;
    }

    int32 PadRole(const FVigilSettings& S,const FKey& Key)
    {
        // Invert the permutation once per physical event. A remapped trigger
        // can be either half of a chord, including a short analog tap.
        const auto* Mapped=S.PadKeys.FindKey(Key.GetFName());
        const FKey K=Mapped ? FKey(*Mapped) : Key;
        if (K==EKeys::Gamepad_LeftShoulder) return Button::Guard;
        if (K==EKeys::Gamepad_RightShoulder) return Button::Light;
        if (K==EKeys::Gamepad_LeftTrigger) return Modifier;
        if (K==EKeys::Gamepad_RightTrigger) return Button::HeavyHold;
        if (K==EKeys::Gamepad_FaceButton_Left) return Button::SkillQ;
        if (K==EKeys::Gamepad_FaceButton_Top) return Button::SkillE;
        if (K==EKeys::Gamepad_FaceButton_Right) return Button::SkillR;
        if (K==EKeys::Gamepad_DPad_Up) return Button::Flask;
        if (K==EKeys::Gamepad_LeftThumbstick) return Button::Sprint;
        if (K==EKeys::Gamepad_RightThumbstick) return LockButton;
        return 0;
    }

    int32 KeyRole(const FVigilSettings& S,const FKey& Key)
    {
        const auto* Role=S.Keys.FindKey(Key.GetFName());
        if (!Role) return Key==EKeys::MiddleMouseButton ? LockButton : 0;
        if (*Role==TEXT("attack")) return Button::Light;
        if (*Role==TEXT("heavy")) return Button::HeavyHold;
        if (*Role==TEXT("guard")) return Button::Guard;
        if (*Role==TEXT("dodge")) return Button::Dodge;
        if (*Role==TEXT("q")) return Button::SkillQ;
        if (*Role==TEXT("e")) return Button::SkillE;
        if (*Role==TEXT("r")) return Button::SkillR;
        if (*Role==TEXT("flask")) return Button::Flask;
        if (*Role==TEXT("interact")) return Button::Interact;
        if (*Role==TEXT("lock")) return LockButton;
        return 0;
    }

    constexpr int32 Lamps=UE_ARRAY_COUNT(VigilCombat::Detail::Lamps);
    static_assert(Lamps==12 && MaxTarget==0xfffff,"Interaction IDs must match the host command format");
    bool Reachable(const FVigilFrame& F,const FVigilBody& P,int32 Target)
    {
        if (Target<=0 || Target>MaxTarget) return false;
        if (Target<=Lamps)
        {
            const auto& Lamp=VigilCombat::Detail::Lamps[Target-1];
            const int32 Unavailable=F.Lamps|VigilKeeper::LockedLamps(F);
            return !(Unavailable&(1<<(Target-1))) && FMath::Square(P.X-Lamp.X)+FMath::Square(P.Z-Lamp.Z)<=4.f &&
                !VigilArena::Blocked(F,P.X,P.Z,Lamp.X,Lamp.Z);
        }
        const auto* Ally=F.Find(Target-Lamps);
        return Ally && Ally->Id!=P.Id && Ally->IsHero() && !Ally->Out && !Ally->RungOut && Ally->DownUntil>F.Tick &&
            FMath::Square(P.X-Ally->X)+FMath::Square(P.Z-Ally->Z)<=4.f && !VigilArena::Blocked(F,P.X,P.Z,Ally->X,Ally->Z);
    }

    int32 Interaction(const FVigilFrame& F,int32 Id)
    {
        const auto* P=F.Find(Id);
        if (!P || !P->Live()) return 0;
        // Rescue takes precedence if a downed ally is beside an unlit lamp.
        for (const auto& B:F.Bodies)
            if (B.DownUntil && B.Id>0 && B.Id<=MaxTarget-Lamps && Reachable(F,*P,B.Id+Lamps)) return B.Id+Lamps;
        for (int32 Target=1;Target<=Lamps;++Target)
            if (Reachable(F,*P,Target)) return Target;
        return 0; // An empty press cannot arm some later interaction.
    }

    void Use(FVigilClient::FAccess& A,bool Toggle,int32 Target)
    {
        if (Toggle) A.UseTarget=A.UseTarget ? 0 : Target;
        else A.UseEdge=true;
    }

    void ResolveChords(FVigilClient& C,const FVigilSettings& S)
    {
        auto& A=C.Access;
        // The modifier may be pressed after a face tap in the same frame,
        // or released before PlayerTick commits either event.
        const bool Modified=A.ModifierSeen || (A.Pad&Modifier);
        if (C.PadPresses&Button::SkillQ)
        {
            A.FaceUse=!Modified && (A.Pad&Button::SkillQ);
            if (!Modified) Use(A,S.bToggleInteract,A.FaceTarget);
        }
        if (Modified) C.Edges|=C.PadPresses;
        else if (C.PadPresses&Button::SkillR) C.Edges|=Button::Dodge;
        C.PadPresses=0;
        A.ModifierSeen=false;
    }

    void ButtonEvent(FVigilClient& C,const FVigilFrame& F,const FVigilSettings& S,int32 Role,bool Pad,bool Down,bool Duplicate)
    {
        auto& A=C.Access;
        int32& Held=Pad ? A.Pad : A.Keys;
        if (!Down)
        {
            Held&=~Role;
            if (Pad && Role==Button::SkillQ) A.FaceUse=false;
            return;
        }
        if (!Role || (Held&Role)) return;
        Held|=Role;
        if (Duplicate) return;
        if (Pad && (Role&Faces))
        {
            C.PadPresses|=Role;
            A.ModifierSeen|=(A.Pad&Modifier)!=0;
            if (Role==Button::SkillQ && S.bToggleInteract) A.FaceTarget=Interaction(F,C.ControlId);
        }
        else if (Role==Modifier)
        {
            A.ModifierSeen=true;
            A.FaceUse=false;
        }
        else if (Role==LockButton) C.Camera.ToggleLock(F);
        else if (Role==Button::Sprint) C.Sprint=true;
        else if (Role==Button::Guard)
        {
            A.GuardEdge=true;
            if (S.bToggleGuard) C.Guard=!C.Guard;
        }
        else if (Role==Button::HeavyHold)
        {
            if (S.bToggleCharge) A.Charging=!A.Charging;
            // Even a complete tap between two samples gets one held tick.
            if (!S.bToggleCharge || A.Charging) A.ChargeEdge=true;
        }
        else if (Role==Button::Interact)
            Use(A,S.bToggleInteract,S.bToggleInteract ? Interaction(F,C.ControlId) : 0);
        else C.Edges|=Role;
    }

    // Optional playtest policy. Only pick legal offers, using the same
    // action as a player. The simulation and the draft never see this flag.
    FName PreferredBoon(const FVigilBody& B)
    {
        static const bool Favor=FParse::Param(FCommandLine::Get(),TEXT("VigilQA")) &&
            FParse::Param(FCommandLine::Get(),TEXT("VigilFavorSignature"));
        if (Favor)
        {
            const FName Special=VigilDeck::Signature(B.Kind);
            if (!Special.IsNone() && B.Offers.Contains(Special)) return Special;
        }
        return B.Offers[0];
    }
    void Pick(FVigilSim& Sim,const FVigilBody& B,int32 RingAt)
    {
        if (Sim.Phase==TEXT("boon") && B.Picked.IsNone() && !B.Offers.IsEmpty() && Sim.Tick-Sim.DecisionAt>70)
            Sim.Choose(B.Id,TEXT("boon"),PreferredBoon(B));
        if (Sim.Phase==TEXT("choice") && B.Vote.IsNone() && Sim.Tick-Sim.DecisionAt>90 && !Sim.OathOffers.IsEmpty())
        {
            if (Sim.Watch<RingAt) Sim.Choose(B.Id,TEXT("oath"),Sim.OathOffers[0]);
            else Sim.Choose(B.Id,TEXT("ring"));
        }
    }

    FVigilCompany* JoinedRoom(AVigilController& PC,const FVigilClient& C)
    {
        auto* Mode=C.bRemote ? PC.GetWorld()->GetAuthGameMode<AVigilMode>() : nullptr;
        return Mode && Mode->Room && Mode->Room->bJoining ? Mode->Room.Get() : nullptr;
    }

    bool AwaitingHost(const FVigilCompany* Room)
    {
        return Room && (Room->bHostLost || Room->bAwaitingView);
    }
}

void AVigilController::SuspendControls()
{
    if (!Client || !Client->Loaded || Client->IsTest || !IsLocalController()) return;
    auto* Display=Cast<AVigilHUD>(GetHUD());
    if (Display) Display->CancelMenuInput();
    const bool Playing=Visible.Fighting() && !Visible.Paused && !Client->Menu;
    Client->ResetAccess();
    if (PlayerInput) PlayerInput->FlushPressedKeys();
    if (!Playing) return;
    // The ordinary menu path pauses a solo night and keeps online peers live.
    if (Display && !Display->InMenu()) Display->HandleKey(EKeys::Escape,IE_Pressed);
    else if (!Display) Menu(TEXT("pause"));
}

void AVigilController::ResetControl(bool InMenu)
{
    if (!Client) return;
    auto& C=*Client;
    C.Menu=InMenu; C.SetInput=true;
    C.ResetAccess();
    if (PlayerInput) PlayerInput->FlushPressedKeys();
    if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized()) return;
    SetShowMouseCursor(InMenu);
    if (InMenu)
    {
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        SetInputMode(Mode);
    }
    else
    {
        FInputModeGameOnly Mode;
        Mode.SetConsumeCaptureMouseDown(false);
        SetInputMode(Mode);
    }
}

bool AVigilController::InputKey(const FInputKeyEventArgs& Args)
{
    if (!Client || !Client->Loaded) return Super::InputKey(Args);
    // Neutral releases must still reach the controller. A press carried
    // through the cut must never spend a card or exit a rehearsal.
    if (Client->Victory.Showing() && Args.Event!=IE_Released) return true;
    auto& C=*Client;
    const FKey Key=Args.Key;
    if (Args.Event==IE_Pressed || (Args.Event==IE_Axis && FMath::Abs(Args.AmountDepressed)>.18f))
    {
        C.bPadActive=Key.IsGamepadKey();
        if (C.bPadActive && C.ActivePad!=Args.InputDevice)
        {
            // A removed device may never send its final trigger-up event.
            if (C.ActivePad!=INPUTDEVICEID_NONE) C.ResetAccess();
            C.LeftTrigger=C.RightTrigger=FVigilClient::FTrigger();
            C.ActivePad=Args.InputDevice;
        }
    }
    // Menu commands always see the original physical key, including Back.
    auto* UI=Cast<AVigilHUD>(GetHUD());
    const bool Axis=Args.Event==IE_Axis;
    const bool Handled=!Axis && UI && UI->HandleKey(Key,Args.Event);
    bool Down=Args.Event==IE_Pressed || Args.Event==IE_DoubleClick;
    bool Changed=Down || Args.Event==IE_Released, Duplicate=false;
    FKey Physical=Key;
    if (Axis || Changed)
    {
        const bool Left=Key==EKeys::Gamepad_LeftTriggerAxis || Key==EKeys::Gamepad_LeftTrigger;
        const bool Right=Key==EKeys::Gamepad_RightTriggerAxis || Key==EKeys::Gamepad_RightTrigger;
        if (Left || Right)
        {
            Physical=Left ? EKeys::Gamepad_LeftTrigger : EKeys::Gamepad_RightTrigger;
            auto& Trigger=Left ? C.LeftTrigger : C.RightTrigger;
            Changed=Trigger.Update(Axis,Axis ? Args.AmountDepressed : float(Down),Left ? .35f : .25f,Down,Duplicate);
        }
    }
    if (Handled) return true;
    if (Changed && !C.Auto && CanControl(C,Visible,FighterId,GetPawn(),
        (UI && UI->InMenu()) || AwaitingHost(JoinedRoom(*this,C))))
    {
        const auto& S=C.IsTest && C.Hands && C.AccessProbe ? *C.AccessProbe : Profile.Settings;
        const bool Pad=Physical.IsGamepadKey();
        if (Down && C.Camera.Lock && (Key==EKeys::MouseScrollUp || Key==EKeys::MouseScrollDown) &&
            !S.Keys.FindKey(Key.GetFName()))
            C.Camera.StepLock(Visible,Key==EKeys::MouseScrollUp ? 1 : -1);
        else ButtonEvent(C,Visible,S,Pad ? PadRole(S,Physical) : KeyRole(S,Physical),Pad,Down,Duplicate);
    }
    return Super::InputKey(Args);
}

void AVigilController::PlayerTick(float DeltaSeconds)
{
    Super::PlayerTick(DeltaSeconds);
    if (Client && Client->Loaded) LocalInput(DeltaSeconds);
}

void AVigilController::LocalInput(float Dt)
{
    auto& C=*Client;
    auto* UI=Cast<AVigilHUD>(GetHUD());
    const bool MenuWanted=(!Visible.Fighting() && !C.Victory.Showing()) || Visible.Paused || (UI && UI->InMenu() && !C.Auto);
    if (MenuWanted!=C.Menu || !C.SetInput) ResetControl(MenuWanted);
    auto* Room=JoinedRoom(*this,C);
    if (AwaitingHost(Room))
    {
        if (C.Access.Active) C.ResetAccess();
        return;
    }
    if (!C.Auto && CanControl(C,Visible,FighterId,GetPawn(),MenuWanted))
    {
        const auto& S=C.IsTest && C.Hands && C.AccessProbe ? *C.AccessProbe : Profile.Settings;
        ResolveChords(C,S);
        // The original 0.0022 radian scale expects counts, before the engine's 0.07 sensitivity.
        float Mx=PlayerInput ? PlayerInput->GetRawKeyValue(EKeys::MouseX) : 0.f;
        float My=PlayerInput ? PlayerInput->GetRawKeyValue(EKeys::MouseY) : 0.f;
        float Right=Stick(PlayerInput,EKeys::Gamepad_RightX,S.DeadZone);
        const float Up=Stick(PlayerInput,EKeys::Gamepad_RightY,S.DeadZone);
        if (FMath::Abs(Right)<.32f) C.Access.Flicked=false;
        if (FMath::Abs(Right)>=.72f && FMath::Abs(Right)>FMath::Abs(Up))
        {
            if (!C.Access.Flicked && C.Camera.Lock) C.Camera.StepLock(Visible,Right>0 ? 1 : -1);
            C.Access.Flicked=true;
        }
        if (C.Camera.Lock && C.Access.Flicked) Right=0;
        if (!FMath::IsFinite(Mx) || !FMath::IsFinite(My) || FMath::Abs(Mx)>400 || FMath::Abs(My)>400) Mx=My=0;
        C.Camera.Yaw-=S.Sensitivity*.0022f*Mx+S.StickSensitivity*Right*FMath::Abs(Right)*3.4f*Dt;
        C.Camera.Pitch-=(S.bInvert?-1.f:1.f)*(S.Sensitivity*.0022f*My+S.StickSensitivity*Up*FMath::Abs(Up)*2.2f*Dt);
    }
    if (!C.bRemote || !FighterId) return;
    if (C.Auto && C.B.Local())
    {
        if (C.B.Phase==TEXT("waiting") && !C.B.Local()->Ready && C.ControlAt!=0)
        { C.ControlAt=0; SendDecision(TEXT("ready"),TEXT("1")); }
        if (C.B.Phase==TEXT("boon") && !C.B.Local()->Offers.IsEmpty() && C.ControlAt!=C.B.Until)
        { C.ControlAt=C.B.Until; SendDecision(TEXT("boon"),PreferredBoon(*C.B.Local())); }
        if (C.B.Phase==TEXT("choice") && !C.B.OathOffers.IsEmpty() && C.ControlAt!=C.B.Until)
        {
            C.ControlAt=C.B.Until;
            if (C.B.Watch>=C.AutoRing) SendDecision(TEXT("ring"),NAME_None);
            else SendDecision(TEXT("oath"),C.B.OathOffers[0]);
        }
    }
    if (!C.B.Fighting()) { C.InputClock=0; C.CancelSequence=0; return; }
    C.InputClock+=FMath::Min(Dt,.2f);
    if (C.InputClock>=Vigil::Dt || C.Edges || C.Access.Cancel || C.Access.GuardEdge || C.Access.ChargeEdge)
    {
        // A 30 Hz client sends two movement steps. A button edge can arrive
        // sooner than one step, and must not add an extra tick of movement.
        const int32 Steps=FMath::Clamp(FMath::FloorToInt(C.InputClock/Vigil::Dt),0,12);
        C.InputClock=FMath::Fmod(C.InputClock,Vigil::Dt);
        const auto Intent=Sample(C.B);
        const bool HeldChanged=C.Guest.Moves.IsEmpty() ||
            ((Intent.Buttons^C.Guest.Moves.Last().Input.Buttons)&~Button::Presses)!=0;
        C.Guest.Command(Intent,Steps);
        if (Room) Room->SendIntent(Intent);
        else
        {
            // A later neutral UDP update must not overtake a reliable cancel
            // and release the strike. Preserve ordering until the host samples it.
            const auto* P=C.B.Find(FighterId);
            if (!P || !P->Live() || P->LastSeq>=C.CancelSequence) C.CancelSequence=0;
            if (Intent.Buttons&Button::CancelCharge) C.CancelSequence=Intent.Seq;
            // Send transitions immediately, but only one in four ordinary
            // movement updates while a frozen fighter delays acknowledgements.
            if (C.CancelSequence && !HeldChanged && !(Intent.Buttons&Button::Presses) && (Intent.Seq-C.CancelSequence)%4) return;
            if ((Intent.Buttons&Button::Presses) || C.CancelSequence)
                ServerPress(Intent.Seq,Intent.Mx,Intent.Mz,Intent.Aim,Intent.Buttons,Intent.LockId,C.B.Tick);
            else ServerIntent(Intent.Seq,Intent.Mx,Intent.Mz,Intent.Aim,Intent.Buttons,Intent.LockId);
        }
    }
}

FVigilInput AVigilController::Sample(const FVigilFrame& State)
{
    auto& C=*Client;
    C.LeftTrigger.Sources=C.RightTrigger.Sources=0;
    FVigilInput I;
    I.Seq=++C.Seq; I.Aim=C.Camera.Yaw; I.LockId=C.Camera.Lock;
    if (C.Auto)
    {
        I=VigilBot::Command(State,FighterId); I.Seq=C.Seq;
        if (State.Fighting() && FMath::IsFinite(I.Aim))
            C.Camera.Yaw=FMath::UnwindRadians(C.Camera.Yaw+.12f*FMath::UnwindRadians(I.Aim-C.Camera.Yaw));
        return I;
    }
    auto* UI=Cast<AVigilHUD>(GetHUD());
    if (!CanControl(C,State,FighterId,GetPawn(),UI && UI->InMenu()))
    {
        if (C.Access.Cancel) { I.Buttons=Button::CancelCharge; C.Access.Cancel=false; }
        return I;
    }
    const auto& S=C.IsTest && C.Hands && C.AccessProbe ? *C.AccessProbe : Profile.Settings;
    auto& A=C.Access;
    const auto& P=*State.Find(FighterId);
    ResolveChords(C,S);
    auto Down=[&](FName Action){ return IsInputKeyDown(FKey(S.Keys.FindRef(Action))); };
    const float Lx=Stick(PlayerInput,EKeys::Gamepad_LeftX,S.DeadZone);
    const float Ly=Stick(PlayerInput,EKeys::Gamepad_LeftY,S.DeadZone);
    float Right=(int32(Down(TEXT("right")))-int32(Down(TEXT("left"))))+Lx;
    float Forward=(int32(Down(TEXT("forward")))-int32(Down(TEXT("back"))))+Ly;
    const float Norm=FMath::Max(1.f,FMath::Sqrt(Right*Right+Forward*Forward));
    Right/=Norm; Forward/=Norm;
    const float Direction=C.Camera.MovementYaw(State,FighterId);
    const float Fx=FMath::Sin(Direction), Fz=FMath::Cos(Direction);
    I.Mx=Fx*Forward-Fz*Right;
    I.Mz=Fz*Forward+Fx*Right;
    I.Aim=C.Camera.Bearing(State,FighterId);
    I.Buttons=C.Edges; C.Edges=0;
    const bool Defend=A.GuardEdge || (I.Buttons&Button::Dodge);
    if (Defend || (I.Buttons&(Button::Light|Faces|Button::Flask)) || A.ChargeEdge || A.Charging)
        A.UseTarget=0;
    if (S.bToggleCharge && Defend)
    {
        A.Cancel|=A.SentHeavy || P.Action==TEXT("charge");
        A.Charging=A.ChargeEdge=false;
    }
    if (A.ChargeEdge)
    {
        A.ChargeSequence=I.Seq;
        A.ChargeExpiry=0;
        A.SawCharge=false;
    }
    // A blocked start gets the ordinary 12-tick action buffer. Count only
    // after acknowledgement, so a slow return path cannot expire a new press.
    if (A.Charging && (!C.bRemote || P.LastSeq>=A.ChargeSequence))
    {
        if (P.Action==TEXT("charge")) A.SawCharge=true;
        else if (A.SawCharge || (A.ChargeExpiry && State.Tick>A.ChargeExpiry)) A.Cancel=true;
        else if (!A.ChargeExpiry) A.ChargeExpiry=State.Tick+12;
    }
    if (A.Cancel)
    {
        I.Buttons=(I.Buttons&Button::Dodge)|Button::CancelCharge;
        A.Charging=false;
        A.UseTarget=0;
    }
    if (!A.Charging) A.SawCharge=false;
    if (S.bToggleGuard ? C.Guard : (A.GuardEdge || ((A.Keys|A.Pad)&Button::Guard)))
        I.Buttons|=Button::Guard;
    const bool HeldHeavy=((A.Keys|A.Pad)&Button::HeavyHold) || (A.Keys&Button::Light);
    if (!A.Cancel && (A.ChargeEdge || (S.bToggleCharge ? A.Charging : HeldHeavy)))
        I.Buttons|=Button::HeavyHold;
    A.SentHeavy=(I.Buttons&Button::HeavyHold)!=0;
    if (S.bToggleInteract)
    {
        if (A.SentHeavy || P.Action==TEXT("charge") || !Reachable(State,P,A.UseTarget)) A.UseTarget=0;
        if (A.UseTarget)
            I.Buttons|=Button::Interact|(A.UseTarget<<Button::InteractTargetShift);
    }
    else if (!A.Cancel && (A.UseEdge || (A.Keys&Button::Interact) || (A.FaceUse && !(A.Pad&Modifier))))
        I.Buttons|=Button::Interact;
    A.Cancel=A.GuardEdge=A.ChargeEdge=A.UseEdge=false;
    if (C.Hands)
    {
        C.HandsPresses|=I.Buttons;
        C.LastMoveAxis=FMath::Max(C.LastMoveAxis,FMath::Sqrt(I.Mx*I.Mx+I.Mz*I.Mz));
    }
    if (Lx*Lx+Ly*Ly<.09f) C.Sprint=false;
    if (C.Sprint || Down(TEXT("sprint"))) I.Buttons|=VigilButton::Sprint;
    return I;
}

void AVigilController::ControlStep(FVigilSim& Sim)
{
    if (!FighterId)
    {
        if (Client && Client->ControlId) CanControl(*Client,Sim,0,GetPawn(),true);
        if (!IsLocalController()) { Remote=FVigilInput(); LastPress=0; Silence=0; }
        return;
    }
    if (!IsLocalController())
    {
        Silence+=Vigil::Dt;
        if (Silence>.32f)
        {
            Remote.Mx=Remote.Mz=0;
            Remote.Buttons=(Remote.Buttons&(Button::HeavyHold|Button::CancelCharge)) ? Button::CancelCharge : 0;
        }
        if (Sim.Fighting()) Sim.Input(FighterId,Remote);
        Remote.Buttons&=~VigilButton::Presses;
        return;
    }
    if (!Client) return;
    auto& C=*Client;
    if (C.IsTest && !Sim.Online && !C.Drill.IsNone())
    {
        if (VigilDrill::Input(Sim,FighterId,C.Drill)) { C.Camera=FVigilCamera(); C.Pending.Reset(); }
        return;
    }
    if (Sim.Phase==TEXT("waiting") && C.AutoStart>0 && Sim.Tick>=C.AutoStart*60 && !C.bAutostarted)
    {
        C.bAutostarted=true;
        if (auto* M=GetWorld()->GetAuthGameMode<AVigilMode>()) M->BeginNight(C.FirstWatch,C.BossOnly);
    }
    if (Sim.Fighting()) Sim.Input(FighterId,Sample(Sim));
    else if (C.Auto) if (const auto* P=Sim.Find(FighterId)) Pick(Sim,*P,C.AutoRing);
    if (!Sim.Online && C.PartySize>1)
    {
        for (auto& P:Sim.Bodies) if (P.IsHero() && P.Id!=FighterId)
        {
            if (Sim.Fighting()) Sim.Input(P.Id,VigilBot::Command(Sim,P.Id));
            else Pick(Sim,P,C.AutoRing);
        }
    }
}

void AVigilController::SendDecision(FName Command,FName Value)
{
    if (auto* M=GetWorld()->GetAuthGameMode<AVigilMode>(); M && M->Room && M->Room->bJoining)
    {
        if (Client && !M->Room->Decide(Client->B,Command,Value)) Client->ControlAt=-1;
        return;
    }
    ServerDecide(Command,Value);
}

void AVigilController::ServerIntent_Implementation(int32 Seq,float X,float Z,float Aim,int32 Buttons,int32 LockId)
{
    if (!FighterId || Seq<=Remote.Seq || Buttons<0 || !FMath::IsFinite(X) || !FMath::IsFinite(Z) ||
        !FMath::IsFinite(Aim) || FMath::Abs(Aim)>100.f) return;
    const int32 Buffered=Remote.Buttons&Button::Presses;
    int32 Held=Buttons&(Button::HeavyHold|Button::Guard|Button::Interact|Button::Sprint);
    if (Held&Button::Interact)
    {
        const int32 Target=(Buttons&Button::InteractTargetMask)>>Button::InteractTargetShift;
        if (Target)
        {
            const auto* Mode=GetWorld()->GetAuthGameMode<AVigilMode>();
            const auto* P=Mode ? Mode->Sim.Find(FighterId) : nullptr;
            if (P && P->Live() && Reachable(Mode->Sim,*P,Target)) Held|=Target<<Button::InteractTargetShift;
            else Held&=~Button::Interact; // Never downgrade a forged target to generic use.
        }
    }
    if (Buffered&Button::CancelCharge) Held&=Button::Guard|Button::Sprint;
    Remote={Seq,FMath::Clamp(X,-1.f,1.f),FMath::Clamp(Z,-1.f,1.f),Aim,Held|Buffered,FMath::Max(0,LockId)};
    Silence=0;
}
void AVigilController::ServerPress_Implementation(int32 Seq,float X,float Z,float Aim,int32 Buttons,int32 LockId,int32 SourceTick)
{
    // Reliable edges may follow newer movement. Never rewind movement to apply
    // a late press. Discard actions older than the one-second input window.
    const auto* Mode=GetWorld()->GetAuthGameMode<AVigilMode>();
    if (!Mode || !FighterId || !Mode->Sim.Fighting() || Seq<=LastPress || SourceTick<0 || Buttons<0 ||
        SourceTick>Mode->Sim.Tick || Mode->Sim.Tick-SourceTick>60 ||
        !FMath::IsFinite(X) || !FMath::IsFinite(Z) || !FMath::IsFinite(Aim) || FMath::Abs(Aim)>100.f) return;
    LastPress=Seq;
    if (Seq>Remote.Seq) ServerIntent_Implementation(Seq,X,Z,Aim,Buttons,LockId);
    if (Buttons&Button::CancelCharge)
    {
        Remote.Buttons&=Button::Guard|Button::Sprint;
        Remote.Buttons|=Button::CancelCharge|(Buttons&Button::Dodge);
    }
    else Remote.Buttons|=Buttons&Button::Presses;
}
void AVigilController::ServerJoin_Implementation(const TArray<uint8>& Data)
{
    auto* M=GetWorld()->GetAuthGameMode<AVigilMode>();
    if (!M || FighterId || !M->Sim.Online || IsLocalController()) return;
    FVigilBuild Build;
    FString Name;
    if (!VigilWire::ReadBuild(Data,Build,Name))
    {
        ClientReason(TEXT("This fighter could not be verified. Select another fighter and reconnect."));
        return;
    }
    if (M->Sim.Original && !Vigil::FirstHero(Build.Hero))
    {
        ClientReason(TEXT("This room plays the original night. Select Martim, Eudokia or Thekla."));
        return;
    }
    M->Enter(*this,Build,Name);
    if (!FighterId) ClientReason(TEXT("The room is full or the Watch has started. Try between Watches."));
}
void AVigilController::ServerDecide_Implementation(FName Command,FName Value)
{
    auto* M=GetWorld()->GetAuthGameMode<AVigilMode>();
    if (M && FighterId && M->Sim.Online && Command!=TEXT("start") && M->Sim.Choose(FighterId,Command,Value))
        M->Broadcast(true);
}
void AVigilController::ClientReason_Implementation(const FString& Message)
{
    if (auto* Instance=GetGameInstance<UVigilGameInstance>()) Instance->Alert=Message;
    UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true);
}

void AVigilController::SendView(const TArray<uint8>& Bytes,bool Critical)
{
    if (Critical) ClientStory(Bytes,FighterId);
    else ClientView(Bytes,FighterId);
}
void AVigilController::ClientStory_Implementation(const TArray<uint8>& Data,int32 Id) { AcceptView(Data,Id); }
void AVigilController::ClientView_Implementation(const TArray<uint8>& Data,int32 Id) { AcceptView(Data,Id); }

void AVigilController::AcceptView(const TArray<uint8>& Data,int32 Id)
{
    if (!Client) return;
    auto& C=*Client;
    FVigilFrame State;
    if (!VigilWire::Decode(Data,State) || !State.Find(Id)) return;
    if (C.SnapshotCount && (State.Tick<C.B.Tick || State.EventSequence<C.B.EventSequence)) return;
    if (!C.SnapshotCount || Id!=FighterId || C.B.NightId!=State.NightId)
    {
        C.Guest.Reset();
        FVigilBuild LocalBuild=Profile.ComputeStats();
        if (State.Original) LocalBuild.WeaponSet=NAME_None;
        C.Guest.Build(LocalBuild);
        C.Guest.Tuning.Motion=FVigilGuest::EMotion::All;
        C.Guest.Tuning.bLead=!FParse::Param(FCommandLine::Get(),TEXT("VigilWholePoses"));
        C.ResetAccess();
        C.Access.Cancel=false;
        C.CancelSequence=0;
    }
    FighterId=State.LocalId=Id;
    ++C.SnapshotCount; C.Active=true;
    C.MissedEvents+=VigilWire::QueueEvents(State,C.SnapshotCount==1?nullptr:&C.B,C.Pending);
    State.Events.Reset();
    C.Guest.Receive(State,Id,FPlatformTime::Seconds());
    C.B=MoveTemp(State);
    SaveResult(C.B);
}
void AVigilController::ReceiveLocal(const FVigilFrame& State)
{
    if (!Client) return;
    const bool WasPaused=Visible.Paused;
    if (State.Tick<Visible.Tick || State.NightId!=Visible.NightId)
    {
        Client->ResetAccess();
        Client->Access.Cancel=false;
        Client->CancelSequence=0;
    }
    Client->Pending.Append(State.Events);
    Visible=State; Visible.Events.Reset();
    Visible.LocalId=FighterId;
    if (State.Online) Visible.Paused=WasPaused;
    SaveResult(Visible);
}
