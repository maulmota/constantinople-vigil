// Optional branch inside FVigilHands::Run, after the standard timeout checks.
// An isolated settings copy exercises both input paths without editing a slot.
if (C.IsTest && FParse::Param(FCommandLine::Get(),TEXT("VigilAccessHands")))
{
    if (Step==0 && (!P || C.Menu || !F.Fighting())) return;
    if (!P || F.Online || F.Defence || F.Practice!=TEXT("practice_post") || C.Auto ||
        P->Kind!=TEXT("martim") || C.Menu || F.Paused || !F.Fighting()) return Finish(false);
    if (Step<8 && (F.PracticeHits || P->Action==TEXT("heavy"))) return Finish(false);
    const FKey Block=Pad ? EKeys::Gamepad_FaceButton_Top : EKeys::RightMouseButton;
    auto Trigger=[&]()
    {
        C.HandsPresses=0;
        if (!Pad) { Tap(EKeys::T); return; }
        Axis(EKeys::Gamepad_RightTriggerAxis,.90f);
        Tap(EKeys::Gamepad_RightTrigger);
        Axis(EKeys::Gamepad_RightTriggerAxis,0.f);
    };
    switch (Step)
    {
    case 0:
        if (P->Action!=TEXT("locomotion")) return;
        C.AccessProbe=MakeShared<FVigilSettings>();
        C.AccessProbe->bToggleCharge=true;
        Swap(C.AccessProbe->PadKeys.FindChecked(EKeys::Gamepad_LeftShoulder.GetFName()),
             C.AccessProbe->PadKeys.FindChecked(EKeys::Gamepad_FaceButton_Top.GetFName()));
        Trigger();
        return Advance(TEXT("Tap charge once on the practice post"));
    case 1:
    case 4:
    case 7:
        if (Age<.4f || P->Action!=TEXT("charge")) return;
        if (C.HandsPresses!=VigilButton::HeavyHold || !C.Access.Charging) return Finish(false);
        C.HandsPresses=0;
        if (Step==1) { Down(Block); return Advance(TEXT("Guard during a sustained charge")); }
        if (Step==4) { Tap(Roll); return Advance(TEXT("Dodge during a sustained charge")); }
        Trigger();
        return Advance(TEXT("Tap charge again to release"));
    case 2:
        if (P->Action!=TEXT("guard")) return;
        if (C.HandsPresses!=(VigilButton::CancelCharge|VigilButton::Guard) || C.Access.Charging)
            return Finish(false);
        Up(Block);
        return Advance(TEXT("Guard cancelled the strike"));
    case 5:
        if (P->Action!=TEXT("dodge")) return;
        if (C.HandsPresses!=(VigilButton::CancelCharge|VigilButton::Dodge) || C.Access.Charging)
            return Finish(false);
        return Advance(TEXT("Dodge cancelled the strike"));
    case 3:
    case 6:
        if (P->Action!=TEXT("locomotion") || Age<.65f) return;
        Trigger();
        return Advance(TEXT("Recovered without dealing damage or charging again"));
    case 8:
        if (C.HandsPresses || C.Access.Charging) return Finish(false);
        if (P->Action==TEXT("heavy"))
        {
            Advance(TEXT("Only a second tap released a heavy strike"));
            return Finish(true);
        }
        return;
    default: return Finish(false);
    }
}
