#include "VigilProfile.h"

#include "VigilProfile.Json.h"
#include "HAL/CriticalSection.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformProcess.h"
#include "Hash/CityHash.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Misc/Timespan.h"
#include "Policies/CondensedJsonPrintPolicy.h"

namespace VigilProfilePrivate
{
    using namespace VigilProfileJson;

    struct FBinding { const TCHAR* Action; const TCHAR* Key; };
    constexpr FBinding Bindings[] =
    {
        {TEXT("forward"), TEXT("W")}, {TEXT("left"), TEXT("A")}, {TEXT("back"), TEXT("S")}, {TEXT("right"), TEXT("D")},
        {TEXT("sprint"), TEXT("LeftShift")}, {TEXT("attack"), TEXT("LeftMouseButton")}, {TEXT("guard"), TEXT("RightMouseButton")},
        {TEXT("dodge"), TEXT("SpaceBar")}, {TEXT("lock"), TEXT("Tab")}, {TEXT("q"), TEXT("Q")}, {TEXT("e"), TEXT("E")},
        {TEXT("r"), TEXT("R")}, {TEXT("flask"), TEXT("F")}, {TEXT("interact"), TEXT("G")}, {TEXT("heavy"), TEXT("T")}
    };

    // Only combat actions participate. Neither menu navigation nor analog
    // axes are valid sources or targets of a digital assignment.
    constexpr const TCHAR* PadButtons[] =
    {
        TEXT("Gamepad_LeftShoulder"), TEXT("Gamepad_RightShoulder"), TEXT("Gamepad_LeftTrigger"), TEXT("Gamepad_RightTrigger"),
        TEXT("Gamepad_FaceButton_Left"), TEXT("Gamepad_FaceButton_Right"), TEXT("Gamepad_FaceButton_Top"),
        TEXT("Gamepad_DPad_Up"), TEXT("Gamepad_LeftThumbstick"), TEXT("Gamepad_RightThumbstick")
    };

    bool ValidPadKeys(const TMap<FName, FName>& Map)
    {
        if (Map.Num() != int32(UE_ARRAY_COUNT(PadButtons))) return false;
        TSet<FName> Used;
        for (const TCHAR* Button : PadButtons)
        {
            const FName* Physical = Map.Find(Button);
            if (!Physical || !Map.Contains(*Physical) || Used.Contains(*Physical)) return false;
            Used.Add(*Physical);
        }
        return true;
    }

    // The physical target may already belong to a third action after earlier
    // swaps. Exchange with its current owner.
    bool BindPad(FVigilSettings& Settings, FName Logical, FName Physical)
    {
        FName* Assigned = Settings.PadKeys.Find(Logical);
        const FName* Owner = Settings.PadKeys.FindKey(Physical);
        if (!Assigned || !Owner) return false;
        if (*Assigned != Physical) Swap(*Assigned, Settings.PadKeys.FindChecked(*Owner));
        return true;
    }

    // One table for command validation, serialization and reading legacy v1.
    struct FSlider
    {
        const TCHAR* Key;
        float FVigilSettings::* Field;
        float Low = 0.f, High = 1.f;
        bool bReportMissing = true; // A new option alone is not a recovery warning.
    };
    constexpr FSlider Sliders[] =
    {
        {TEXT("sensitivity"), &FVigilSettings::Sensitivity, .1f, 3.f},
        {TEXT("stickSensitivity"), &FVigilSettings::StickSensitivity, .1f, 3.f, false},
        {TEXT("deadZone"), &FVigilSettings::DeadZone, .04f, .35f, false},
        {TEXT("rumble"), &FVigilSettings::Rumble, 0.f, 1.f, false},
        {TEXT("master"), &FVigilSettings::Master}, {TEXT("music"), &FVigilSettings::Music},
        {TEXT("effects"), &FVigilSettings::Effects}, {TEXT("ambience"), &FVigilSettings::Ambience},
        {TEXT("shake"), &FVigilSettings::Shake}, {TEXT("flash"), &FVigilSettings::Flash},
        {TEXT("freeze"), &FVigilSettings::Freeze}, {TEXT("uiScale"), &FVigilSettings::UIScale, .8f, 1.2f},
        {TEXT("motionBlur"), &FVigilSettings::MotionBlur}
    };
    struct FToggle
    {
        const TCHAR* Key;
        bool FVigilSettings::* Field;
        bool bReportMissing = true;
    };
    constexpr FToggle Toggles[] =
    {
        {TEXT("invert"), &FVigilSettings::bInvert}, {TEXT("damageNumbers"), &FVigilSettings::bDamageNumbers},
        {TEXT("enemyBars"), &FVigilSettings::bEnemyBars}, {TEXT("reducedMotion"), &FVigilSettings::bReducedMotion},
        {TEXT("colourBlind"), &FVigilSettings::bColourBlind}, {TEXT("toggleGuard"), &FVigilSettings::bToggleGuard},
        {TEXT("toggleCharge"), &FVigilSettings::bToggleCharge, false}, {TEXT("toggleInteract"), &FVigilSettings::bToggleInteract, false},
        {TEXT("gentleTiming"), &FVigilSettings::bGentleTiming, false}, {TEXT("captions"), &FVigilSettings::bCaptions, false},
        {TEXT("autoRelock"), &FVigilSettings::bAutoRelock, false}
    };

    // Sanity limits for native fields that are allowed to be unfamiliar.
    constexpr int32 MaxSavedKeys = 64, MaxLookFields = 16, MaxOptionText = 64;

    bool QualityValid(FName Quality)
    {
        return Quality == TEXT("low") || Quality == TEXT("medium") || Quality == TEXT("high") || Quality == TEXT("ultra");
    }

    bool CanBind(FName Name)
    {
        const FKey Key(Name);
        return Name != TEXT("Escape") && Name != TEXT("AnyKey") && Key.IsValid()
            && Key.IsDigital() && !Key.IsGamepadKey() && !Key.IsTouch() && Key.IsBindableToActions();
    }

    FName NativeKey(const FString& Key)
    {
        // The first build stored DOM KeyboardEvent.code and mouse button numbers.
        static const TMap<FString, FName> Legacy = {
            {TEXT("ShiftLeft"), TEXT("LeftShift")}, {TEXT("ShiftRight"), TEXT("RightShift")},
            {TEXT("AltLeft"), TEXT("LeftAlt")}, {TEXT("AltRight"), TEXT("RightAlt")},
            {TEXT("ControlLeft"), TEXT("LeftControl")}, {TEXT("ControlRight"), TEXT("RightControl")},
            {TEXT("Space"), TEXT("SpaceBar")}, {TEXT("Mouse0"), TEXT("LeftMouseButton")},
            {TEXT("Mouse1"), TEXT("MiddleMouseButton")}, {TEXT("Mouse2"), TEXT("RightMouseButton")},
            {TEXT("Mouse3"), TEXT("ThumbMouseButton")}, {TEXT("Mouse4"), TEXT("ThumbMouseButton2")},
            {TEXT("ArrowLeft"), TEXT("Left")}, {TEXT("ArrowRight"), TEXT("Right")},
            {TEXT("ArrowDown"), TEXT("Down")}, {TEXT("ArrowUp"), TEXT("Up")},
            {TEXT("Equal"), TEXT("Equals")}, {TEXT("Minus"), TEXT("Hyphen")},
            {TEXT("Backquote"), TEXT("Tilde")}, {TEXT("Quote"), TEXT("Apostrophe")},
            {TEXT("BracketLeft"), TEXT("LeftBracket")}, {TEXT("BracketRight"), TEXT("RightBracket")},
            {TEXT("NumpadAdd"), TEXT("Add")}, {TEXT("NumpadSubtract"), TEXT("Subtract")},
            {TEXT("NumpadMultiply"), TEXT("Multiply")}, {TEXT("NumpadDivide"), TEXT("Divide")},
            {TEXT("NumpadDecimal"), TEXT("Decimal")}, {TEXT("NumpadEnter"), TEXT("Enter")}
        };
        if (const FName* Mapped = Legacy.Find(Key)) return *Mapped;
        if (Key.Len() == 4 && Key.StartsWith(TEXT("Key"))) return FName(*Key.Right(1));
        if ((Key.Len() == 6 && Key.StartsWith(TEXT("Digit"))) || (Key.Len() == 7 && Key.StartsWith(TEXT("Numpad"))))
        {
            const int32 Digit = Key[Key.Len() - 1] - '0';
            constexpr const TCHAR* Numbers[] = {TEXT("Zero"), TEXT("One"), TEXT("Two"), TEXT("Three"), TEXT("Four"),
                TEXT("Five"), TEXT("Six"), TEXT("Seven"), TEXT("Eight"), TEXT("Nine")};
            if (Digit >= 0 && Digit <= 9)
                return Key.Len() == 6 ? FName(Numbers[Digit]) : FName(*(FString(TEXT("NumPad")) + Numbers[Digit]));
        }
        return Key.Len() <= 64 ? FName(*Key) : NAME_None;
    }

    FObject WriteSettings(const FVigilSettings& Settings)
    {
        FObject Obj = MakeShared<FJsonObject>();
        for (const FSlider& Slider : Sliders) Obj->SetNumberField(Slider.Key, Settings.*Slider.Field);
        for (const FToggle& Toggle : Toggles) Obj->SetBoolField(Toggle.Key, Settings.*Toggle.Field);
        Obj->SetStringField(TEXT("quality"), Settings.Quality.ToString().ToLower());
        FObject Keys = MakeShared<FJsonObject>();
        for (const FBinding& Binding : Bindings) Keys->SetStringField(Binding.Action, Settings.Keys.FindRef(Binding.Action).ToString());
        Obj->SetObjectField(TEXT("keys"), Keys);
        FObject Pad = MakeShared<FJsonObject>();
        for (const TCHAR* Button : PadButtons) Pad->SetStringField(Button, Settings.PadKeys.FindRef(Button).ToString());
        Obj->SetObjectField(TEXT("padKeys"), Pad);
        return Obj;
    }

    enum class EProfileSource { Native, BrowserV1 };

    void ResolveBrowserConflicts(FVigilSettings& Settings)
    {
        // A reset may displace a second remap that used the restored key.
        // Every conflicting pass returns at least one more action to its
        // unique default. Keep all independent remaps, including swaps.
        for (int32 Pass = 0; Pass < int32(UE_ARRAY_COUNT(Bindings)); ++Pass)
        {
            TSet<FName> Used, Conflicts;
            for (const auto& Pair : Settings.Keys)
            {
                if (Used.Contains(Pair.Value)) Conflicts.Add(Pair.Value);
                Used.Add(Pair.Value);
            }
            if (Conflicts.IsEmpty()) return;
            for (const FBinding& Binding : Bindings)
            {
                FName* Key = Settings.Keys.Find(Binding.Action);
                if (Key && Conflicts.Contains(*Key)) *Key = Binding.Key;
            }
        }
    }

    // An action added after a profile was saved takes its default key. When an
    // older remap already holds that key, it takes the first default nobody
    // holds, so no saved choice is displaced. One always exists: every saved
    // key that is not a default leaves a default unclaimed.
    void BindAbsent(FVigilSettings& Settings, const TArray<FName>& Absent)
    {
        TSet<FName> Used;
        for (const FBinding& Binding : Bindings)
        {
            const FName Action(Binding.Action);
            if (!Absent.Contains(Action)) Used.Add(Settings.Keys.FindRef(Action));
        }
        TArray<FName> Displaced;
        for (const FBinding& Binding : Bindings)
        {
            const FName Action(Binding.Action), Key(Binding.Key);
            if (!Absent.Contains(Action)) continue;
            if (Used.Contains(Key))
            {
                Displaced.Add(Action);
                continue;
            }
            Settings.Keys.Add(Action, Key);
            Used.Add(Key);
        }
        for (const FName Action : Displaced)
        {
            if (Action == TEXT("heavy"))
            {
                // The fourteen older actions cannot use all 26 letters.
                // Even if attack owns T, charge should get a keyboard key.
                for (TCHAR Letter = 'A'; Letter <= 'Z'; ++Letter)
                {
                    const FName Key(*FString::Chr(Letter));
                    if (Used.Contains(Key) || !CanBind(Key)) continue;
                    Settings.Keys.Add(Action, Key);
                    Used.Add(Key);
                    break;
                }
                continue;
            }
            for (const FBinding& Spare : Bindings)
            {
                const FName Key(Spare.Key);
                if (Used.Contains(Key)) continue;
                Settings.Keys.Add(Action, Key);
                Used.Add(Key);
                break;
            }
        }
    }

    // A native save may predate a setting or an action, which then keeps its
    // default. Anything that is present must still be exactly right. Only a
    // browser export has individual bad values replaced.
    bool ReadSettings(const FObject& Obj, FVigilSettings& Settings, EProfileSource Source, bool* bDefaulted = nullptr)
    {
        if (!Obj) return false;
        const bool bBrowser = Source == EProfileSource::BrowserV1;
        bool bAbsent = false;
        FName Quality;
        if (!Obj->HasField(TEXT("quality"))) bAbsent = true;
        else if (Name(Obj, TEXT("quality"), Quality) && QualityValid(Quality)) Settings.Quality = Quality;
        else if (!bBrowser) return false;
        for (const FSlider& Slider : Sliders)
        {
            if (!Obj->HasField(Slider.Key))
            {
                bAbsent |= Slider.bReportMissing;
                continue;
            }
            double Value = 0;
            if (!Obj->HasTypedField<EJson::Number>(Slider.Key) || !Obj->TryGetNumberField(Slider.Key, Value) || !FMath::IsFinite(Value))
            {
                if (!bBrowser) return false;
                continue;
            }
            if (bBrowser) Value = FMath::Clamp(Value, double(Slider.Low), double(Slider.High));
            Settings.*Slider.Field = float(Value);
        }
        // Old saves used one value for mouse and stick. Inherit the decoded
        // mouse speed once, including any legacy browser clamp.
        if (!Obj->HasField(TEXT("stickSensitivity"))) Settings.StickSensitivity = Settings.Sensitivity;
        for (const FToggle& Toggle : Toggles)
        {
            if (!Obj->HasField(Toggle.Key))
            {
                bAbsent |= Toggle.bReportMissing;
                continue;
            }
            if ((!Obj->HasTypedField<EJson::Boolean>(Toggle.Key) || !Obj->TryGetBoolField(Toggle.Key, Settings.*Toggle.Field))
                && !bBrowser) return false;
        }
        if (Obj->HasField(TEXT("padKeys")))
        {
            const FObject Pad = Object(Obj->TryGetField(TEXT("padKeys")));
            if (!Pad || Pad->Values.Num() != int32(UE_ARRAY_COUNT(PadButtons))) return false;
            for (const TCHAR* Button : PadButtons)
            {
                FName Physical;
                if (!Name(Pad, Button, Physical)) return false;
                Settings.PadKeys.Add(Button, Physical);
            }
            if (!ValidPadKeys(Settings.PadKeys)) return false;
        }
        const FObject Keys = Object(Obj->TryGetField(TEXT("keys")));
        if (!bBrowser)
        {
            // An entry for an action this build no longer has is ignored, but
            // it must still look like a binding.
            if (!Keys || Keys->Values.Num() > MaxSavedKeys) return false;
            for (const auto& Pair : Keys->Values)
            {
                FString Text;
                if (Pair.Key.Len() < 1 || Pair.Key.Len() > 32 || !String(Pair.Value, Text)
                    || Text.Len() < 1 || Text.Len() > MaxOptionText) return false;
            }
        }
        TArray<FName> Absent;
        for (const FBinding& Binding : Bindings)
        {
            FString Key;
            if (!String(Keys, Binding.Action, Key))
            {
                if (!bBrowser) Absent.Add(FName(Binding.Action));
                continue;
            }
            const FName Mapped = NativeKey(Key);
            if (!bBrowser || CanBind(Mapped)) Settings.Keys.Add(Binding.Action, Mapped);
        }
        if (bBrowser)
        {
            // Repair the original actions before assigning the new one.
            // Otherwise a default T would erase a legitimate v1 KeyT.
            const FName Heavy = Settings.Keys.FindChecked(TEXT("heavy"));
            Settings.Keys.Remove(TEXT("heavy"));
            ResolveBrowserConflicts(Settings);
            if (Settings.Keys.FindKey(Heavy)) Absent.Add(TEXT("heavy"));
            else Settings.Keys.Add(TEXT("heavy"), Heavy);
        }
        if (!Absent.IsEmpty())
        {
            BindAbsent(Settings, Absent);
            // Keep the older repair signal. Adding just charge is a normal upgrade.
            bAbsent |= Absent.Num() > 1 || !Absent.Contains(TEXT("heavy"));
        }
        if (bDefaulted && !bBrowser) *bDefaulted |= bAbsent;
        return true;
    }
}

using namespace VigilProfilePrivate;

FVigilSettings::FVigilSettings()
{
    for (const FBinding& Binding : Bindings) Keys.Add(Binding.Action, Binding.Key);
    for (const TCHAR* Button : PadButtons) PadKeys.Add(Button, Button);
}

bool FVigilSettings::IsValid() const
{
    if (!QualityValid(Quality) || Keys.Num() != int32(UE_ARRAY_COUNT(Bindings)) || !ValidPadKeys(PadKeys)) return false;
    TSet<FName> Used;
    for (const FBinding& Binding : Bindings)
    {
        const FName Key = Keys.FindRef(Binding.Action);
        if (!CanBind(Key) || Used.Contains(Key)) return false;
        Used.Add(Key);
    }
    for (const FSlider& Slider : Sliders)
    {
        const float Value = this->*Slider.Field;
        if (!FMath::IsFinite(Value) || Value < Slider.Low || Value > Slider.High) return false;
    }
    return true;
}

bool FVigilProfile::EditSettings(FName Action, const FString& Arg)
{
    if (Action == TEXT("resetsettings") && Arg.IsEmpty())
    {
        Settings = FVigilSettings();
        return true;
    }
    if (Action == TEXT("resetkeys") && Arg.IsEmpty())
    {
        Settings.Keys = FVigilSettings().Keys;
        return true;
    }
    if (Action == TEXT("padreset") && Arg.IsEmpty())
    {
        Settings.PadKeys = FVigilSettings().PadKeys;
        return true;
    }
    FString Key, Value;
    if (!Arg.Split(TEXT(" "), &Key, &Value)) Key = Arg;
    Value.TrimStartAndEndInline();
    if (Action == TEXT("padbind"))
    {
        if (!BindPad(Settings, FName(*Key), FName(*Value))) return Fail(TEXT("Choose two combat buttons."));
        return true;
    }
    if (Action == TEXT("bind"))
    {
        const FName NewKey = NativeKey(Value);
        FName* Previous = Settings.Keys.Find(FName(*Key));
        if (!Previous || !CanBind(NewKey)) return Fail(TEXT("Choose a keyboard key or mouse button."));
        for (auto& Pair : Settings.Keys)
        {
            if (Pair.Value == NewKey)
            {
                Pair.Value = *Previous;
                break;
            }
        }
        *Previous = NewKey;
        return true;
    }
    if (Action != TEXT("setting")) return Fail(TEXT("Invalid settings command."));
    if (Key.Equals(TEXT("quality"), ESearchCase::IgnoreCase))
    {
        const FName Quality(*Value);
        if (!QualityValid(Quality)) return Fail(TEXT("Choose a graphics preset."));
        Settings.Quality = Quality;
        return true;
    }
    for (const FSlider& Slider : Sliders)
    {
        if (!Key.Equals(Slider.Key, ESearchCase::IgnoreCase)) continue;
        float Amount = 0.f;
        if (!Value.IsNumeric() || !LexTryParseString(Amount, *Value) || !FMath::IsFinite(Amount)
            || Amount < Slider.Low || Amount > Slider.High) return Fail(TEXT("Setting is out of range."));
        Settings.*Slider.Field = Amount;
        return true;
    }
    for (const FToggle& Toggle : Toggles)
    {
        if (!Key.Equals(Toggle.Key, ESearchCase::IgnoreCase)) continue;
        bool& Flag = Settings.*Toggle.Field;
        if (Value.IsEmpty()) Flag = !Flag;
        else if (Value == TEXT("1") || Value.Equals(TEXT("true"), ESearchCase::IgnoreCase)) Flag = true;
        else if (Value == TEXT("0") || Value.Equals(TEXT("false"), ESearchCase::IgnoreCase)) Flag = false;
        else return Fail(TEXT("Choose on or off."));
        return true;
    }
    return Fail(TEXT("Unknown setting."));
}

namespace VigilProfilePrivate
{
    FArray WriteGear(const TArray<FVigilGear>& Pieces)
    {
        FArray ArrayValues;
        ArrayValues.Reserve(Pieces.Num());
        for (const FVigilGear& Gear : Pieces)
        {
            FObject Obj = MakeShared<FJsonObject>();
            Obj->SetNumberField(TEXT("uid"), Gear.UID);
            Obj->SetStringField(TEXT("id"), Gear.Id.ToString().ToLower());
            Obj->SetNumberField(TEXT("rank"), Gear.Rank);
            ArrayValues.Add(MakeShared<FJsonValueObject>(Obj));
        }
        return ArrayValues;
    }

    bool ReadGear(const FArray* Pieces, TArray<FVigilGear>& Out, bool bBag)
    {
        if (!Pieces) return false;
        Out.Reserve(Pieces->Num());
        for (const FValue& Value : *Pieces)
        {
            const FObject Obj = Object(Value);
            FVigilGear& Gear = Out.AddDefaulted_GetRef();
            if (!Whole(Obj, TEXT("uid"), Gear.UID) || !Name(Obj, TEXT("id"), Gear.Id)
                || !Whole(Obj, TEXT("rank"), Gear.Rank)) return false;
            // Binding is derived, never a flag trusted from disk. Validation
            // also checks the two slots against the fighter's starter kit.
            Gear.bBound = bBag && Out.Num() <= 2;
        }
        return true;
    }

    FObject WriteEquipment(const FVigilEquipment& Equipment)
    {
        FObject Obj = MakeShared<FJsonObject>();
        FObject Equipped = MakeShared<FJsonObject>();
        for (const auto& Pair : Equipment.Equipped) Equipped->SetNumberField(Pair.Key.ToString().ToLower(), Pair.Value);
        Obj->SetObjectField(TEXT("equipped"), Equipped);
        FArray Tiles;
        for (int32 N : Equipment.Tiles) Tiles.Add(MakeShared<FJsonValueNumber>(N));
        Obj->SetArrayField(TEXT("tiles"), MoveTemp(Tiles));
        return Obj;
    }

    bool ReadEquipment(const FObject& Obj, FVigilEquipment& Out)
    {
        const FArray* Tiles = Array(Obj, TEXT("tiles"));
        if (!Tiles || Tiles->Num() != 3) return false;
        for (int32 I = 0; I < 3; ++I) if (!Whole((*Tiles)[I], Out.Tiles[I])) return false;
        const FObject Equipped = Object(Obj->TryGetField(TEXT("equipped")));
        if (!Equipped || Equipped->Values.Num() > 6) return false;
        for (const auto& Pair : Equipped->Values)
        {
            if (Pair.Key.Len() > 16) return false;
            const FName Slot(*Pair.Key);
            int32 UID = 0;
            if (Out.Equipped.Contains(Slot) || !Whole(Pair.Value, UID)) return false;
            Out.Equipped.Add(Slot, UID);
        }
        return true;
    }

    FObject WriteFighter(const FVigilFighter& Fighter)
    {
        FObject Obj = WriteEquipment(Fighter);
        Obj->SetStringField(TEXT("hero"), Fighter.Hero.ToString().ToLower());
        Obj->SetStringField(TEXT("name"), Fighter.Name);
        Obj->SetNumberField(TEXT("level"), Fighter.Level);
        Obj->SetNumberField(TEXT("xp"), Fighter.XP);
        Obj->SetArrayField(TEXT("bag"), WriteGear(Fighter.Bag));
        FObject Look = MakeShared<FJsonObject>();
        for (const auto& Pair : Fighter.Look) Look->SetStringField(Pair.Key.ToString().ToLower(), Pair.Value);
        Obj->SetObjectField(TEXT("look"), Look);
        FArray Builds;
        for (const FVigilLoadout& Build : Fighter.Builds)
        {
            if (Build.bSaved) Builds.Add(MakeShared<FJsonValueObject>(WriteEquipment(Build)));
            else Builds.Add(MakeShared<FJsonValueNull>());
        }
        Obj->SetArrayField(TEXT("builds"), MoveTemp(Builds));
        return Obj;
    }

    bool ReadFighter(const FObject& Obj, FVigilFighter& Out, EProfileSource Source)
    {
        if (!ReadEquipment(Obj, Out) || !String(Obj, TEXT("name"), Out.Name)
            || !Whole(Obj, TEXT("level"), Out.Level) || !Whole(Obj, TEXT("xp"), Out.XP)
            || !ReadGear(Array(Obj, TEXT("bag")), Out.Bag, true)) return false;
        Out.Hero = TEXT("martim");
        if (Obj->HasField(TEXT("hero")) && !Name(Obj, TEXT("hero"), Out.Hero)) return false;
        // A browser export always carries the six original fields. A native
        // save may predate a field or keep one that has since been retired.
        // Those are settled against the class afterwards, in Repair.
        const bool bBrowser = Source == EProfileSource::BrowserV1;
        const FObject Look = Object(Obj->TryGetField(TEXT("look")));
        if (!Look || (bBrowser ? Look->Values.Num() != 6 : Look->Values.Num() > MaxLookFields)) return false;
        for (const auto& Pair : Look->Values)
        {
            FString Option;
            if (Pair.Key.Len() > 16 || !String(Pair.Value, Option) || (!bBrowser && Option.Len() > MaxOptionText)) return false;
            Out.Look.Add(FName(*Pair.Key), MoveTemp(Option));
        }
        const FArray* Builds = Array(Obj, TEXT("builds"));
        if (!Builds || Builds->Num() != 3) return false;
        for (int32 I = 0; I < 3; ++I)
        {
            const FValue& Value = (*Builds)[I];
            if (!Value) return false;
            if (Value->IsNull()) continue;
            if (!ReadEquipment(Object(Value), Out.Builds[I])) return false;
            Out.Builds[I].bSaved = true;
        }
        return true;
    }

    FObject WriteNight(const FVigilNightResult& Result)
    {
        FObject Obj = MakeShared<FJsonObject>();
        Obj->SetStringField(TEXT("id"), Result.Id);
        Obj->SetStringField(TEXT("outcome"), Result.Outcome.ToString().ToLower());
        Obj->SetNumberField(TEXT("banked"), Result.Banked);
        Obj->SetNumberField(TEXT("lost"), Result.Lost);
        Obj->SetNumberField(TEXT("xp"), Result.XP);
        Obj->SetNumberField(TEXT("watch"), Result.Watch);
        Obj->SetNumberField(TEXT("previousLevel"), Result.PreviousLevel);
        if (!Result.Killer.IsNone()) Obj->SetStringField(TEXT("killer"), Result.Killer.ToString());
        if (!Result.Purse.IsNone()) Obj->SetStringField(TEXT("purse"), Result.Purse.ToString().ToLower());
        FArray Drops;
        for (FName Drop : Result.Drops) Drops.Add(MakeShared<FJsonValueString>(Drop.ToString().ToLower()));
        Obj->SetArrayField(TEXT("drops"), MoveTemp(Drops));
        return Obj;
    }

    bool ReadNight(const FObject& Obj, FVigilNightResult& Result)
    {
        if (!String(Obj, TEXT("id"), Result.Id) || Result.Id.IsEmpty() || !Name(Obj, TEXT("outcome"), Result.Outcome)
            || !Whole(Obj, TEXT("banked"), Result.Banked) || !Whole(Obj, TEXT("lost"), Result.Lost)
            || !Whole(Obj, TEXT("xp"), Result.XP) || !Whole(Obj, TEXT("watch"), Result.Watch)
            || (Obj->HasField(TEXT("previousLevel")) && !Whole(Obj, TEXT("previousLevel"), Result.PreviousLevel))
            || (Obj->HasField(TEXT("killer")) && !Name(Obj, TEXT("killer"), Result.Killer))
            || (Obj->HasField(TEXT("purse")) && !Name(Obj, TEXT("purse"), Result.Purse))) return false;
        const FArray* Drops = Array(Obj, TEXT("drops"));
        if (!Drops) return false;
        for (const FValue& Value : *Drops) if (!Name(Value, Result.Drops.AddDefaulted_GetRef())) return false;
        return true;
    }

    FArray WriteStrings(const TArray<FString>& Strings)
    {
        FArray Values;
        Values.Reserve(Strings.Num());
        for (const FString& Text : Strings) Values.Add(MakeShared<FJsonValueString>(Text));
        return Values;
    }

    // Old native saves may have kept Eudokia's Indigo local. Check the
    // recruited class even after renaming, restyling or switching fighters.
    void RestoreArcherDye(FVigilProfileData& Data)
    {
        if (Data.Roster.ContainsByPredicate([](const FVigilFighter& F) { return F.Hero == TEXT("toxotes"); }))
            Data.Dyes.AddUnique(TEXT("Indigo"));
    }

    bool ReadStrings(const FArray* Values, TArray<FString>& Out)
    {
        if (!Values) return false;
        Out.Reset(Values->Num());
        for (const FValue& Value : *Values) if (!String(Value, Out.AddDefaulted_GetRef())) return false;
        return true;
    }

    FObject Encode(const FVigilProfileData& Data)
    {
        FObject Obj = MakeShared<FJsonObject>();
        Obj->SetNumberField(TEXT("version"), 1);
        Obj->SetNumberField(TEXT("revision"), Data.Revision);
        Obj->SetNumberField(TEXT("active"), Data.Active);
        Obj->SetNumberField(TEXT("tesserae"), Data.Tesserae);
        Obj->SetNumberField(TEXT("nextId"), Data.NextId);
        Obj->SetObjectField(TEXT("settings"), WriteSettings(Data.Settings));
        Obj->SetArrayField(TEXT("stash"), WriteGear(Data.Stash));
        Obj->SetArrayField(TEXT("dyes"), WriteStrings(Data.Dyes));
        Obj->SetArrayField(TEXT("receipts"), WriteStrings(Data.Receipts));
        if (!Data.Last.Id.IsEmpty()) Obj->SetObjectField(TEXT("last"), WriteNight(Data.Last));
        FArray Roster;
        for (const FVigilFighter& Fighter : Data.Roster) Roster.Add(MakeShared<FJsonValueObject>(WriteFighter(Fighter)));
        Obj->SetArrayField(TEXT("roster"), MoveTemp(Roster));
        return Obj;
    }

    // bDefaulted reports a native save that lacked a setting or binding.
    bool Decode(const FObject& Obj, FVigilProfileData& Data, EProfileSource Source = EProfileSource::Native, bool* bDefaulted = nullptr)
    {
        int32 Version = 0;
        if (!Whole(Obj, TEXT("version"), Version) || Version != 1
            || (Obj->HasField(TEXT("revision")) && !Whole(Obj, TEXT("revision"), Data.Revision))
            || !Whole(Obj, TEXT("active"), Data.Active) || !Whole(Obj, TEXT("tesserae"), Data.Tesserae)
            || !Whole(Obj, TEXT("nextId"), Data.NextId)
            || !ReadSettings(Object(Obj->TryGetField(TEXT("settings"))), Data.Settings, Source, bDefaulted)
            || !ReadGear(Array(Obj, TEXT("stash")), Data.Stash, false) || !ReadStrings(Array(Obj, TEXT("dyes")), Data.Dyes)
            || !ReadStrings(Array(Obj, TEXT("receipts")), Data.Receipts)
            || (Obj->HasField(TEXT("last")) && !ReadNight(Object(Obj->TryGetField(TEXT("last"))), Data.Last))) return false;
        const FArray* Roster = Array(Obj, TEXT("roster"));
        if (!Roster || Roster->IsEmpty() || Roster->Num() > FVigilProfile::MaxRoster) return false;
        for (const FValue& Value : *Roster)
            if (!ReadFighter(Object(Value), Data.Roster.AddDefaulted_GetRef(), Source)) return false;
        if (Source == EProfileSource::Native) RestoreArcherDye(Data);
        return true;
    }

    bool ValidSlot(const FString& Slot)
    {
        if (Slot.IsEmpty() || Slot.Len() > 48) return false;
        for (const TCHAR C : Slot)
        {
            if ((C < 'a' || C > 'z') && (C < 'A' || C > 'Z') && (C < '0' || C > '9') && C != '_' && C != '-') return false;
        }
        return true;
    }

    // SelfTest temporarily redirects this thread's entire store, including the
    // preference. Other players and other threads keep their usual directory.
    static thread_local const FString* TestDirectory = nullptr;
    // SelfTest only: behave as if another process held every profile lock.
    static thread_local bool bTestBusy = false;

    FString SaveRoot()
    {
        return TestDirectory ? *TestDirectory : FPaths::ProjectSavedDir() / TEXT("SaveGames");
    }

    FString SlotPath(const FString& Slot)
    {
        return SaveRoot() / FString::Printf(TEXT("Vigil.%s.json"), *Slot);
    }

    FString PreferencePath()
    {
        return SaveRoot() / TEXT("VigilPreferredSlot.txt");
    }

    // Automated runs own these prefixes. A player's choice never lands here.
    bool ReservedSlot(const FString& Slot)
    {
        return Slot.StartsWith(TEXT("QA_")) || Slot.StartsWith(TEXT("Inputs_")) || Slot.StartsWith(TEXT("UI_"));
    }

    bool PlayerSlot(const FString& Slot)
    {
        // UIQA and Test named earlier checks. They stay out of the picker.
        return ValidSlot(Slot) && !ReservedSlot(Slot) && !Slot.StartsWith(TEXT("UIQA")) && !Slot.StartsWith(TEXT("Test"));
    }

    bool HasSlot(const FString& Slot)
    {
        const FString Path = SlotPath(Slot);
        return IFileManager::Get().FileExists(*Path) || IFileManager::Get().FileExists(*(Path + TEXT(".bak")));
    }

    // Anything left under a slot's names, including an interrupted write.
    bool SlotOccupied(const FString& Slot)
    {
        IFileManager& Files = IFileManager::Get();
        const FString Path = SlotPath(Slot);
        for (const TCHAR* Suffix : {TEXT(""), TEXT(".bak"), TEXT(".tmp"), TEXT(".bak.tmp")})
            if (Files.FileExists(*(Path + Suffix)) || Files.DirectoryExists(*(Path + Suffix))) return true;
        return false;
    }

    FString LockName(const FString& Slot)
    {
        if (TestDirectory) return FPaths::GetCleanFilename(*TestDirectory) + TEXT("_") + Slot.ToLower();
        return FString(TEXT("VigilProfile_")) + Slot.ToLower();
    }

    // Seconds to wait for another Vigil process. A reward or an explicit save
    // is worth a longer wait than a menu action that can simply be repeated.
    constexpr double ShortWait = 1., LongWait = 3.;

    bool Held(const FSystemWideCriticalSection& Lock)
    {
        return Lock.IsValid() && !bTestBusy;
    }

    // What one of a slot's two files held when it was last read under the lock.
    enum class ESavedCopy : uint8 { Missing, Unreadable, Damaged, Newer, Valid };

    // Identifies the exact text of a saved copy. A file put in place from
    // outside can carry a revision this session already has, so the number
    // alone does not show that the disk still holds what the session last saw.
    uint64 TextDigest(const FString& Text)
    {
        return CityHash64(*Text, Text.Len() * sizeof(TCHAR));
    }

    // Copy[0] is the primary and Copy[1] its mirror. Best is the valid copy
    // with the highest revision, the primary on a tie.
    struct FSavedCopies
    {
        ESavedCopy Copy[2] = {ESavedCopy::Missing, ESavedCopy::Missing};
        int32 Revision[2] = {-1, -1};
        // Identifies the text of each copy that was read. See TextDigest.
        uint64 Digest[2] = {0, 0};
        int32 Best = INDEX_NONE;

        bool Has(ESavedCopy State) const { return Copy[0] == State || Copy[1] == State; }
    };

    // Moves a file that cannot be trusted out of the way without destroying
    // it. Only an empty file, which holds nothing to recover, is deleted.
    bool SetAside(const FString& Path)
    {
        IFileManager& Files = IFileManager::Get();
        if (Files.FileSize(*Path) == 0) return Files.Delete(*Path, false, false, true);
        const FString Stamp = FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
        for (int32 N = 0; N < 100; ++N)
        {
            FString Aside = Path + TEXT(".damaged-") + Stamp;
            if (N) Aside += FString::Printf(TEXT("-%d"), N);
            if (Files.FileExists(*Aside) || Files.DirectoryExists(*Aside)) continue;
            return Files.Move(*Aside, *Path, false, false, false, true);
        }
        return false;
    }

    // Writes UTF-8 and has the drive store it before returning. A file that is
    // renamed into place while its contents are still in the system cache can
    // come back from a power cut full of zeros, and a save renames both copies.
    bool WriteThrough(const FString& Path, const FString& Text)
    {
        const FTCHARToUTF8 Bytes(*Text, Text.Len());
        const TUniquePtr<IFileHandle> File(FPlatformFileManager::Get().GetPlatformFile().OpenWrite(*Path));
        if (!File || !File->Write(reinterpret_cast<const uint8*>(Bytes.Get()), Bytes.Length())) return false;
        // The Windows writer returns the result of FlushFileBuffers. On
        // error keep both prior copies in place and let the player retry.
#if PLATFORM_WINDOWS
        return File->Flush(true);
#else
        File->Flush(true);
        return true;
#endif
    }

    // Publishes verified text at Path. A missing copy is created without
    // replacing, so a file this process failed to see is never clobbered. A
    // valid copy is deleted only for a caller that knows a second valid copy
    // exists. Anything else is set aside, never overwritten.
    bool WriteCopy(const FString& Path, const FString& Text, ESavedCopy Existing)
    {
        IFileManager& Files = IFileManager::Get();
        const FString Temp = Path + TEXT(".tmp");
        FString Check;
        bool bReady = WriteThrough(Temp, Text)
            && Files.FileSize(*Temp) <= MaxBytes && FFileHelper::LoadFileToString(Check, *Temp)
            && Check.Equals(Text, ESearchCase::CaseSensitive);
        if (bReady && Existing == ESavedCopy::Valid) bReady = Files.Delete(*Path, false, false, true);
        else if (bReady && Existing != ESavedCopy::Missing) bReady = Existing != ESavedCopy::Newer && SetAside(Path);
        // UE's Move may unlink its destination first, so the rename here never
        // replaces. A scanner may hold a new file for a moment: try again.
        bool bMoved = false;
        for (int32 Try = 0; bReady && !bMoved && Try < 3; ++Try)
        {
            if (Try) FPlatformProcess::Sleep(.05f);
            bMoved = Files.Move(*Path, *Temp, false, false, false, true);
        }
        if (!bMoved) Files.Delete(*Temp, false, false, true);
        return bMoved;
    }

    // Written identifies the text that is now the newest copy on disk.
    bool Commit(const FString& Path, const FVigilProfileData& Data, const FSavedCopies& Disk, bool& bMirrorFailed, uint64& Written)
    {
        FString Json;
        using FWriter = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>;
        if (!FJsonSerializer::Serialize(Encode(Data), FWriter::Create(&Json))) return false;
        IFileManager& Files = IFileManager::Get();
        if (!Files.MakeDirectory(*FPaths::GetPath(Path), true)) return false;
        // Publish to the copy that is not the newest valid one before touching
        // the one that is. Readers prefer the highest validated revision, so a
        // crash between the two writes always leaves a complete save. If the
        // first write fails, the newest valid copy has not been touched.
        const FString Names[2] = {Path, Path + TEXT(".bak")};
        const int32 First = Disk.Best == 0 ? 1 : 0;
        if (!WriteCopy(Names[First], Json, Disk.Copy[First])) return false;
        bMirrorFailed = !WriteCopy(Names[1 - First], Json, Disk.Copy[1 - First]);
        Written = TextDigest(Json);
        return true;
    }
}

struct FVigilProfile::FDisk : VigilProfilePrivate::FSavedCopies
{
    FVigilProfileData Data;
    // The best copy lacked a setting or held a retired option.
    bool bDefaulted = false;
};

FVigilProfile::FVigilProfile()
{
    CreateFighter(TEXT("martim"), FString());
}

FString FVigilProfile::SavePath() const
{
    return SlotPath(SlotName);
}

// The public flags mirror private state. Clearing one from outside cannot make
// a placeholder writable or let pending edits be dropped.
void FVigilProfile::Sync()
{
    bLoadFailed = bLoaded && !bOpen;
    bSaveFailed = bOpen && bPendingEdits;
    if (!bLoadFailed && !bSaveFailed) Issue = EVigilProfileIssue::None;
}

// The slot stays bound for a retry. What is in memory is a placeholder that no
// path writes, so the files on disk remain exactly what the player had.
bool FVigilProfile::Close(EVigilProfileIssue Why, const FString& Reason)
{
    const FString Text = Reason;
    bOpen = bPendingEdits = bRecovered = bBackupFailed = bRepaired = false;
    Issue = Why;
    Unavailable = Message = Text;
    Sync();
    return false;
}

// Never writes. A copy that cannot be opened is tried again briefly, because
// scanners and backup tools hold files for a moment.
void FVigilProfile::ReadDisk(FDisk& Out) const
{
    const auto Classify = [this](const FString& File, FVigilProfileData& Candidate, bool& bDefaulted, uint64& Digest)
    {
        IFileManager& Files = IFileManager::Get();
        const int64 Bytes = Files.FileSize(*File);
        if (Bytes < 0) return Files.DirectoryExists(*File) ? ESavedCopy::Unreadable : ESavedCopy::Missing;
        if (Bytes == 0 || Bytes > MaxBytes) return ESavedCopy::Damaged;
        FString Raw;
        bool bRead = false;
        for (int32 Try = 0; !bRead && Try < 3; ++Try)
        {
            if (Try) FPlatformProcess::Sleep(.05f);
            bRead = FFileHelper::LoadFileToString(Raw, *File);
        }
        if (!bRead) return Files.FileSize(*File) < 0 ? ESavedCopy::Missing : ESavedCopy::Unreadable;
        Digest = TextDigest(Raw);
        FObject Obj;
        if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Raw), Obj) || !Obj) return ESavedCopy::Damaged;
        int32 Version = 0;
        if (Whole(Obj, TEXT("version"), Version) && Version > 1) return ESavedCopy::Newer;
        if (!Decode(Obj, Candidate, EProfileSource::Native, &bDefaulted)) return ESavedCopy::Damaged;
        if (!Valid(Candidate))
        {
            if (!Repair(Candidate) || !Valid(Candidate)) return ESavedCopy::Damaged;
            bDefaulted = true;
        }
        return ESavedCopy::Valid;
    };
    const FString Path = SavePath();
    for (int32 I = 0; I < 2; ++I)
    {
        FVigilProfileData Candidate;
        bool bDefaulted = false;
        Out.Copy[I] = Classify(I ? Path + TEXT(".bak") : Path, Candidate, bDefaulted, Out.Digest[I]);
        if (Out.Copy[I] != ESavedCopy::Valid) continue;
        Out.Revision[I] = Candidate.Revision;
        if (Out.Best != INDEX_NONE && Candidate.Revision <= Out.Data.Revision) continue;
        Out.Data = MoveTemp(Candidate);
        Out.Best = I;
        Out.bDefaulted = bDefaulted;
    }
}

// Options are retired and saves outlive them. Only called for a native save
// that fails validation: put back what has a safe default and leave the rest
// for Valid to reject. Never applied to a browser import. True if it changed
// anything. The file itself is rewritten by the next ordinary save.
bool FVigilProfile::Repair(FVigilProfileData& Data) const
{
    bool bChanged = false;
    const FVigilProfile Fresh;
    // A silk this build no longer sells cannot be worn or sold. An entry that
    // does not even look like a name stays, so the save is still refused.
    for (int32 I = Data.Dyes.Num() - 1; I >= 0; --I)
    {
        const FString& Dye = Data.Dyes[I];
        if (Dye.IsEmpty() || Dye.Len() > MaxOptionText || Fresh.Dyes.Contains(Dye)) continue;
        FVigilProfileData Probe = Fresh;
        Probe.Dyes.Add(Dye);
        if (Valid(Probe)) continue;
        Data.Dyes.RemoveAt(I);
        bChanged = true;
    }
    for (FVigilFighter& Fighter : Data.Roster)
    {
        // A fresh fighter of the same class supplies the six fields, their
        // defaults and, with this profile's silks, what the mirror offers.
        FVigilProfile Model;
        if (!Model.CreateFighter(Fighter.Hero, FString())) continue;
        Model.Dyes = Data.Dyes;
        const TMap<FName, FString> Defaults = Model.Current().Look;
        TMap<FName, FString> Look;
        bool bSame = Fighter.Look.Num() == Defaults.Num();
        for (const auto& Default : Defaults)
        {
            const FString* Saved = Fighter.Look.Find(Default.Key);
            const bool bOffered = Saved && Model.LooksFor(Default.Key).Contains(*Saved);
            Look.Add(Default.Key, bOffered ? *Saved : Default.Value);
            bSame &= bOffered;
        }
        if (bSame) continue;
        Fighter.Look = MoveTemp(Look);
        bChanged = true;
    }
    return bChanged;
}

TArray<FString> FVigilProfile::ListSlots()
{
    TArray<FString> Names, Slots;
    IFileManager::Get().FindFiles(Names, *(SaveRoot() / TEXT("Vigil.*")), true, false);
    for (FString& Name : Names)
    {
        if (!Name.RemoveFromStart(TEXT("Vigil."))) continue;
        if (!Name.RemoveFromEnd(TEXT(".json.bak")) && !Name.RemoveFromEnd(TEXT(".json"))) continue;
        if (PlayerSlot(Name) && Name != TEXT("Default")) Slots.AddUnique(Name);
    }
    Slots.Sort();
    // Always offer the original profile, even before its first change.
    Slots.Insert(TEXT("Default"), 0);
    return Slots;
}

TArray<FString> FVigilProfile::FallbackSlots() const
{
    TArray<FString> Slots = ListSlots();
    Slots.Remove(SlotName);
    return Slots;
}

FString FVigilProfile::PreferredSlot()
{
    FString Slot;
    const FString Path = PreferencePath();
    const int64 Size = IFileManager::Get().FileSize(*Path);
    if (Size > 0 && Size <= 48 && FFileHelper::LoadFileToString(Slot, *Path)
        && Slot.Len() == Size && PlayerSlot(Slot) && HasSlot(Slot)) return Slot;
    return TEXT("Default");
}

FString FVigilProfile::UnusedSlotName(const FString& Stem)
{
    const FString Base = PlayerSlot(Stem) ? Stem.Left(40) : FString(TEXT("Vigil"));
    for (int32 N = 1; N < 1000; ++N)
    {
        const FString Slot = N == 1 ? Base : FString::Printf(TEXT("%s_%d"), *Base, N);
        if (PlayerSlot(Slot) && !SlotOccupied(Slot)) return Slot;
    }
    return FString();
}

FString FVigilProfile::SaveRootPath()
{
    return FPaths::ConvertRelativePathToFull(SaveRoot());
}

bool FVigilProfile::IsValidSlotName(const FString& Slot)
{
    return ValidSlot(Slot);
}

bool FVigilProfile::IsReservedSlot(const FString& Slot)
{
    return ValidSlot(Slot) && ReservedSlot(Slot);
}

bool FVigilProfile::IsPlayerSlot(const FString& Slot)
{
    return PlayerSlot(Slot);
}

const TCHAR* FVigilProfile::IssueText() const
{
    switch (Issue)
    {
    case EVigilProfileIssue::Busy: return TEXT("busy");
    case EVigilProfileIssue::Unreadable: return TEXT("unreadable");
    case EVigilProfileIssue::Damaged: return TEXT("damaged");
    case EVigilProfileIssue::Newer: return TEXT("newer");
    case EVigilProfileIssue::Missing: return TEXT("missing");
    case EVigilProfileIssue::Name: return TEXT("name");
    case EVigilProfileIssue::Rules: return TEXT("rules");
    case EVigilProfileIssue::Conflict: return TEXT("conflict");
    case EVigilProfileIssue::Write: return TEXT("write");
    default: return TEXT("none");
    }
}

bool FVigilProfile::RememberSlot() const
{
    if (!bOpen || !PlayerSlot(SlotName) || (SlotName != TEXT("Default") && !HasSlot(SlotName))) return false;
    FSystemWideCriticalSection Lock(LockName(TEXT(".preference")), FTimespan::FromSeconds(ShortWait));
    return Held(Lock) && IFileManager::Get().MakeDirectory(*SaveRoot(), true)
        && WriteCopy(PreferencePath(), SlotName, ESavedCopy::Valid);
}

bool FVigilProfile::SwitchSlot(const FString& Slot)
{
    if (bPendingEdits) return Fail(TEXT("Save your pending changes before switching profiles."));
    if (!PlayerSlot(Slot)) return Fail(TEXT("Choose a player profile."));
    FVigilProfile Candidate;
    if (!Candidate.LoadSlot(Slot, Slot == TEXT("Default"))) return Fail(Candidate.Message);
    *this = MoveTemp(Candidate);
    return true;
}

bool FVigilProfile::Load()
{
    FString Slot;
    if (!FParse::Value(FCommandLine::Get(), TEXT("VigilProfile="), Slot, false)) Slot = PreferredSlot();
    return LoadForSlot(Slot);
}

bool FVigilProfile::LoadForSlot(FString Slot)
{
    return LoadSlot(MoveTemp(Slot), true);
}

bool FVigilProfile::LoadSlot(FString Slot, bool bAllowNew)
{
    // Only load rules and touch disk on explicit initialization, never while
    // Unreal is constructing a class default object.
    *this = FVigilProfile();
    bLoaded = true;
    bMayStartNew = bAllowNew;
    if (!ValidSlot(Slot)) return Close(EVigilProfileIssue::Name, TEXT("Invalid Vigil profile name."));
    SlotName = MoveTemp(Slot);
    bRulesReady = LoadRules();
    if (!bRulesReady) return Close(EVigilProfileIssue::Rules, Message);
    FSystemWideCriticalSection Lock(LockName(SlotName), FTimespan::FromSeconds(ShortWait));
    if (!Held(Lock))
        return Close(EVigilProfileIssue::Busy, TEXT("This profile is open in another Vigil window. Close it, then try again."));
    FDisk Disk;
    ReadDisk(Disk);
    if (Disk.Has(ESavedCopy::Newer))
        return Close(EVigilProfileIssue::Newer, TEXT("This profile was saved by a newer version of Vigil. Its files have been left intact."));
    if (Disk.Best == INDEX_NONE)
    {
        // Only a slot with no files at all may start empty. A file that is
        // there but unusable is the player's progress, whatever it holds.
        if (Disk.Has(ESavedCopy::Unreadable))
            return Close(EVigilProfileIssue::Unreadable, TEXT("Your saved profile could not be read. Nothing has been changed. Try again."));
        if (Disk.Has(ESavedCopy::Damaged))
            return Close(EVigilProfileIssue::Damaged, TEXT("This saved profile is damaged. Its files have been left intact."));
        if (!bAllowNew) return Close(EVigilProfileIssue::Missing, TEXT("This profile has no saved fighters."));
        bOpen = true;
        return true;
    }
    static_cast<FVigilProfileData&>(*this) = MoveTemp(Disk.Data);
    Basis = Disk.Digest[Disk.Best];
    bOpen = true;
    bRecovered = Disk.Best == 1;
    bRepaired = Disk.bDefaulted;
    if (bRecovered) Message = TEXT("Recovered your profile from its backup.");
    else if (bRepaired) Message = TEXT("Some saved choices are no longer available and were reset.");
    return true;
}

bool FVigilProfile::Reload(bool bDiscardPending)
{
    if (!bLoaded) return Load();
    if (bPendingEdits && !bDiscardPending) return Fail(TEXT("Save your pending changes, or discard them to reload."));
    FVigilProfile Candidate;
    const bool bRead = Candidate.LoadSlot(SlotName, bMayStartNew);
    if (bOpen)
    {
        // An open session is only replaced by something at least as recent,
        // unless the caller has chosen to discard it.
        if (!bRead) return Fail(Candidate.Message);
        if (!bDiscardPending && Candidate.Revision < Revision)
            return Fail(TEXT("The saved copy is older than this session. Save, or discard this session to reload."));
    }
    *this = MoveTemp(Candidate);
    return bRead;
}

bool FVigilProfile::Retry()
{
    if (!bLoaded) return Load();
    if (!bOpen) return Reload();
    return bPendingEdits || bBackupFailed ? Save() : true;
}

// The tail shared by an import, a new profile and Save As. Refuses any file
// already under the name, a stray temporary one included, so nothing is ever
// replaced, and binds this session to the new slot only once it is on disk.
bool FVigilProfile::Publish(const FVigilProfileData& Data, const FString& NewSlot, const TCHAR* Invalid, const TCHAR* Failure)
{
    FVigilProfile Created;
    Created.SlotName = NewSlot;
    Created.bLoaded = true;
    Created.bRulesReady = Created.LoadRules();
    if (!Created.bRulesReady) return Fail(Created.Message);
    static_cast<FVigilProfileData&>(Created) = Data;
    Created.Revision = 1;
    if (!Created.Valid(Created)) return Fail(Invalid);
    // Validate the export's own wardrobe before adding a missing unlock.
    RestoreArcherDye(Created);
    FSystemWideCriticalSection Lock(LockName(NewSlot), FTimespan::FromSeconds(ShortWait));
    if (!Held(Lock)) return Fail(TEXT("This profile is in use."));
    if (SlotOccupied(NewSlot)) return Fail(TEXT("Choose an unused profile name."));
    if (!Commit(Created.SavePath(), Created, FSavedCopies(), Created.bBackupFailed, Created.Basis)) return Fail(Failure);
    Created.bOpen = true;
    *this = MoveTemp(Created);
    return true;
}

bool FVigilProfile::ImportBrowserJson(const FString& Json, const FString& NewSlot)
{
    if (bPendingEdits) return Fail(TEXT("Save your pending changes before importing a profile."));
    // The caller supplies exported JSON. No browser storage or live profile
    // is read or modified during validation.
    if (!ValidSlot(NewSlot) || Json.IsEmpty() || Json.Len() > MaxBytes) return Fail(TEXT("Invalid import or profile name."));
    const TCHAR* Invalid = TEXT("The exported Vigil profile is invalid.");
    FObject Obj;
    FVigilProfileData Data;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Obj)
        || !Decode(Obj, Data, EProfileSource::BrowserV1)) return Fail(Invalid);
    if (!Publish(Data, NewSlot, Invalid, TEXT("The imported profile could not be saved."))) return false;
    Message = TEXT("Fighters, equipment and settings imported.");
    return true;
}

bool FVigilProfile::CreateSlot(const FString& NewSlot)
{
    if (bPendingEdits) return Fail(TEXT("Save your pending changes before starting a new profile."));
    if (!PlayerSlot(NewSlot)) return Fail(TEXT("Choose a different profile name."));
    const TCHAR* Failure = TEXT("The new profile could not be saved.");
    if (!Publish(FVigilProfile(), NewSlot, Failure, Failure)) return false;
    Message = TEXT("New profile created.");
    return true;
}

bool FVigilProfile::SaveAs(const FString& NewSlot)
{
    if (!bOpen) return Fail(bLoaded ? Unavailable : FString(TEXT("Open a profile first.")));
    if (!PlayerSlot(NewSlot)) return Fail(TEXT("Choose a different profile name."));
    const FVigilProfileData Session = *this;
    if (!Publish(Session, NewSlot, TEXT("Invalid profile. No changes were saved."), TEXT("The copy could not be saved."))) return false;
    Message = TEXT("Saved as a new profile.");
    return true;
}

bool FVigilProfile::Transact(TFunctionRef<bool()> Edit, EEdit Kind)
{
    if (!bLoaded) Load();
    // An unavailable slot shows placeholder data. Editing or saving it could
    // only harm the real files. Retry, SwitchSlot or CreateSlot come first.
    if (!bOpen) return Fail(Unavailable);
    Message.Reset();
    const bool bFlush = Kind == EEdit::Flush;
    FSystemWideCriticalSection Lock(LockName(SlotName), FTimespan::FromSeconds(Kind == EEdit::Command ? ShortWait : LongWait));

    // Re-check funds, ownership and receipts against the latest committed
    // revision. Unsaved edits are only ever written over the exact revision
    // they were made from, so a retry never replaces another instance's edits.
    FVigilProfileData& Live = *this;
    FDisk Disk;
    EVigilProfileIssue Block = EVigilProfileIssue::None;
    if (!Held(Lock))
    {
        // A menu action can simply be repeated. A night's reward cannot, so
        // it is kept in memory and saved once the slot is free.
        if (Kind != EEdit::Night) return Fail(TEXT("Profile busy. Please try again."));
        Block = EVigilProfileIssue::Busy;
    }
    else
    {
        ReadDisk(Disk);
        if (Disk.Has(ESavedCopy::Newer)) Block = EVigilProfileIssue::Newer;
        else if (Disk.Best == INDEX_NONE)
        {
            // Nothing valid to compare with. Files that cannot be read may be
            // intact, so they are not touched. Missing or damaged ones lose
            // nothing when this session is saved beside them.
            if (Disk.Has(ESavedCopy::Unreadable)) Block = EVigilProfileIssue::Unreadable;
        }
        else if (Disk.Data.Revision != Revision || Disk.Digest[Disk.Best] != Basis)
        {
            // A copy with this session's own revision but other text was put
            // there from outside. Unsaved edits were not made from it, and a
            // session with none follows the disk as it would after a load.
            if (bPendingEdits) Block = EVigilProfileIssue::Conflict;
            else if (Disk.Data.Revision >= Revision)
            {
                Live = MoveTemp(Disk.Data);
                Basis = Disk.Digest[Disk.Best];
                bRecovered |= Disk.Best == 1;
                bRepaired = Disk.bDefaulted;
            }
        }
    }
    if (!Valid(Live)) return Fail(TEXT("Invalid profile. No changes were saved."));
    FVigilProfileData Before = Live;
    if (!Edit()) return false;
    if (!Valid(Live))
    {
        Live = MoveTemp(Before);
        return Fail(TEXT("Invalid change. No changes were saved."));
    }
    if (Block == EVigilProfileIssue::None)
    {
        // Both copies already hold exactly this session: nothing to flush.
        if (bFlush && !bPendingEdits && !bRepaired && Disk.Best == 0
            && Disk.Revision[0] == Revision && Disk.Revision[1] == Revision)
        {
            bBackupFailed = false;
            return true;
        }
        Block = EVigilProfileIssue::Write;
        if (Revision < MAX_int32)
        {
            ++Revision;
            bool bMirrorFailed = false;
            if (Commit(SavePath(), Live, Disk, bMirrorFailed, Basis))
            {
                bPendingEdits = bRepaired = false;
                bBackupFailed = bMirrorFailed;
                Sync();
                if (bBackupFailed) Message = TEXT("Progress saved. The second copy could not be updated.");
                return true;
            }
            --Revision;
        }
    }
    // Not on disk. Keep a valid night's reward playable in this session.
    // Save() can retry the same state without awarding a receipt twice.
    if (!bFlush) bPendingEdits = true;
    if (bPendingEdits) Issue = Block;
    Sync();
    const TCHAR* Reason = Block == EVigilProfileIssue::Conflict ? TEXT("This profile changed on disk.")
        : Block == EVigilProfileIssue::Newer ? TEXT("A newer version of Vigil saved this profile.")
        : Block == EVigilProfileIssue::Busy ? TEXT("This profile is in use by another Vigil window.")
        : TEXT("Could not save your profile.");
    Message = bPendingEdits ? FString(TEXT("Changes are in memory only. ")) + Reason : FString(Reason);
    return !bFlush;
}

bool FVigilProfile::Save()
{
    return Transact([] { return true; }, EEdit::Flush);
}

bool FVigilProfile::Command(FName Action, const FString& Arg)
{
    if (Arg.Len() > 256) return Fail(TEXT("Command is too long."));
    const FString Value = Arg.TrimStartAndEnd();
    const bool bSettings = Action == TEXT("setting") || Action == TEXT("bind")
        || Action == TEXT("padbind") || Action == TEXT("padreset")
        || Action == TEXT("resetsettings") || Action == TEXT("resetkeys");
    if (!bLoaded) Load();
    const int32 Selected = Active;
    return Transact([&]
    {
        if (bSettings) return EditSettings(Action, Value);
        if (Selected != Active && Action != TEXT("active") && Action != TEXT("hero") && Action != TEXT("create"))
            return Fail(TEXT("Your active fighter changed. Choose the piece or build again."));
        return EditFighter(Action, Value);
    });
}

bool FVigilProfile::SelectHero(FName Hero)
{
    return Command(TEXT("hero"), Hero.ToString());
}

bool FVigilProfile::ApplyNight(const FVigilNightResult& Result, int32 Fighter)
{
    const FVigilNightResult Copy = Result;
    if (!bLoaded) Load();
    const int32 Target = Fighter == INDEX_NONE ? Active : Fighter;
    return Transact([&] { return Award(Copy, Target); }, EEdit::Night);
}

#include "VigilRefit.Tests.inl"
#include "VigilProfile.Tests.inl"
#include "VigilProfile.Contention.inl"
