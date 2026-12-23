#pragma once

#include "CoreMinimal.h"
#include "VigilEconomy.h"
#include "VigilTypes.h"

struct FVigilSettings
{
    float Sensitivity = 1.f, Master = .85f, Music = .65f, Effects = 1.f, Ambience = .7f;
    float Shake = 1.f, Flash = 1.f, Freeze = 1.f, UIScale = 1.f, MotionBlur = .42f;
    float StickSensitivity = 1.f, DeadZone = .16f, Rumble = 1.f;
    bool bInvert = false, bDamageNumbers = true, bEnemyBars = true;
    bool bReducedMotion = false, bColourBlind = false, bToggleGuard = false;
    bool bToggleCharge = false, bToggleInteract = false, bGentleTiming = false, bCaptions = false, bAutoRelock = false;
    FName Quality = TEXT("high");
    TMap<FName, FName> Keys;
    TMap<FName, FName> PadKeys; // Default combat button -> assigned physical button.

    FVigilSettings();
    bool IsValid() const;
    static bool SelfTest(FString& Report); // In memory, independent of a player or controller.
    float EffectiveMotionBlur() const { return bReducedMotion ? 0.f : MotionBlur; }
    float EffectiveShake() const { return bReducedMotion ? 0.f : Shake; }
};

// Only this part goes to disk. Deserialization targets an isolated candidate
// so a bad file can never partially update the live profile.
struct FVigilProfileData
{
    int32 Active = 0, Tesserae = 100, NextId = 1, Revision = 0;
    TArray<FVigilFighter> Roster;
    TArray<FVigilGear> Stash;
    TArray<FString> Dyes = {TEXT("Madder"), TEXT("Ochre"), TEXT("Pine")};
    TArray<FString> Receipts;
    FVigilSettings Settings;
    FVigilNightResult Last;
};

// Why the slot is unavailable (bLoadFailed) or still holds unsaved edits
// (bSaveFailed). Always None while both flags are clear.
enum class EVigilProfileIssue : uint8
{
    None,
    Busy,        // another Vigil process holds this slot
    Unreadable,  // a copy exists but cannot be read right now
    Damaged,     // no copy on disk passes validation
    Newer,       // written by a later save format
    Missing,     // no files, and this slot may not start empty
    Name,        // not a profile name
    Rules,       // Content/Rules could not be read
    Conflict,    // the disk changed underneath unsaved edits
    Write        // the last write failed
};

struct FVigilProfile : FVigilProfileData
{
    static constexpr int32 MaxRoster = 12;

    FVigilProfile();
    bool Load();
    bool LoadForSlot(FString Slot);
    static TArray<FString> ListSlots();
    static FString PreferredSlot();
    FString CurrentSlot() const { return SlotName; }
    // Refuses pending edits. Works from an unavailable slot, whose files it
    // never touches. A failed switch changes nothing but Message.
    bool SwitchSlot(const FString& Slot);
    // Only the controller confirms a real player's choice. Loads, switches
    // and imports never change this preference on their own.
    bool RememberSlot() const;
    bool ImportBrowserJson(const FString& Json, const FString& NewSlot);
    // Writes pending edits only while the disk still holds the revision this
    // session started from. Otherwise false, with Issue set to Conflict.
    bool Save();
    static bool SelfTest(FString& Report);
    // QA only: one side of Tools/TestProfileContention.ps1. Refuses before its
    // first write unless the run is isolated. See VigilProfile.Contention.inl.
    static bool ContentionTest(FString& Report);
    bool Command(FName Command, const FString& Arg = FString());
    bool SelectHero(FName Hero);
    bool ApplyNight(const FVigilNightResult& Result, int32 Fighter = INDEX_NONE);

    // Title recovery. Retry reopens an unavailable slot without writing, or
    // flushes pending edits. True once the slot is open with nothing unsaved.
    bool Retry();
    // Reads the slot again. Refuses to drop pending edits unless told to, and
    // a failure leaves an open profile as it was.
    bool Reload(bool bDiscardPending = false);
    // The other player slots, Default first, for a picker.
    TArray<FString> FallbackSlots() const;
    // A fresh profile in an unused player slot. Never replaces a file.
    bool CreateSlot(const FString& NewSlot);
    // Copies the open session, pending edits included, into an unused player
    // slot and continues there. The original slot is left as it is on disk.
    bool SaveAs(const FString& NewSlot);
    static FString UnusedSlotName(const FString& Stem = TEXT("Vigil"));

    // The absolute directory holding every slot. No disk access.
    static FString SaveRootPath();
    static bool IsValidSlotName(const FString& Slot);
    // QA_, UI_ and Inputs_ only. Never listed, preferred or switched to.
    static bool IsReservedSlot(const FString& Slot);
    static bool IsPlayerSlot(const FString& Slot);
    bool IsUnavailable() const { return bLoadFailed; }
    bool HasPendingEdits() const { return bSaveFailed; }
    // A lowercase token for log lines.
    const TCHAR* IssueText() const;

    const FVigilFighter& Current() const { return Roster[Active]; }
    static FVigilBuild StarterBuild(FName Hero);
    FVigilBuild ComputeStats() const { return ComputeStats(Current()); }
    FVigilBuild ComputeStats(const FVigilFighter& Fighter) const;
    TMap<FName, int32> Attributes(const FVigilFighter& Fighter) const;
    int32 XPNeeded() const;
    int32 Points() const { return Current().Level / 2 - Spent(); }
    int32 Spent() const { return Current().Spent(); }
    int32 Fee() const { return Current().Level < 5 ? 0 : Spent() * 5; }

    static FName WeaponId(FName Hero, int32 Grade, FName WeaponSet = NAME_None);
    const FVigilItem* Definition(FName Id) const;
    const TArray<FVigilTalentPath>& PathsFor(FName Hero) const;
    TArray<FString> LooksFor(FName Key) const;
    FVigilStock Stock() const;
    int32 SellPrice(const FVigilGear& Gear) const;
    int32 ImproveCost(const FVigilGear& Gear) const { return 20 * (Gear.Rank + 1); }
    TMap<FName, int32> ItemStats(const FVigilGear& Gear) const;
    bool CanWear(const FVigilItem& Item) const { return Item.Hero.IsNone() || Item.Hero == Current().Hero; }
    bool CanLoad(int32 Index) const;

    TArray<FVigilItem> Items;
    FString Message;
    // bLoadFailed: the slot could not be opened. The roster is a placeholder
    // that is never written, and every edit is refused.
    // bSaveFailed: valid edits are in memory but not on disk.
    // The two are never set together.
    bool bLoadFailed = false, bSaveFailed = false;
    // bRecovered: read from the second copy. bBackupFailed: only one copy took
    // the last save. bRepaired: retired options were reset to defaults on load.
    bool bRecovered = false, bBackupFailed = false, bRepaired = false;
    EVigilProfileIssue Issue = EVigilProfileIssue::None;

private:
    struct FDisk;
    enum class EEdit : uint8 { Command, Night, Flush };

    TMap<FName, TArray<FVigilTalentPath>> Talents;
    FString SlotName, Unavailable;
    bool bLoaded = false, bRulesReady = false, bPendingEdits = false;
    bool bOpen = false, bMayStartNew = false;
    // Identifies the saved text this session was read from or last wrote.
    // Zero while the slot holds no copy of this session.
    uint64 Basis = 0;

    bool Fail(const FString& Reason) { Message = Reason; return false; }
    static bool TestRefits(TFunctionRef<bool(bool, const TCHAR*)> Test);
    bool LoadRules();
    bool Valid(const FVigilProfileData& Data) const;
    bool ValidNight(const FVigilNightResult& Result) const;
    bool ValidEquipment(const FVigilEquipment& Equipment, const FVigilFighter& Owner,
                        int32 IdLimit, const TMap<int32, const FVigilGear*>* SnapshotInventory = nullptr) const;
    bool CreateFighter(FName Hero, const FString& Name);
    bool ChangeGear(FName Action, int32 UID);
    bool Buy(const FString& Arg);
    bool EditFighter(FName Action, const FString& Arg);
    bool EditSettings(FName Action, const FString& Arg);
    bool Award(const FVigilNightResult& Result, int32 Fighter);

    FString SavePath() const;
    bool LoadSlot(FString Slot, bool bAllowNew);
    bool Close(EVigilProfileIssue Why, const FString& Reason);
    void ReadDisk(FDisk& Out) const;
    bool Repair(FVigilProfileData& Data) const;
    bool Publish(const FVigilProfileData& Data, const FString& NewSlot, const TCHAR* Invalid, const TCHAR* Failure);
    bool Transact(TFunctionRef<bool()> Edit, EEdit Kind = EEdit::Command);
    void Sync();
};
