// An opt-in game-thread test. Use the actual controller and its menus. Never write
// the current player's slot, synthesize OS input or move the desktop pointer.
struct FVigilHands
{
    int32 Step=0, PausedTick=0, LastAttempt=-1, Retries=0;
    int32 PracticeRevision=0, PracticeReceipts=0, PracticeMoney=0;
    float At=0, X=0, Z=0, CameraYaw=0;
    const bool Pad=FParse::Param(FCommandLine::Get(),TEXT("VigilPad"));
    const bool GuardLesson=FParse::Param(FCommandLine::Get(),TEXT("VigilGuardHands"));
    const bool Names=FParse::Param(FCommandLine::Get(),TEXT("VigilKeeperHands"));
    const bool Astronomer=FParse::Param(FCommandLine::Get(),TEXT("VigilHourHands"));
    const bool Pilot=FParse::Param(FCommandLine::Get(),TEXT("VigilSounderHands"));
    bool Done=false;
    FString Results;
    void Run(AVigilController& PC, FVigilClient& C)
    {
        if (Done) return;
        auto* UI=Cast<AVigilHUD>(PC.GetHUD());
        const auto& F=PC.Frame();
        const auto* P=F.Local();
        const float Age=C.Seconds-At;
        auto Finish=[&](bool Pass)
        {
            Done=true;
            Results.Appendf(TEXT("step %d  t=%.3f  page=%s phase=%s  action=%s\n"),Step,C.Seconds,
                UI?*UI->Page.ToString():TEXT("none"),*F.Phase.ToString(),P?*P->Action.ToString():TEXT("none"));
            Results+=Pass?TEXT("VIGIL_HANDS_PASS\n"):TEXT("VIGIL_HANDS_FAIL\n");
            WriteProof(C.Label,TEXT("Inputs.txt"),Results);
            UE_LOG(LogTemp,Display,TEXT("%s"),*Results);
            FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
        };
        auto Advance=[&](const TCHAR* Description)
        {
            Results.Appendf(TEXT("PASS  t=%.2f  %s\n"),C.Seconds,Description);
            ++Step; At=C.Seconds; Retries=0;
        };
        auto Key=[&](const FKey& K,EInputEvent E,float Amount)
        {
            PC.InputKey(FInputKeyEventArgs::CreateSimulated(K,E,Amount,1));
        };
        auto Down=[&](const FKey& K){ Key(K,IE_Pressed,1.f); };
        auto Up=[&](const FKey& K){ Key(K,IE_Released,0.f); };
        auto Tap=[&](const FKey& K){ Down(K); Up(K); };
        auto Axis=[&](const FKey& K,float Value){ Key(K,IE_Axis,Value); };
        auto Move=[&](bool IsForward,bool Pressed)
        {
            if (Pad) Axis(IsForward ? EKeys::Gamepad_LeftY : EKeys::Gamepad_LeftX,Pressed?1.f:0.f);
            else
            {
                const FKey K=IsForward?EKeys::W:EKeys::D;
                if (Pressed) Down(K); else Up(K);
            }
        };
        const FKey Confirm=Pad?EKeys::Gamepad_FaceButton_Bottom:EKeys::Enter;
        const FKey Menu=Pad?EKeys::Gamepad_Special_Right:EKeys::Escape;
        const FKey SelectDown=Pad?EKeys::Gamepad_DPad_Down:EKeys::Down;
        const FKey SelectUp=Pad?EKeys::Gamepad_DPad_Up:EKeys::Up;
        const FKey SelectLeft=Pad?EKeys::Gamepad_DPad_Left:EKeys::Left;
        const FKey SelectRight=Pad?EKeys::Gamepad_DPad_Right:EKeys::Right;
        const FKey Guard=Pad?EKeys::Gamepad_LeftShoulder:EKeys::RightMouseButton;
        const FKey Strike=Pad?EKeys::Gamepad_RightShoulder:EKeys::LeftMouseButton;
        const FKey Hold=Pad?EKeys::Gamepad_RightTrigger:EKeys::LeftMouseButton;
        const FKey Roll=Pad?EKeys::Gamepad_FaceButton_Right:EKeys::SpaceBar;
        if (Age>5 || C.Seconds>=32) return Finish(false);
        if (!UI || C.Frames<3 || Age<.095f) return;
        #include "VigilAccessHands.inl"
        if (Step>=5 && Step<=15 && !P) return Finish(false);
        if (Step>=31 && (PC.Profile.Revision!=PracticeRevision || PC.Profile.Tesserae!=PracticeMoney
            || PC.Profile.Receipts.Num()!=PracticeReceipts)) return Finish(false);
        switch (Step)
        {
        case 0:
            if (UI->Page==TEXT("title")) { Tap(Confirm); Advance(TEXT("Title accepts input")); }
            break;
        case 1:
            if (UI->Page==TEXT("fighters")) { Tap(Confirm); Advance(TEXT("Fighter list opens")); }
            break;
        case 2:
            Tap(Confirm); Advance(TEXT("Choose the focused fighter")); break;
        case 3:
            if (UI->Page==TEXT("night"))
            {
                // One path preserves the original route. The other selects
                // all four alternate bosses from the actual night panel.
                if (!Pad || Retries>=13) { Tap(Confirm); Advance(TEXT("Night setup opens")); }
                else
                {
                    Tap((Retries==0 || Retries==2 || Retries==4 || Retries==6) ? SelectUp : (Retries>=8 && Retries<=11) ? SelectDown : SelectRight);
                    ++Retries; At=C.Seconds;
                }
            }
            break;
        case 4:
            if (P && F.Fighting() && !C.Menu && UI->Page==TEXT("fight"))
            {
                if (F.Bellfounder!=Pad || F.Sounding!=Pad || F.Hour!=Pad || F.Keeper!=Pad) return Finish(false);
                X=P->X; Z=P->Z;
                Advance(Pad ? TEXT("Solo combat starts on the Bellfounder, Sounder, Horologist and Keeper route") : TEXT("Solo combat starts on the original route"));
                if (Pad)
                {
                    Step=25;
                    C.LastMoveAxis=0.f;
                    Axis(EKeys::Gamepad_LeftY,.5f);
                }
                else Move(true,true);
            }
            break;
        case 5:
            if (Pad) Move(true,true);
            if (P->Z<Z-.85f) { Move(true,false); X=P->X; Move(false,true); Advance(TEXT("Forward enters the nave")); }
            break;
        case 6:
            if (Pad) Move(false,true);
            if (P->X>X+.55f) { Move(false,false); Down(Guard); Advance(TEXT("Right moves screen right")); }
            break;
        case 7:
            if (P->Action==TEXT("guard")) { Up(Guard); Advance(TEXT("Hold guard")); }
            break;
        case 8:
            if (P->Action==TEXT("locomotion")) { Down(Strike); Advance(TEXT("Release guard")); }
            break;
        case 9:
            Up(Strike);
            if (P->Action.ToString().StartsWith(TEXT("thrust"))) Advance(TEXT("Tap thrust"));
            break;
        case 10:
            if (P->Action==TEXT("locomotion") && Age>.45f) { Down(Hold); Advance(TEXT("Recover from thrust")); }
            break;
        case 11:
            if (P->Action==TEXT("charge") && Age>.40f) { Up(Hold); Advance(TEXT("Hold charged attack")); }
            break;
        case 12:
            if (P->Action==TEXT("heavy")) Advance(TEXT("Release heavy strike"));
            break;
        case 13:
            if (P->Action==TEXT("dodge")) { CameraYaw=C.Camera.Yaw; Advance(TEXT("Dodge after recovery")); }
            else if (F.Tick-LastAttempt>=14 && Age>.55f) { Tap(Roll); LastAttempt=F.Tick; }
            break;
        case 14:
            if (FMath::Abs(FMath::UnwindRadians(C.Camera.Yaw-CameraYaw))>.06f)
            {
                if (Pad) Axis(EKeys::Gamepad_RightX,0.f);
                Advance(TEXT("Turn camera from axis input"));
            }
            else if (Pad) Axis(EKeys::Gamepad_RightX,.75f);
            else Axis(EKeys::MouseX,44.f);
            break;
        case 15:
            if (F.LockId) { Tap(Menu); Advance(TEXT("Lock to live enemy")); }
            else if (F.Phase==TEXT("wave") && F.Tick-LastAttempt>8)
            {
                LastAttempt=F.Tick; Tap(Pad?EKeys::Gamepad_RightThumbstick:EKeys::Tab);
            }
            break;
        case 16:
            if (UI->Page==TEXT("pause") && F.Paused) { PausedTick=F.Tick; Advance(TEXT("Pause opens")); }
            break;
        case 17:
            if (Age>.42f)
            {
                if (PausedTick!=F.Tick) return Finish(false);
                Tap(Confirm); Advance(TEXT("Solo simulation frozen in pause"));
            }
            break;
        case 18:
            if (!F.Paused && F.Tick>PausedTick+5) { Tap(Menu); Advance(TEXT("Resume advances the night")); }
            break;
        case 19:
            if (UI->Page==TEXT("pause")) { Tap(Pad?EKeys::Gamepad_DPad_Down:EKeys::Down); Advance(TEXT("Pause again")); }
            break;
        case 20: Tap(Pad?EKeys::Gamepad_DPad_Down:EKeys::Down); Advance(TEXT("Select leave")); break;
        case 21: Tap(Confirm); Advance(TEXT("Request exit")); break;
        case 22:
            if (UI->Page!=TEXT("pause") || !F.Paused) return Finish(false);
            UI->CancelMenuInput();
            Advance(TEXT("Exit requires confirmation")); Step=30;
            break;
        case 30:
            Tap(Pad?EKeys::Gamepad_DPad_Right:EKeys::Right); Step=23; At=C.Seconds; break;
        case 23: Tap(Confirm); Advance(TEXT("Confirm exit")); break;
        case 24:
            if (F.Phase==TEXT("hub") && UI->Page==TEXT("narthex"))
            {
                Advance(TEXT("Returned to the narthex"));
                PracticeRevision=PC.Profile.Revision; PracticeReceipts=PC.Profile.Receipts.Num();
                PracticeMoney=PC.Profile.Tesserae;
                Step=31;
            }
            break;
        // Extra pad probes take place during the count-in, before moving forward.
        case 25:
            if (!FMath::IsNearlyEqual(C.LastMoveAxis,(.5f-.16f)/.84f,.005f))
            {
                if (C.LastMoveAxis>.01f || Age>.75f)
                {
                    Results.Appendf(TEXT("Half stick sampled %.4f\n"),C.LastMoveAxis);
                    return Finish(false);
                }
                Axis(EKeys::Gamepad_LeftY,.5f);
                break;
            }
            Axis(EKeys::Gamepad_LeftY,0.f);
            C.HandsPresses=0;
            Down(EKeys::Gamepad_LeftTrigger);
            Tap(EKeys::Gamepad_FaceButton_Right);
            Advance(TEXT("Half deflection applies exactly one stick dead zone"));
            break;
        case 26:
            if (!(C.HandsPresses&VigilButton::Presses) && Age<.5f) break;
            if ((C.HandsPresses&VigilButton::Presses)!=VigilButton::SkillR) return Finish(false);
            Up(EKeys::Gamepad_LeftTrigger);
            C.HandsPresses=0;
            Advance(TEXT("Simultaneous LT and B request Harvest without dodging"));
            break;
        case 27:
            Tap(EKeys::Gamepad_FaceButton_Left);
            Down(EKeys::Gamepad_LeftTrigger);
            Advance(TEXT("Pressed X before LT in the same input frame"));
            break;
        case 28:
            if (!(C.HandsPresses&VigilButton::Presses) && Age<.5f) break;
            if ((C.HandsPresses&VigilButton::Presses)!=VigilButton::SkillQ) return Finish(false);
            C.HandsPresses=0;
            Tap(EKeys::Gamepad_FaceButton_Top);
            Advance(TEXT("Same-frame X and LT request Shield Rush"));
            break;
        case 29:
            if (!(C.HandsPresses&VigilButton::Presses) && Age<.5f) break;
            if ((C.HandsPresses&VigilButton::Presses)!=VigilButton::SkillE) return Finish(false);
            Up(EKeys::Gamepad_LeftTrigger);
            Advance(TEXT("Held LT and Y request Plant the Standard"));
            Step=5; Move(true,true);
            break;
        // Leave a real night, try the equipped weapon, retry and choose a boss,
        // returning twice without writing any rewards or touching the profile.
        case 31: Tap(SelectLeft); Advance(TEXT("Select Practice in the narthex")); break;
        case 32: Tap(Confirm); Advance(TEXT("Open practice setup")); break;
        case 33:
            if (UI->Page==TEXT("practice") && Age>.3f) { Tap(Confirm); Advance(TEXT("Choose the training post")); }
            break;
        case 34:
            if (F.Fighting() && !C.Menu && P && UI->Page==TEXT("fight") && F.Practice==TEXT("practice_post"))
            {
                if (F.Online || F.Defence || !F.NightId.IsEmpty() || P->Kind!=PC.Profile.Current().Hero || F.PracticeHits) return Finish(false);
                Down(Strike); Advance(TEXT("Practice entered with the active fighter"));
            }
            break;
        case 35: Up(Strike); Advance(TEXT("Thrust at the post")); break;
        case 36:
            if (F.PracticeHits>0 && F.PracticeDamage>0 && F.PracticeLast>0)
            {
                Tap(Menu); Advance(TEXT("Registered weapon damage and hit count"));
            }
            break;
        case 37:
            if (F.Paused && UI->Page==TEXT("pause")) { Tap(SelectDown); Advance(TEXT("Select retry")); }
            break;
        case 38: Tap(Confirm); Advance(TEXT("Restart post practice")); break;
        case 39:
            if (F.Practice==TEXT("practice_post") && !F.Paused && !C.Menu && F.Fighting() && P && F.Tick>12)
            {
                if (F.PracticeHits || F.PracticeDamage!=0 || P->Hp!=P->MaxHp || P->Fervour!=P->MaxFervour) return Finish(false);
                Tap(Menu); Advance(TEXT("Retry clears counters and restores resources"));
            }
            break;
        case 40:
        case 50:
            if (F.Paused && UI->Page==TEXT("pause")) { Tap(SelectDown); Advance(TEXT("Pause rehearsal")); }
            break;
        case 41: case 42: case 43:
        case 51: case 52: case 53:
            Tap(SelectDown); Advance(TEXT("Navigate to end practice")); break;
        case 44: case 54: Tap(Confirm); Advance(TEXT("Leave without a penalty")); break;
        case 45:
            if (UI->Page==TEXT("practice") && F.Phase==TEXT("hub") && Age>.25f)
            {
                Tap(SelectUp); Advance(TEXT("Returned to practice setup"));
            }
            break;
        case 46: case 47: Tap(SelectUp); Advance(TEXT("Navigate to target selector")); break;
        case 48:
        {
            const int32 Across=GuardLesson ? 1 : Names ? 9 : Astronomer ? 7 : Pilot ? 5 : Pad ? 3 : 2;
            if (Retries<Across) Tap(SelectRight);
            else if (Retries==Across) Tap(Confirm);
            else if (Retries<Across+4) Tap(SelectDown);
            else
            {
                Tap(Confirm);
                Advance(GuardLesson ? TEXT("Start the defence lesson") : Names ? TEXT("Start the Keeper rehearsal") : Astronomer ? TEXT("Start the Horologist rehearsal") : Pilot ? TEXT("Start the Sounder rehearsal") :
                    Pad ? TEXT("Start the Bellfounder rehearsal") : TEXT("Start the Chain-Warden rehearsal"));
                if (GuardLesson) Step=56;
                break;
            }
            ++Retries; At=C.Seconds;
            break;
        }
        case 49:
            if (UI->Page==TEXT("fight") && F.Phase==TEXT("wave") && F.Watch==(Names?12:Astronomer?9:Pilot?6:3) && P)
            {
                const FName Expected=Names ? TEXT("keeper") : Astronomer ? TEXT("horologist") : Pilot ? TEXT("sounder") : Pad ? TEXT("bellfounder") : TEXT("chain_warden");
                if (!F.NightId.IsEmpty() || F.Online || !F.Boss || F.Practice!=Expected || F.Bellfounder!=(!Names && !Astronomer && !Pilot && Pad) || F.Sounding!=Pilot || F.Hour!=Astronomer || F.Keeper!=Names ||
                    !F.Bodies.ContainsByPredicate([Expected](const FVigilBody& B){ return B.Kind==Expected && B.Live(); })) return Finish(false);
                Tap(Menu); Advance(TEXT("Rehearsal spawned the requested boss and matching route"));
            }
            break;
        case 55:
            if (UI->Page==TEXT("practice") && F.Phase==TEXT("hub") && F.Practice.IsNone())
            {
                Advance(TEXT("Both rehearsals left save revision, receipts and funds unchanged"));
                Finish(true);
            }
            break;
        case 56:
            if (F.Defence && P && !C.Menu && F.Phase==TEXT("wave") && F.Bodies.IsValidIndex(1) &&
                F.Bodies[1].Action==TEXT("post_sweep"))
            {
                if (F.Practice!=TEXT("practice_post") || F.Online || !F.NightId.IsEmpty() || F.Boss) return Finish(false);
                Down(Guard); Advance(TEXT("Raise the shield on the ivory sweep"));
            }
            break;
        case 57:
            if (F.DefenceTick)
            {
                Up(Guard);
                if (F.DefenceResult!=TEXT("guarded") && F.DefenceResult!=TEXT("perfect")) return Finish(false);
                Advance(TEXT("The real guard absorbed the sweep"));
            }
            break;
        case 58:
            if (F.Bodies.IsValidIndex(1) && F.Bodies[1].Action==TEXT("post_overhead"))
            {
                const auto& Post=F.Bodies[1];
                if (F.Tick-Post.ActionTick>=Post.Windup-8)
                {
                    Tap(Roll); Advance(TEXT("Dodge the red drop before the staff lands"));
                }
            }
            break;
        case 59:
            if (F.DefenceResult==TEXT("dodge") || F.DefenceResult==TEXT("clear"))
            {
                Tap(Menu); Advance(TEXT("The red stroke missed during the dodge"));
            }
            break;
        case 60:
            if (F.Paused && UI->Page==TEXT("pause")) { Tap(SelectDown); Advance(TEXT("Choose repeat defence drill")); }
            break;
        case 61:
            Tap(Confirm); Advance(TEXT("Restart the guard drill")); break;
        case 62:
            if (F.Defence && !C.Menu && F.Fighting() && P && F.Tick>10)
            {
                if (!F.DefenceResult.IsNone() || F.DefenceTick || P->Hp!=P->MaxHp) return Finish(false);
                Tap(Menu); Advance(TEXT("Repeat clears the last defence and restores health"));
                Step=50;
            }
            break;
        default: Finish(false);
        }
    }
};
