#include "VigilWire.h"
#include "VigilKeeper.h"

#include "Containers/StringConv.h"
#include "Misc/Compression.h"
#include "Misc/Crc.h"
#include <atomic>
#include <cstring>

namespace VigilWire
{
namespace
{
    // Version covers the schema AND the order of every table. No native
    // struct layouts, FName pool indices or previous snapshots on the wire.
    constexpr uint8 Version = 11;
    constexpr uint8 Snapshot = 'S', Submission = 'B';
    constexpr int32 Prefix = 6, Checksum = 4;
    constexpr int32 MaxFrameBytes = 48 * 1024, MaxBuildBytes = 192;
    constexpr int32 MaxTick = 1 << 28, MaxId = 1 << 28;
    constexpr int32 MaxSymbols = 256, MaxSymbolChars = 64;
    constexpr int32 MaxNameChars = 24;

    uint32 ReadLE(const uint8* Data, int32 Count)
    {
        uint32 Value = 0;
        for (int32 I = 0; I < Count; ++I) Value |= uint32(Data[I]) << (I * 8);
        return Value;
    }

    void AppendLE(TArray<uint8>& Data, uint32 Value, int32 Count)
    {
        for (int32 I = 0; I < Count; ++I) Data.Add(uint8(Value >> (I * 8)));
    }

    bool Wrap(uint8 Kind, const TArray<uint8>& Raw, TArray<uint8>& Bytes)
    {
        if (Raw.IsEmpty() || Raw.Num() > (Kind == Snapshot ? MaxFrameBytes : MaxBuildBytes)) return false;
        Bytes.Reset(Prefix + Raw.Num() + Checksum);
        Bytes.Add('V');
        Bytes.Add(Kind);
        Bytes.Add(Version);
        Bytes.Add(0);
        AppendLE(Bytes, Raw.Num(), 2);
        if (Kind == Snapshot && Raw.Num() >= 384)
        {
            int64 Size = 0;
            if (FCompression::CompressMemoryBound(NAME_Zlib, Size, int64(Raw.Num())) && Size > 0 && Size <= 65536)
            {
                Bytes.AddUninitialized(int32(Size));
                if (FCompression::CompressMemory(NAME_Zlib, Bytes.GetData() + Prefix, Size,
                    Raw.GetData(), int64(Raw.Num()), COMPRESS_BiasSpeed) && Size > 0 && Size + 16 < Raw.Num())
                {
                    Bytes[3] = 1;
                    Bytes.SetNum(Prefix + int32(Size), EAllowShrinking::No);
                }
            }
        }
        if (!Bytes[3])
        {
            Bytes.SetNum(Prefix, EAllowShrinking::No);
            Bytes.Append(Raw);
        }
        AppendLE(Bytes, FCrc::MemCrc32(Bytes.GetData(), Bytes.Num()), Checksum);
        return true;
    }

    // CRC protects the size and flags too. Check before allocating, inflating
    // or interning anything. A build never invokes a decompressor.
    bool Unwrap(const TArray<uint8>& Bytes, uint8 Kind, TArray<uint8>& Scratch,
                const uint8*& Data, int32& Size)
    {
        const int32 Limit = Kind == Snapshot ? MaxFrameBytes : MaxBuildBytes;
        const int32 Payload = Bytes.Num() - Prefix - Checksum;
        if (Payload <= 0 || Payload > Limit || Bytes[0] != 'V' || Bytes[1] != Kind ||
            Bytes[2] != Version || Bytes[3] > (Kind == Snapshot ? 1 : 0)) return false;
        const int32 Covered = Bytes.Num() - Checksum;
        if (FCrc::MemCrc32(Bytes.GetData(), Covered) != ReadLE(Bytes.GetData() + Covered, Checksum)) return false;
        Size = int32(ReadLE(Bytes.GetData() + 4, 2));
        Data = Bytes.GetData() + Prefix;
        if (!Bytes[3]) return Size == Payload;
        if (Size > Limit || Payload >= Size || Payload < 8 || (Data[0] & 15) != 8 || Data[0] > 0x78 ||
            (Data[1] & 32) || (Data[0] * 256 + Data[1]) % 31 != 0) return false;
        Scratch.SetNumZeroed(Size);
        if (!FCompression::UncompressMemory(NAME_Zlib, Scratch.GetData(), Size, Data, Payload)) return false;
        Data = Scratch.GetData();
        return true;
    }

    // Stable, frequent ids cost a byte. New rules and uncommon actions use a
    // bounded per-snapshot spelling table. Only authoritative snapshots use it.
    const TArray<FName>& Symbols()
    {
        static const TArray<FName> Table = {
            TEXT("martim"), TEXT("toxotes"), TEXT("kandelaptes"), TEXT("varangian"), TEXT("spatharios"), TEXT("melodos"), TEXT("alchemist"),
            TEXT("drowned_oarsman"), TEXT("cinder_archer"), TEXT("gilt_hound"), TEXT("bronze_sentinel"), TEXT("lamp_moth"), TEXT("marble_mourner"),
            TEXT("chain_warden"), TEXT("porphyry_empress"), TEXT("quadriga"), TEXT("echo"),
            TEXT("bellfounder"), TEXT("foundry_toll"), TEXT("foundry_echo"), TEXT("foundry_sweep"),
            TEXT("foundry_crush"), TEXT("bellOpen"), TEXT("bellSilenced"),
            TEXT("sounder"), TEXT("sounder_port"), TEXT("sounder_starboard"), TEXT("sounder_scull"), TEXT("sounder_breaker"),
            TEXT("locomotion"), TEXT("guard"), TEXT("dodge"), TEXT("charge"), TEXT("flask"), TEXT("revive"), TEXT("hit_light"), TEXT("hit_heavy"),
            TEXT("guard_hit"), TEXT("perfect_guard"), TEXT("guard_break"), TEXT("staggered"), TEXT("execute"), TEXT("executed"), TEXT("down"), TEXT("death"), TEXT("spawn"),
            TEXT("overhead"), TEXT("lunge"), TEXT("leap"), TEXT("arrow"), TEXT("stomp"), TEXT("chain_1"), TEXT("chain_2"), TEXT("chain_3"),
            TEXT("thrust_1"), TEXT("thrust_2"), TEXT("sweep_3"), TEXT("heavy"), TEXT("shot_1"), TEXT("shot_2"), TEXT("shot_3"), TEXT("loose"),
            TEXT("ember_1"), TEXT("ember_2"), TEXT("ember_3"), TEXT("ember"), TEXT("great_fire"), TEXT("glass_shard"), TEXT("glass_arrow"), TEXT("cinder_arrow"),
            TEXT("waiting"), TEXT("wave"), TEXT("breath"), TEXT("choice"), TEXT("boon"), TEXT("over"), TEXT("rang_out"), TEXT("fell"), TEXT("dawn"),
            TEXT("gilded"), TEXT("burning"), TEXT("drowned"), TEXT("lamplight"), TEXT("dusk"), TEXT("midnight"), TEXT("eclipse"),
            TEXT("line"), TEXT("arc"), TEXT("ring"), TEXT("fire"), TEXT("water"), TEXT("glass"), TEXT("bronze"), TEXT("gold"), TEXT("flesh"), TEXT("marble"), TEXT("ash"),
            TEXT("swing"), TEXT("hit"), TEXT("heal"), TEXT("light"), TEXT("execution"), TEXT("guarded"), TEXT("perfect"), TEXT("stagger"), TEXT("land"),
            TEXT("impact"), TEXT("loot"), TEXT("skill"), TEXT("tickDamage"), TEXT("standard"), TEXT("oil"), TEXT("rain"), TEXT("dome"), TEXT("burning_river"),
            TEXT("ember_step"), TEXT("lit_edge"), TEXT("kindling"), TEXT("gold_answer"), TEXT("last_leaf"), TEXT("gilders_hand"), TEXT("toll"), TEXT("deep_voice"), TEXT("aftersound"),
            TEXT("full_benches"), TEXT("two_captains"), TEXT("oil_on_water"), TEXT("second_breath"), TEXT("dry_throat"), TEXT("heavy_hands"), TEXT("keep_vigil"),
            TEXT("hub"), TEXT("joined"), TEXT("guard_thrust"), TEXT("shove"), TEXT("staff_sweep"), TEXT("shield_rush"),
            TEXT("plant_standard"), TEXT("harvest"), TEXT("roll_shot"), TEXT("mark"), TEXT("spill_oil"), TEXT("gold_leaf"),
            TEXT("raise_dome"), TEXT("axe_1"), TEXT("axe_2"), TEXT("axe_3"), TEXT("axe_heavy"), TEXT("haft_check"),
            TEXT("keel_splitter"), TEXT("iron_oath"), TEXT("shipbreaker"), TEXT("sabre_1"), TEXT("sabre_2"), TEXT("sabre_3"),
            TEXT("sabre_heavy"), TEXT("buckler_check"), TEXT("needle_step"), TEXT("mirror_guard"), TEXT("silk_cut"), TEXT("mace_1"),
            TEXT("mace_2"), TEXT("mace_3"), TEXT("mace_heavy"), TEXT("bell_check"), TEXT("peal"), TEXT("vespers"),
            TEXT("great_bell"), TEXT("jet_1"), TEXT("jet_2"), TEXT("jet_3"), TEXT("fire_pot"), TEXT("stock_check"),
            TEXT("brine"), TEXT("flashpoint"), TEXT("wildfire"), TEXT("fire_jet"), TEXT("light_furrow"), TEXT("bronze_wave"),
            TEXT("caltrops"), TEXT("tide"), TEXT("steam"), TEXT("blade"), TEXT("bleeding"), TEXT("soaked"),
            TEXT("oiled"), TEXT("hollow"), TEXT("twinned"), TEXT("sweep_low"), TEXT("sweep_high"), TEXT("slam"),
            TEXT("hook"), TEXT("anchor"), TEXT("singe"), TEXT("drink"), TEXT("lament"), TEXT("column"),
            TEXT("vein"), TEXT("diadem"), TEXT("sunder"), TEXT("chariot_charge"), TEXT("bite"), TEXT("furnace"),
            TEXT("scream"), TEXT("kick"), TEXT("guardBreak"), TEXT("perfectDodge"), TEXT("leaf"), TEXT("ignite"),
            TEXT("telegraph"), TEXT("telegraphEnd"), TEXT("shatter"), TEXT("bossPhase"), TEXT("watchStart"), TEXT("waveStart"),
            TEXT("watchClear"), TEXT("oath"), TEXT("ringOut"), TEXT("revived"), TEXT("weapon0"), TEXT("weapon1"),
            TEXT("weapon2"), TEXT("weapon3"), TEXT("bow0"), TEXT("bow1"), TEXT("bow2"), TEXT("bow3"),
            TEXT("staff0"), TEXT("staff1"), TEXT("staff2"), TEXT("staff3"), TEXT("axe0"), TEXT("axe1"),
            TEXT("axe2"), TEXT("axe3"), TEXT("sabre0"), TEXT("sabre1"), TEXT("sabre2"), TEXT("sabre3"),
            TEXT("mace0"), TEXT("mace1"), TEXT("mace2"), TEXT("mace3"), TEXT("siphon0"), TEXT("siphon1"),
            TEXT("siphon2"), TEXT("siphon3"), TEXT("head0"), TEXT("head1"), TEXT("head2"), TEXT("head3"),
            TEXT("body0"), TEXT("body1"), TEXT("body2"), TEXT("body3"), TEXT("hands0"), TEXT("hands1"),
            TEXT("hands2"), TEXT("hands3"), TEXT("feet0"), TEXT("feet1"), TEXT("feet2"), TEXT("feet3"),
            TEXT("charm0"), TEXT("charm1"), TEXT("charm2"), TEXT("charm3"),
            TEXT("undertow"), TEXT("river_step"), TEXT("cool_blood"), TEXT("cut_glass"), TEXT("starfall"), TEXT("clear_pane"),
            TEXT("water_echo"), TEXT("undertow_echo"), TEXT("short_wick"), TEXT("lamp_tithe"), TEXT("stone_nerves"),
            TEXT("quickening"), TEXT("twin_hounds"), TEXT("long_draw"), TEXT("shallow_cup"),
            TEXT("mattock"), TEXT("crossbow"), TEXT("codex"), TEXT("bolt"), TEXT("glass_script"), TEXT("windlass"),
            TEXT("mattock_1"), TEXT("mattock_2"), TEXT("mattock_3"), TEXT("mattock_heavy"), TEXT("mattock_check"), TEXT("shoulder_break"),
            TEXT("bolt_1"), TEXT("bolt_2"), TEXT("bolt_3"), TEXT("quarrel"), TEXT("stock_strike"), TEXT("pinning_roll"),
            TEXT("glyph_1"), TEXT("glyph_2"), TEXT("glyph_3"), TEXT("palimpsest"), TEXT("folio_check"), TEXT("illuminate"),
            TEXT("mattock0"), TEXT("mattock1"), TEXT("mattock2"), TEXT("mattock3"),
            TEXT("crossbow0"), TEXT("crossbow1"), TEXT("crossbow2"), TEXT("crossbow3"),
            TEXT("codex0"), TEXT("codex1"), TEXT("codex2"), TEXT("codex3"),
            TEXT("horologist"), TEXT("hour_sweep"), TEXT("hour_return"), TEXT("hour_sight"),
            TEXT("hour_noon"), TEXT("hour_eclipse"), TEXT("hourBroken"),
            TEXT("brine_jet"), TEXT("hot_wine"), TEXT("assay"), TEXT("passing_bell"), TEXT("backwash"),
            TEXT("thin_glass"), TEXT("carry_standard"), TEXT("open_eye"), TEXT("spare_oil"),
            TEXT("paid_back"), TEXT("borrowed_blow"), TEXT("call_response"), TEXT("two_tanks"),
            TEXT("all_at_once"), TEXT("honour_guard"), TEXT("narrow_choice"),
            TEXT("keeper"), TEXT("keeper_sweep"), TEXT("keeper_tamp"), TEXT("keeper_oil"),
            TEXT("keeper_loss"), TEXT("keeper_snuff"), TEXT("keeper_draw"), TEXT("keeper_open"),
            TEXT("lost_name"), TEXT("carried_name"), TEXT("name_fall"), TEXT("name_snuff"),
            TEXT("name_catch"), TEXT("name_home"), TEXT("name_drop"), TEXT("name_lost")
        };
        return Table;
    }

    const TMap<FName, int32>& SymbolCodes()
    {
        static const TMap<FName, int32> Codes = []
        {
            TMap<FName, int32> Result;
            const auto& Table = Symbols();
            Result.Reserve(Table.Num());
            for (int32 I = 0; I < Table.Num(); ++I) Result.Add(Table[I], I + 2);
            return Result;
        }();
        return Codes;
    }

    bool IsSymbol(const FString& Value)
    {
        if (Value.IsEmpty() || Value.Len() > MaxSymbolChars) return false;
        for (TCHAR C : Value)
            if (!(C >= 'a' && C <= 'z') && !(C >= 'A' && C <= 'Z') &&
                !(C >= '0' && C <= '9') && C != '_' && C != '-' && C != '.') return false;
        return true;
    }

    bool IsPlayerName(const FString& Value)
    {
        if (Value.IsEmpty() || Value.Len() > MaxNameChars || Value != Value.TrimStartAndEnd()) return false;
        for (TCHAR C : Value)
            if (C < 32 || (C >= 127 && C <= 159) || (C >= 0x2028 && C <= 0x202e) ||
                (C >= 0x2066 && C <= 0x2069)) return false;
        return true;
    }

    FName ReceiveSymbol(const FString& Spelling)
    {
        const FName Known(*Spelling, FNAME_Find);
        if (!Known.IsNone() || Spelling.Equals(TEXT("None"), ESearchCase::IgnoreCase)) return Known;
        // FNames persist for the life of the process. Bound even a hostile
        // listen host sending entirely new spellings in each valid frame.
        static std::atomic<int32> Added{0};
        constexpr int32 Limit = 2048;
        if (Added.load(std::memory_order_relaxed) >= Limit ||
            Added.fetch_add(1, std::memory_order_relaxed) >= Limit) return NAME_None;
        return FName(*Spelling);
    }

    // Unsigned LEB128, with a reserved zero for unset clocks. Relative
    // times are signed, so an action which began a tick ago costs one byte.
    struct FWriter
    {
        static constexpr bool Reading = false;
        bool Good = true;
        TArray<uint8> Raw;
        TArray<FName, TInlineAllocator<32>> Extra;

        void Var(uint32 Value)
        {
            if (!Good || Raw.Num() >= MaxFrameBytes) { Good = false; return; }
            while (Value >= 128)
            {
                Raw.Add(uint8(Value | 128));
                Value >>= 7;
            }
            Raw.Add(uint8(Value));
        }

        void UInt(int32 Value, int32 Limit = MaxId)
        {
            if (Value < 0 || Value > Limit) { Good = false; return; }
            Var(uint32(Value));
        }

        void Clock(int32 Value, int32 Tick)
        {
            if (Value < -MaxTick || Value > MaxTick || Tick < 0 || Tick > MaxTick) { Good = false; return; }
            const int32 D = Value - Tick;
            Var(Value == 0 ? 0u : uint32(D < 0 ? -2 * D : 2 * D + 1));
        }

        void Real(float Value)
        {
            if (!Good || !FMath::IsFinite(Value)) { Good = false; return; }
            uint32 Bits;
            FMemory::Memcpy(&Bits, &Value, sizeof(Bits));
            AppendLE(Raw, Bits, 4);
        }

        // Preserve fractional bars exactly, including a small positive HP.
        void Stat(float Value)
        {
            if (!FMath::IsFinite(Value) || FMath::Abs(Value) > 1.e8f) { Good = false; return; }
            if (Value >= 0 && Value < 65536 && Value == float(int32(Value))) Var(uint32(Value) + 1);
            else { Var(0); Real(Value); }
        }

        // Fixed point in the nave, a full float for outlying shots and effects.
        void Q(float Value, float Scale = 1000.f)
        {
            if (!Good || !FMath::IsFinite(Value) || FMath::Abs(Value) > 10000.f) { Good = false; return; }
            const int32 N = FMath::RoundToInt(Value * Scale);
            if (N >= -32767 && N <= 32767) AppendLE(Raw, uint16(N), 2);
            else { AppendLE(Raw, 0x8000, 2); Real(Value); }
        }

        void Text(const FString& Value, int32 Limit)
        {
            if (!Good || Value.Len() > Limit) { Good = false; return; }
            if (Value.IsEmpty()) { Var(0); return; }
            const auto Encoded = StringCast<UTF8CHAR>(*Value, Value.Len());
            const auto RoundTrip = StringCast<TCHAR>(Encoded.Get(), Encoded.Length());
            if (RoundTrip.Length() != Value.Len() ||
                FMemory::Memcmp(*Value, RoundTrip.Get(), Value.Len() * sizeof(TCHAR)) != 0 ||
                std::memchr(Encoded.Get(), 0, Encoded.Length())) { Good = false; return; }
            Var(Encoded.Length());
            Raw.Append(reinterpret_cast<const uint8*>(Encoded.Get()), Encoded.Length());
        }

        void Symbol(FName Value)
        {
            if (!Good) return;
            if (Value.IsNone()) { Var(0); return; }
            if (const int32* Code = SymbolCodes().Find(Value)) { Var(*Code); return; }
            const int32 Index = Extra.IndexOfByKey(Value);
            if (Index != INDEX_NONE) { Var(2 + Symbols().Num() + Index); return; }
            const FString Spelling = Value.ToString();
            if (Extra.Num() >= MaxSymbols || !IsSymbol(Spelling)) { Good = false; return; }
            Extra.Add(Value);
            Var(1);
            Text(Spelling, MaxSymbolChars);
        }
    };

    struct FReader
    {
        static constexpr bool Reading = true;
        const uint8* Data;
        int32 Left;
        bool Good = true;
        TArray<FName, TInlineAllocator<32>> Extra;

        FReader(const uint8* InData, int32 Size) : Data(InData), Left(Size) {}
        bool Done() const { return Good && Left == 0; }

        uint32 Take(int32 Count)
        {
            if (!Good || Count > Left) { Good = false; return 0; }
            const uint32 Value = ReadLE(Data, Count);
            Data += Count;
            Left -= Count;
            return Value;
        }

        uint32 Var(uint32 Limit)
        {
            uint32 Value = 0;
            for (int32 Shift = 0; Shift <= 28; Shift += 7)
            {
                const uint32 Byte = Take(1);
                if (!Good || (Shift == 28 && Byte > 15) || (Shift && !Byte)) break;
                Value |= (Byte & 127) << Shift;
                if (!(Byte & 128))
                {
                    if (Value <= Limit) return Value;
                    break;
                }
            }
            Good = false;
            return 0;
        }

        void UInt(int32& Value, int32 Limit = MaxId) { Value = int32(Var(uint32(Limit))); }

        void Clock(int32& Value, int32 Tick)
        {
            const int32 N = int32(Var(4 * MaxTick + 1));
            Value = N == 0 ? 0 : Tick + (N & 1 ? N / 2 : -N / 2);
            if (Value < -MaxTick || Value > MaxTick || (N && !Value)) Good = false;
        }

        void Real(float& Value)
        {
            const uint32 Bits = Take(4);
            if ((Bits & 0x7f800000u) == 0x7f800000u) { Good = false; return; }
            FMemory::Memcpy(&Value, &Bits, sizeof(Bits));
        }

        void Stat(float& Value)
        {
            const uint32 N = Var(65536);
            if (N) Value = float(N - 1);
            else Real(Value);
            if (FMath::Abs(Value) > 1.e8f) Good = false;
        }

        void Q(float& Value, float Scale = 1000.f)
        {
            const int32 N = int32(Take(2));
            if (N == 0x8000) Real(Value);
            else Value = float(N > 32767 ? N - 65536 : N) / Scale;
            if (FMath::Abs(Value) > 10000.f) Good = false;
        }

        void Text(FString& Value, int32 Limit)
        {
            const int32 Size = int32(Var(Limit * 4));
            if (!Good || Size > Left || std::memchr(Data, 0, Size)) { Good = false; return; }
            if (!Size) { Value.Reset(); return; }
            const auto Decoded = StringCast<TCHAR>(reinterpret_cast<const UTF8CHAR*>(Data), Size);
            if (Decoded.Length() <= 0 || Decoded.Length() > Limit) { Good = false; return; }
            // StringCast can substitute a replacement character. Require a
            // canonical UTF-8 spelling, including for non-BMP player names.
            const auto Check = StringCast<UTF8CHAR>(Decoded.Get(), Decoded.Length());
            if (Check.Length() != Size || FMemory::Memcmp(Data, Check.Get(), Size)) { Good = false; return; }
            Value = FString(Decoded.Length(), Decoded.Get());
            Data += Size;
            Left -= Size;
        }

        void Symbol(FName& Value)
        {
            const int32 Code = int32(Var(1 + Symbols().Num() + Extra.Num()));
            if (!Good) return;
            if (Code == 0) Value = NAME_None;
            else if (Code == 1)
            {
                FString Spelling;
                Text(Spelling, MaxSymbolChars);
                if (!Good || Extra.Num() >= MaxSymbols || !IsSymbol(Spelling)) { Good = false; return; }
                Value = ReceiveSymbol(Spelling);
                if (Value.IsNone()) { Good = false; return; }
                Extra.Add(Value);
            }
            else if (Code - 2 < Symbols().Num()) Value = Symbols()[Code - 2];
            else Value = Extra[Code - 2 - Symbols().Num()];
        }
    };

    // One schema instantiated for both const input and mutable output.
    template<class Archive, class ArrayType, class Visit>
    void List(Archive& Ar, ArrayType& Items, int32 Limit, Visit Item)
    {
        int32 Count = Items.Num();
        Ar.UInt(Count, Limit);
        if (!Ar.Good) return;
        if constexpr (Archive::Reading)
        {
            if (Count > Ar.Left) { Ar.Good = false; return; }
            Items.SetNum(Count);
        }
        for (auto& Entry : Items)
        {
            Item(Entry);
            if (!Ar.Good) break;
        }
    }

    template<class Archive, class ArrayType>
    void Names(Archive& Ar, ArrayType& Values, int32 Limit)
    {
        List(Ar, Values, Limit, [&Ar](auto& Value) { Ar.Symbol(Value); });
    }

    // Both code paths use the same cosmetic indices. Zero means unspecified.
    // With the six standard keys a complete appearance takes six bytes.
    struct FLookSlot
    {
        FName Key;
        TArray<FString> Options;
    };

    const TArray<FLookSlot>& Looks()
    {
        static const TArray<FLookSlot> Table = {
            {TEXT("face"), {TEXT("Martim"), TEXT("Eudokia"), TEXT("Thekla"), TEXT("Ragna"), TEXT("Niketas"), TEXT("Irene"), TEXT("Yusuf"), TEXT("Aquiline"), TEXT("Broad")}},
            {TEXT("build"), {TEXT("Stout"), TEXT("Lean"), TEXT("Tall")}},
            {TEXT("skin"), {TEXT("Olive"), TEXT("Umber"), TEXT("Ivory"), TEXT("Bronze")}},
            {TEXT("hair"), {TEXT("Iron grey"), TEXT("Black"), TEXT("Auburn"), TEXT("Shaved"), TEXT("Red headcloth"), TEXT("Silver braid")}},
            {TEXT("voice"), {TEXT("Gravel"), TEXT("Clear"), TEXT("Low")}},
            {TEXT("dye"), {TEXT("Madder"), TEXT("Ochre"), TEXT("Pine"), TEXT("Indigo"), TEXT("Tyrian"), TEXT("Peacock")}}
        };
        return Table;
    }

    template<class Archive, class MapType>
    void Look(Archive& Ar, MapType& Values)
    {
        int32 Used = 0;
        for (const FLookSlot& Slot : Looks())
        {
            int32 Code = 0;
            if constexpr (!Archive::Reading)
            {
                if (const FString* Value = Values.Find(Slot.Key))
                {
                    Code = Slot.Options.IndexOfByKey(*Value) + 1;
                    if (!Code) { Ar.Good = false; return; }
                    ++Used;
                }
            }
            Ar.UInt(Code, Slot.Options.Num());
            if constexpr (Archive::Reading)
            {
                if (Code) Values.Add(Slot.Key, Slot.Options[Code - 1]);
            }
        }
        if constexpr (!Archive::Reading)
        {
            if (Used != Values.Num()) Ar.Good = false;
        }
    }

    // Set codes do not alter a weapon's grade or its bounded attributes.
    // Refuse mismatched pairs before the build reaches combat or animation.
    bool DecodeSet(FName Hero, int32 Code, FName& Set)
    {
        if (!Code) { Set=NAME_None; return true; }
        if (Code==1 && Hero==TEXT("martim")) Set=TEXT("mattock");
        else if (Code==2 && Hero==TEXT("toxotes")) Set=TEXT("crossbow");
        else if (Code==3 && Hero==TEXT("kandelaptes")) Set=TEXT("codex");
        else return false;
        return true;
    }

    int32 EncodeSet(FName Hero, FName Set)
    {
        if (Set.IsNone()) return 0;
        FName Candidate;
        for (int32 Code=1; Code<=3; ++Code)
            if (DecodeSet(Hero,Code,Candidate) && Candidate==Set) return Code;
        return INDEX_NONE;
    }

    template<class Archive, class Actor>
    void Body(Archive& Ar, Actor& B, int32 Tick)
    {
        Ar.UInt(B.Id);
        Ar.Symbol(B.Kind);
        Ar.Text(B.Name, 64);
        Ar.Q(B.X); Ar.Q(B.Z); Ar.Q(B.Yaw, 5000.f);
        Ar.Stat(B.Hp); Ar.Stat(B.MaxHp); Ar.Stat(B.Stagger); Ar.Stat(B.MaxStagger);
        Ar.Q(B.Radius); Ar.Q(B.Height);
        Ar.Symbol(B.Action);
        Ar.Clock(B.ActionTick, Tick);
        Ar.Clock(B.SpawnTick, Tick);

        enum : int32
        {
            Raised = 1, Moving = 2, Timed = 4, Frozen = 8, Affected = 16, Aiming = 32,
            Special = 64, Dying = 128, Shielded = 256, Blessed = 512, Dressed = 1024,
            QuickPump = 2048, SunFountain = 4096, SteadyVoice = 8192, Wide = 16384
        };
        int32 Parts = (B.Y != 0 ? Raised : 0) | (B.Vx != 0 || B.Vz != 0 ? Moving : 0)
            | (B.Windup || B.Active || B.Recovery ? Timed : 0) | (B.FrozenUntil ? Frozen : 0)
            | (B.Conditions ? Affected : 0) | (B.Target ? Aiming : 0)
            | (B.Phase != 1 || B.Phases != 1 || B.Variant || !B.EchoOf.IsNone() || !B.Trait.IsNone() ? Special : 0)
            | (B.DeathTick ? Dying : 0) | (B.Shield != 0 ? Shielded : 0) | (!B.Boons.IsEmpty() ? Blessed : 0)
            | (B.Gear || B.Tier != 1 || !B.Build.Look.IsEmpty() || !B.Build.WeaponSet.IsNone() ? Dressed : 0);
        // Only these four talents change a guest's visible timing or geometry.
        // Keep the remaining authoritative build and AI state on the host.
        if constexpr (!Archive::Reading)
        {
            if (B.Build.Talents.Contains(TEXT("quick_pump"))) Parts |= QuickPump;
            if (B.Build.Talents.Contains(TEXT("sun_fountain"))) Parts |= SunFountain;
            if (B.Build.Talents.Contains(TEXT("steady_voice"))) Parts |= SteadyVoice;
            if (B.Build.Talents.Contains(TEXT("wide"))) Parts |= Wide;
        }
        Ar.UInt(Parts, 32767);
        if constexpr (Archive::Reading)
        {
            B.Build.Talents.Reset();
            if (Parts & QuickPump) B.Build.Talents.Add(TEXT("quick_pump"));
            if (Parts & SunFountain) B.Build.Talents.Add(TEXT("sun_fountain"));
            if (Parts & SteadyVoice) B.Build.Talents.Add(TEXT("steady_voice"));
            if (Parts & Wide) B.Build.Talents.Add(TEXT("wide"));
        }
        if (Parts & Raised) Ar.Q(B.Y);
        if (Parts & Moving) { Ar.Q(B.Vx, 100.f); Ar.Q(B.Vz, 100.f); }
        if (Parts & Timed) { Ar.UInt(B.Windup, 1000000); Ar.UInt(B.Active, 1000000); Ar.UInt(B.Recovery, 1000000); }
        if (Parts & Frozen) Ar.Clock(B.FrozenUntil, Tick);
        if (Parts & Affected) Ar.UInt(B.Conditions, 65535);
        if (Parts & Aiming) Ar.UInt(B.Target);
        if (Parts & Special)
        {
            Ar.UInt(B.Phase, 64); Ar.UInt(B.Phases, 64); Ar.UInt(B.Variant, 65535);
            Ar.Symbol(B.EchoOf); Ar.Symbol(B.Trait);
        }
        if (Parts & Dying) Ar.Clock(B.DeathTick, Tick);
        if (Parts & Shielded) Ar.Stat(B.Shield);
        if (Parts & Blessed)
        {
            Names(Ar, B.Boons, 64);
            // The decoded boon list controls the optional payload in both
            // directions. Echoes can carry the original fighter's signature.
            const FName Owner=B.Kind==TEXT("echo") ? B.EchoOf : B.Kind;
            if (Owner==TEXT("kandelaptes") && B.Boons.Contains(TEXT("spare_oil")))
            {
                Ar.UInt(B.Combat.OilCharges, 2);
                Ar.Clock(B.Combat.OilRecharge, Tick);
            }
            else if (Owner==TEXT("alchemist") && B.Boons.Contains(TEXT("two_tanks")))
            {
                int32 Brine=B.Combat.bBrine ? 1 : 0;
                Ar.UInt(Brine, 1);
                if constexpr (Archive::Reading) B.Combat.bBrine=Brine!=0;
            }
            else if (Owner==TEXT("varangian") && B.Boons.Contains(TEXT("paid_back")))
                Ar.Clock(B.Combat.PaidUntil, Tick);
            else if (Owner==TEXT("spatharios") && B.Boons.Contains(TEXT("borrowed_blow")))
                Ar.Clock(B.Combat.BorrowedUntil, Tick);
        }
        if (Parts & Dressed)
        {
            Ar.UInt(B.Gear, 4095); Ar.UInt(B.Tier, 4);
            const FName Owner=B.Kind==TEXT("echo") ? B.EchoOf : B.Kind;
            int32 Loadout=0;
            if constexpr (!Archive::Reading)
            {
                Loadout=EncodeSet(Owner,B.Build.WeaponSet);
                if (Loadout==INDEX_NONE) { Ar.Good=false; return; }
            }
            Ar.UInt(Loadout, 3);
            if constexpr (Archive::Reading)
                if (!DecodeSet(Owner,Loadout,B.Build.WeaponSet)) { Ar.Good=false; return; }
            Look(Ar, B.Build.Look);
        }
        if constexpr (Archive::Reading)
        {
            B.PrevX = B.X;
            B.PrevZ = B.Z;
            if (B.IsHero()) B.Build.Hero = B.Kind;
            else if (!B.EchoOf.IsNone()) B.Build.Hero = B.EchoOf;
            B.Build.Gear = B.Gear;
            B.Build.Tier = B.Tier;
        }
        if (!Ar.Good || !B.IsHero()) return;

        Ar.Stat(B.Stamina); Ar.Stat(B.MaxStamina); Ar.Stat(B.Fervour); Ar.Stat(B.MaxFervour);
        Ar.Q(B.Charge, 10000.f);
        for (auto& Cooldown : B.Cooldowns) Ar.Clock(Cooldown, Tick);
        Ar.UInt(B.Flasks, 255); Ar.UInt(B.Combo, 65535);
        Ar.UInt(B.Tesserae); Ar.UInt(B.Experience); Ar.UInt(B.Banked); Ar.UInt(B.BaseLoot);
        Names(Ar, B.Drops, 256); Names(Ar, B.Offers, 16);
        Ar.Symbol(B.Purse); Ar.Symbol(B.Vote); Ar.Symbol(B.Killer); Ar.Symbol(B.Picked);
        Ar.Clock(B.DownUntil, Tick); Ar.UInt(B.Downs); Ar.UInt(B.LastSeq, MAX_int32);
        Ar.Q(B.ReviveProgress, 10000.f);
        // VigilCamera keeps aim through an archer's release while guard is held.
        int32 Flags = int32(B.Out) | (B.RungOut << 1) | (B.SecondWind << 2) | (B.Ready << 3) | (B.Paid << 4)
            | ((B.Input.Buttons & VigilButton::Guard) ? 32 : 0)
            | (B.Combat.Haste>Tick ? 64 : 0) | (B.Combat.Regen>Tick ? 128 : 0)
            | (B.Combat.Soaked>Tick ? 256 : 0) | (B.Combat.AuraSlow>0.f ? 512 : 0) | (B.Combat.Pinned>Tick ? 1024 : 0);
        Ar.UInt(Flags, 2047);
        // One byte on departed seats only. A voluntary Dawn must survive
        // later team outcomes, dropped events and reconnect snapshots.
        int32 Departure=0;
        if (Flags & 3)
        {
            if constexpr (!Archive::Reading)
            {
                if (B.RungWatch<0 || B.RungWatch>12 || (B.RungDawn && (!B.RungOut || B.Out || B.RungWatch<9)))
                { Ar.Good=false; return; }
                Departure=B.RungWatch | (B.RungDawn ? 16 : 0);
            }
            Ar.UInt(Departure,28);
            if ((Departure&15)>12 || ((Departure&16) && ((Flags&3)!=2 || (Departure&15)<9)))
            { Ar.Good=false; return; }
        }
        if constexpr (Archive::Reading)
        {
            B.RungWatch=Departure&15;
            B.RungDawn=(Departure&16)!=0;
        }
        // Guest locomotion needs the expiry tick, including recovery from exhaustion.
        if (Flags & 64) Ar.Clock(B.Combat.Haste, Tick);
        if (Flags & 128) Ar.Clock(B.Combat.Regen, Tick);
        if (Flags & 256) Ar.Clock(B.Combat.Soaked, Tick);
        if (Flags & 512) Ar.Q(B.Combat.AuraSlow, 10000.f);
        if (Flags & 1024) Ar.Clock(B.Combat.Pinned, Tick);
        if constexpr (Archive::Reading)
        {
            B.Out = (Flags & 1) != 0;
            B.RungOut = (Flags & 2) != 0;
            B.SecondWind = (Flags & 4) != 0;
            B.Ready = (Flags & 8) != 0;
            B.Paid = (Flags & 16) != 0;
            B.Input.Buttons = (Flags & 32) ? VigilButton::Guard : 0;
        }
    }

    template<class Archive, class Moment>
    void Event(Archive& Ar, Moment& E, int32 Tick)
    {
        Ar.Symbol(E.Type); Ar.Clock(E.Tick, Tick);
        Ar.UInt(E.By); Ar.UInt(E.Target);
        // Most events need only a few of these groups. In particular a hit
        // need not carry the fields of a shot, a vote or a reward.
        enum : int32
        {
            Style = 1, Contact = 2, At = 4, Direction = 8, Credit = 16, Reference = 32,
            Aim = 64, Effect = 128, Progress = 256
        };
        int32 Parts = (!E.Kind.IsNone() || !E.Move.IsNone() ? Style : 0)
            | (!E.Weight.IsNone() || !E.Element.IsNone() || !E.Material.IsNone() ? Contact : 0)
            | (E.X != 0 || E.Y != 0 || E.Z != 0 ? At : 0) | (E.Dx != 0 || E.Dz != 0 ? Direction : 0)
            | (E.Damage != 0 || E.Amount != 0 ? Credit : 0) | (E.Id || E.Projectile ? Reference : 0)
            | (E.Tx != 0 || E.Tz != 0 || E.Yaw != 0 ? Aim : 0)
            | (E.Power != 0 || E.Radius != 0 || E.Splash != 0 ? Effect : 0)
            | (E.Phase || E.Watch || E.Wave || !E.Result.IsNone() ? Progress : 0);
        Ar.UInt(Parts, 511);
        if (Parts & Style) { Ar.Symbol(E.Kind); Ar.Symbol(E.Move); }
        if (Parts & Contact) { Ar.Symbol(E.Weight); Ar.Symbol(E.Element); Ar.Symbol(E.Material); }
        if (Parts & At) { Ar.Q(E.X); Ar.Q(E.Y); Ar.Q(E.Z); }
        if (Parts & Direction) { Ar.Q(E.Dx, 10000.f); Ar.Q(E.Dz, 10000.f); }
        if (Parts & Credit) { Ar.Stat(E.Damage); Ar.Stat(E.Amount); }
        if (Parts & Reference) { Ar.UInt(E.Id); Ar.UInt(E.Projectile); }
        if (Parts & Aim) { Ar.Q(E.Tx); Ar.Q(E.Tz); Ar.Q(E.Yaw, 5000.f); }
        if (Parts & Effect) { Ar.Q(E.Power, 10000.f); Ar.Q(E.Radius); Ar.Q(E.Splash); }
        if (Parts & Progress) { Ar.UInt(E.Phase); Ar.UInt(E.Watch); Ar.UInt(E.Wave); Ar.Symbol(E.Result); }
        int32 Flags = int32(E.Killed) | (E.Crit << 1) | (E.On << 2) | (E.Broken << 3) | (E.Boss << 4);
        Ar.UInt(Flags, 31);
        if constexpr (Archive::Reading)
        {
            E.Killed = (Flags & 1) != 0;
            E.Crit = (Flags & 2) != 0;
            E.On = (Flags & 4) != 0;
            E.Broken = (Flags & 8) != 0;
            E.Boss = (Flags & 16) != 0;
        }
    }

    template<class Archive, class State>
    void FrameData(Archive& Ar, State& F)
    {
        Ar.UInt(F.Tick, MaxTick);
        Ar.UInt(F.LocalId); Ar.UInt(F.LockId); Ar.UInt(F.Host);
        Ar.Symbol(F.Phase); Ar.Symbol(F.State); Ar.Symbol(F.Difficulty); Ar.Symbol(F.Result);
        Ar.UInt(F.Watch, 65535); Ar.UInt(F.Wave, 65535); Ar.UInt(F.Waves, 65535);
        Ar.Clock(F.Until, F.Tick); Ar.Clock(F.NextWave, F.Tick); Ar.Clock(F.WaveStart, F.Tick);
        Ar.UInt(F.EnemiesLeft, 65535); Ar.UInt(F.Lamps, 4095);
        int32 Flags = int32(F.Boss) | (F.Online << 1) | (F.Paused << 2) | (F.Bellfounder << 3) | (F.Sounding << 4) | (F.Hour << 5) | (F.Keeper << 6) | (F.Original << 7);
        Ar.UInt(Flags, 255);
        if constexpr (Archive::Reading)
        {
            F.Boss = (Flags & 1) != 0;
            F.Online = (Flags & 2) != 0;
            F.Paused = (Flags & 4) != 0;
            F.Bellfounder = (Flags & 8) != 0;
            F.Sounding = (Flags & 16) != 0;
            F.Hour = (Flags & 32) != 0;
            F.Keeper = (Flags & 64) != 0;
            F.Original = (Flags & 128) != 0;
        }
        if (F.Original && (F.Watch>9 || (Flags&120))) { Ar.Good=false; return; }
        Ar.Q(F.Flood); Ar.Stat(F.RewardNow); Ar.Stat(F.RewardNext);
        Names(Ar, F.Oaths, 64); Names(Ar, F.OathOffers, 16);
        Ar.Text(F.NightId, 128); Ar.Text(F.Address, 256); Ar.Text(F.Notice, 512);

        List(Ar, F.Bodies, 128, [&](auto& B) { Body(Ar, B, F.Tick); });
        if (F.Original)
        {
            for (const auto& Member:F.Bodies)
                if (Member.IsHero() && (!Vigil::FirstHero(Member.Kind) || !Member.Build.WeaponSet.IsNone() ||
                    Member.RungDawn || Member.RungWatch>9)) { Ar.Good=false; return; }
        }
        List(Ar, F.Shots, 512, [&](auto& P)
        {
            Ar.UInt(P.Id); Ar.UInt(P.By); Ar.Symbol(P.Kind);
            Ar.Q(P.X); Ar.Q(P.Y); Ar.Q(P.Z);
            Ar.Q(P.Vx, 100.f); Ar.Q(P.Vy, 100.f); Ar.Q(P.Vz, 100.f); Ar.Q(P.Power, 10000.f);
            int32 Friendly = P.Friendly ? 1 : 0;
            Ar.UInt(Friendly, 1);
            if constexpr (Archive::Reading) P.Friendly = Friendly != 0;
        });
        List(Ar, F.Fields, 256, [&](auto& Z)
        {
            Ar.UInt(Z.Id); Ar.UInt(Z.By); Ar.Symbol(Z.Kind);
            Ar.Q(Z.X); Ar.Q(Z.Z); Ar.Q(Z.R); Ar.Q(Z.Tx); Ar.Q(Z.Tz);
            Ar.Clock(Z.Warn, F.Tick); Ar.Clock(Z.Start, F.Tick); Ar.Clock(Z.End, F.Tick);
            Ar.Clock(Z.Until, F.Tick); Ar.Clock(Z.Lit, F.Tick);
        });
        List(Ar, F.Warnings, 256, [&](auto& W)
        {
            Ar.UInt(W.Id); Ar.UInt(W.By);
            Ar.Clock(W.Tick, F.Tick); Ar.Clock(W.Lands, F.Tick); Ar.Clock(W.AimLockTick, F.Tick);
            Ar.Symbol(W.Shape); Ar.Symbol(W.Move);
            Ar.Q(W.X); Ar.Q(W.Z); Ar.Q(W.Yaw, 5000.f);
            Ar.Q(W.Length); Ar.Q(W.Width); Ar.Q(W.Radius); Ar.Q(W.Angle, 100.f);
            int32 Red = W.Red ? 1 : 0;
            Ar.UInt(Red, 1);
            if constexpr (Archive::Reading) W.Red = Red != 0;
        });
        Ar.UInt(F.EventSequence, MAX_int32);
        List(Ar, F.Events, 1024, [&](auto& E) { Event(Ar, E, F.Tick); });
    }

    // Build IDs are table indices. No submitted string becomes an FName.
    // Path counts and gear grades determine which effects the fighter gets.
    // Tools/Wire checks these tables against the native profile rules.
    enum EAttribute : int32 { Might, Vigour, Fervour, Grace };
    struct FHeroRule
    {
        FName Hero;
        EAttribute Primary, Secondary;
        FName Paths[3][5];
    };

    const TArray<FHeroRule>& Heroes()
    {
        static const TArray<FHeroRule> Table = {
            {TEXT("martim"), Might, Fervour, {
                {TEXT("frugal_guard"), TEXT("return"), TEXT("shelter"), TEXT("shockwave"), TEXT("living_gate")},
                {TEXT("wide"), TEXT("bleed"), TEXT("wind"), TEXT("red"), TEXT("long_furrow")},
                {TEXT("patient"), TEXT("steady"), TEXT("restore"), TEXT("exposed"), TEXT("clean_blow")}
            }},
            {TEXT("toxotes"), Might, Grace, {
                {TEXT("farsight"), TEXT("long_mark"), TEXT("keen"), TEXT("pass_on"), TEXT("heartwood")},
                {TEXT("loose_step"), TEXT("light_roll"), TEXT("restock"), TEXT("burst_step"), TEXT("parthian")},
                {TEXT("caltrops"), TEXT("pin"), TEXT("wire"), TEXT("downpour"), TEXT("glass_net")}
            }},
            {TEXT("kandelaptes"), Fervour, Might, {
                {TEXT("slow_burn"), TEXT("kindle_all"), TEXT("scorch"), TEXT("spread"), TEXT("conflagration")},
                {TEXT("thick_leaf"), TEXT("warm_leaf"), TEXT("twin_leaf"), TEXT("gild_burst"), TEXT("second_skin")},
                {TEXT("clear_eye"), TEXT("more_shards"), TEXT("splinter"), TEXT("glassfall"), TEXT("kaleidoscope")}
            }},
            {TEXT("varangian"), Might, Vigour, {
                {TEXT("oak_haft"), TEXT("ballast"), TEXT("iron_grip"), TEXT("long_oath"), TEXT("hold_fast")},
                {TEXT("broad_edge"), TEXT("axe_bite"), TEXT("long_keel"), TEXT("keel_bell"), TEXT("breaker_wave")},
                {TEXT("cornered"), TEXT("oars_rest"), TEXT("trade_fury"), TEXT("vengeance"), TEXT("blood_price")}
            }},
            {TEXT("spatharios"), Might, Grace, {
                {TEXT("quick_parry"), TEXT("parry_return"), TEXT("guard_bite"), TEXT("mirror_length"), TEXT("mirror_bloom")},
                {TEXT("red_needle"), TEXT("long_thread"), TEXT("seam_rip"), TEXT("silk_sway"), TEXT("scarlet_ribbon")},
                {TEXT("light_sandals"), TEXT("long_needle"), TEXT("courier"), TEXT("quick_return"), TEXT("last_word")}
            }},
            {TEXT("melodos"), Fervour, Vigour, {
                {TEXT("ring_outward"), TEXT("bronze_choir"), TEXT("low_note"), TEXT("clear_tone"), TEXT("resonance")},
                {TEXT("warm_bells"), TEXT("wide_vespers"), TEXT("steady_voice"), TEXT("kind_hands"), TEXT("matins")},
                {TEXT("tower_guard"), TEXT("tower_mace"), TEXT("chime"), TEXT("broad_bell"), TEXT("fourth_bell")}
            }},
            {TEXT("alchemist"), Fervour, Might, {
                {TEXT("deep_well"), TEXT("salt_crust"), TEXT("boiler"), TEXT("vapour"), TEXT("scald")},
                {TEXT("long_tube"), TEXT("quick_pump"), TEXT("stout_stock"), TEXT("wide_pot"), TEXT("double_nozzle")},
                {TEXT("smoulder"), TEXT("ash_mark"), TEXT("oilskin"), TEXT("spark"), TEXT("sun_fountain")}
            }}
        };
        return Table;
    }

    bool ValidFace(int32 Index, const TMap<FName, FString>& Values)
    {
        const FString* Face = Values.Find(TEXT("face"));
        return !Face || *Face == Looks()[0].Options[Index] || *Face == TEXT("Aquiline") || *Face == TEXT("Broad");
    }

    // Each slot supplies a primary stat plus 0..3 rank, and from Worked
    // onwards a secondary stat of grade + 1. Gear zero can also be unequipped.
    struct FLoadout
    {
        int32 Min[4] = {}, Max[4] = {};
        bool Ranked[4] = {};
        TArray<FName> Perks;

        FLoadout(const FHeroRule& Hero, int32 Gear)
        {
            const EAttribute Main[] = {Hero.Primary, Vigour, Vigour, Might, Grace, Fervour};
            const EAttribute Other[] = {Hero.Secondary, Grace, Might, Grace, Vigour, Grace};
            static constexpr int32 Base[] = {2, 3, 5, 7};
            static const FName Traits[6][2] = {
                {TEXT("stagger"), TEXT("execution")}, {TEXT("guard"), TEXT("perfect")},
                {TEXT("health"), TEXT("stamina")}, {TEXT("damage"), TEXT("critical")},
                {TEXT("dodge"), TEXT("evasion")}, {TEXT("skill"), TEXT("devotion")}
            };
            for (int32 Slot = 0; Slot < 6; ++Slot)
            {
                const int32 Grade = (Gear >> (Slot * 2)) & 3;
                Max[Main[Slot]] += Base[Grade] + 3;
                if (Grade > 0)
                {
                    Ranked[Main[Slot]] = true;
                    Min[Main[Slot]] += Base[Grade];
                    Min[Other[Slot]] += Grade + 1;
                    Max[Other[Slot]] += Grade + 1;
                }
                if (Grade >= 2) Perks.Add(Traits[Slot][Grade - 2]);
            }
        }

        int32 Bound(int32 Attribute, int32 Points) const
        {
            // One point alone is impossible if every primary is empty/plain.
            if (!Ranked[Attribute] && Points == Min[Attribute] + 1) return Min[Attribute];
            return FMath::Clamp(Points, Min[Attribute], Max[Attribute]);
        }

        float Bonus(FName Trait, float Value = .05f) const { return Perks.Contains(Trait) ? Value : 0.f; }

        void Expand(const int32* Stats, FVigilBuild& B) const
        {
            B.Perks = Perks;
            B.Tier = 1 + (B.Gear & 3);
            const float M = Stats[Might] * .01f, V = Stats[Vigour] * .01f;
            const float F = Stats[Fervour] * .01f, G = Stats[Grace] * .01f;
            B.Damage = 1.f + M + Bonus(TEXT("damage"));
            B.Stagger = 1.f + M + Bonus(TEXT("stagger"));
            B.Health = 1.f + V + Bonus(TEXT("health"));
            B.Stamina = 1.f + V + Bonus(TEXT("stamina"), .15f);
            B.SkillDamage = 1.f + F + Bonus(TEXT("skill"));
            B.FervourGain = 1.f + F + Bonus(TEXT("devotion"), .25f);
            B.CritChance = .06f + G * .2f + Bonus(TEXT("critical"), .08f);
            B.DodgeCost = 1.f - G * .5f - Bonus(TEXT("dodge")) - Bonus(TEXT("evasion"), .2f);
            B.PerfectWindow = 1.f + G + Bonus(TEXT("perfect"), .2f);
            B.Execution = 1.f + Bonus(TEXT("execution"), .25f);
            B.GuardCost = (B.Talents.Contains(TEXT("frugal_guard")) ? .8f : 1.f) * (1.f - Bonus(TEXT("guard")));
        }
    };

    bool FiniteStats(const FVigilBuild& B)
    {
        return FMath::IsFinite(B.Damage) && FMath::IsFinite(B.Stagger) && FMath::IsFinite(B.Health)
            && FMath::IsFinite(B.Stamina) && FMath::IsFinite(B.SkillDamage) && FMath::IsFinite(B.FervourGain)
            && FMath::IsFinite(B.CritChance) && FMath::IsFinite(B.DodgeCost) && FMath::IsFinite(B.PerfectWindow)
            && FMath::IsFinite(B.Execution) && FMath::IsFinite(B.GuardCost);
    }
}

void TrimHistory(TArray<FVigilEvent>& Recent, int32 Tick, bool Room)
{
    // Direct snapshots cover up to six lost datagrams at 30 Hz. A room
    // resume can recover the most recent second. Avoid playing a long
    // backlog of old sounds after a slow reconnect or a large explosion.
    const int32 Since=Tick-(Room ? 60 : 12);
    int32 First=FMath::Max(0,Recent.Num()-(Room ? 192 : 96));
    while (First<Recent.Num() && Recent[First].Tick<=Since) ++First;
    if (First) Recent.RemoveAt(0,First,EAllowShrinking::No);
}

int32 QueueEvents(const FVigilFrame& Incoming, const FVigilFrame* Previous, TArray<FVigilEvent>& Pending)
{
    const bool Same=Previous && Incoming.NightId==Previous->NightId;
    const int32 Delta=Same ? Incoming.EventSequence-Previous->EventSequence : Incoming.Events.Num();
    const int32 Fresh=FMath::Clamp(Delta,0,Incoming.Events.Num());
    if (Fresh) Pending.Append(Incoming.Events.GetData()+Incoming.Events.Num()-Fresh,Fresh);
    return FMath::Max(0,Delta-Fresh);
}

bool Encode(const FVigilFrame& Frame, TArray<uint8>& Bytes)
{
    Bytes.Reset();
    FWriter Ar;
    Ar.Raw.Reserve(1536);
    FrameData(Ar, Frame);
    return Ar.Good && Wrap(Snapshot, Ar.Raw, Bytes);
}

bool Decode(const TArray<uint8>& Bytes, FVigilFrame& Frame)
{
    TArray<uint8> Scratch;
    const uint8* Data = nullptr;
    int32 Size = 0;
    if (!Unwrap(Bytes, Snapshot, Scratch, Data, Size)) return false;
    FReader Ar(Data, Size);
    FVigilFrame Result;
    FrameData(Ar, Result);
    if (!Ar.Done()) return false;
    Frame = MoveTemp(Result);
    return true;
}

bool PackBuild(const FVigilBuild& Build, const FString& Name, TArray<uint8>& Bytes)
{
    Bytes.Reset();
    const int32 Index = Heroes().IndexOfByPredicate([&](const FHeroRule& H) { return H.Hero == Build.Hero; });
    const int32 SetCode=EncodeSet(Build.Hero,Build.WeaponSet);
    if (Index == INDEX_NONE || Index>=8 || SetCode==INDEX_NONE || !IsPlayerName(Name) || !FiniteStats(Build) ||
        Build.Gear < 0 || Build.Gear > 4095 || Build.Talents.Num() > 10 || Build.Perks.Num() > 6 ||
        !ValidFace(Index, Build.Look)) return false;

    const FHeroRule& Hero = Heroes()[Index];
    const FLoadout Equipment(Hero, Build.Gear);
    for (FName Perk : Build.Perks) if (!Equipment.Perks.Contains(Perk)) return false;
    FWriter Ar;
    Ar.Raw.Reserve(64);
    // Keep the seven fighter indices in the low bits. Set zero preserves
    // every original field offset, even for a plain or unequipped weapon.
    Ar.UInt(Index | (SetCode << 3));
    Ar.UInt(Build.Gear);
    int32 Spent = 0;
    for (const auto& Path : Hero.Paths)
    {
        int32 Count = 0;
        while (Count < 5 && Build.Talents.Contains(Path[Count])) ++Count;
        Spent += Count;
        Ar.UInt(Count);
    }
    if (Spent != Build.Talents.Num()) return false;

    // Invert one computed multiplier per attribute. All eleven modifiers
    // are reconstructed together, so inconsistent secondary claims cannot win.
    const float Multipliers[] = {
        Build.Damage - Equipment.Bonus(TEXT("damage")), Build.Health - Equipment.Bonus(TEXT("health")),
        Build.SkillDamage - Equipment.Bonus(TEXT("skill")), Build.PerfectWindow - Equipment.Bonus(TEXT("perfect"), .2f)
    };
    for (int32 I = 0; I < 4; ++I)
    {
        const int32 Points = FMath::RoundToInt(FMath::Clamp(Multipliers[I] - 1.f, 0.f, 1.f) * 100.f);
        Ar.UInt(Equipment.Bound(I, Points));
    }
    Look(Ar, Build.Look);
    Ar.Text(Name, MaxNameChars);
    return Ar.Good && Wrap(Submission, Ar.Raw, Bytes);
}

bool ReadBuild(const TArray<uint8>& Bytes, FVigilBuild& Build, FString& Name)
{
    TArray<uint8> Scratch;
    const uint8* Data = nullptr;
    int32 Size = 0;
    if (!Unwrap(Bytes, Submission, Scratch, Data, Size)) return false;
    FReader Ar(Data, Size);
    FVigilBuild Result;
    FString Player;
    int32 ClassAndSet = 0;
    Ar.UInt(ClassAndSet, 31);
    Ar.UInt(Result.Gear, 4095);
    const int32 Index=ClassAndSet & 7;
    if (!Ar.Good || !Heroes().IsValidIndex(Index) ||
        !DecodeSet(Heroes()[Index].Hero,ClassAndSet >> 3,Result.WeaponSet)) return false;

    const FHeroRule& Hero = Heroes()[Index];
    Result.Hero = Hero.Hero;
    for (const auto& Path : Hero.Paths)
    {
        int32 Count = 0;
        Ar.UInt(Count, 5);
        if (!Ar.Good || Result.Talents.Num() + Count > 10) return false;
        for (int32 I = 0; I < Count; ++I) Result.Talents.Add(Path[I]);
    }
    const FLoadout Equipment(Hero, Result.Gear);
    int32 Stats[4] = {};
    for (int32 I = 0; I < 4; ++I)
    {
        Ar.UInt(Stats[I], 100);
        if (!Ar.Good || Stats[I] != Equipment.Bound(I, Stats[I])) return false;
    }
    Look(Ar, Result.Look);
    Ar.Text(Player, MaxNameChars);
    if (!Ar.Done() || !IsPlayerName(Player) || !ValidFace(Index, Result.Look)) return false;
    Equipment.Expand(Stats, Result);
    Build = MoveTemp(Result);
    Name = MoveTemp(Player);
    return true;
}

namespace
{
    template<class T, class Blend>
    void BlendPairs(TArray<T>& Items, const TArray<T>& Next, Blend Apply)
    {
        for (int32 I = 0; I < Items.Num(); ++I)
        {
            T& P = Items[I];
            const T* Q = Next.IsValidIndex(I) && Next[I].Id == P.Id ? &Next[I]
                : Next.FindByPredicate([&](const T& Other) { return P.Id == Other.Id; });
            if (Q) Apply(P, *Q);
        }
    }
}

void Interpolate(const FVigilFrame& A, const FVigilFrame& B, float Alpha, FVigilFrame& Out)
{
    if (&Out == &A || &Out == &B)
    {
        FVigilFrame Sample;
        Interpolate(A, B, Alpha, Sample);
        Out = MoveTemp(Sample);
        return;
    }

    const float T = FMath::IsFinite(Alpha) ? FMath::Clamp(Alpha, 0.f, 1.f) : 0.f;
    const bool bReset = A.NightId != B.NightId || A.State != B.State || A.Original != B.Original;
    const bool bLobbyUpdate = A.Tick == B.Tick && A.Phase == TEXT("waiting");
    const bool bStale = !bReset && B.Tick < A.Tick;
    const bool bUseNext = !bStale && (T >= 1.f || (T > 0.f && (bReset || bLobbyUpdate)));
    // Delayed playback holds the previous roster, actions, UI and inventory
    // until the render cursor reaches B. Never replay an event while sampling.
    Out = bUseNext ? B : A;
    Out.Events.Reset();
    if (bUseNext || T <= 0.f || bStale || &A == &B) return;
    const double Offset = double(B.Tick - A.Tick) * double(T);
    const int32 Whole = FMath::FloorToInt32(Offset);
    Out.Tick = A.Tick + Whole;
    if (A.Watch != B.Watch) return;
    Out.PoseFraction = FMath::Min(.999999f, float(Offset - Whole));

    const auto Lerp = [T](float& From, float To) { From = FMath::Lerp(From, To, T); };
    const auto Turn = [T](float& From, float To) { From += T * FMath::FindDeltaAngleRadians(From, To); };
    Lerp(Out.Flood, B.Flood);
    BlendPairs(Out.Bodies, B.Bodies, [&](FVigilBody& P, const FVigilBody& Q)
    {
        if (P.Kind != Q.Kind || P.SpawnTick != Q.SpawnTick || P.EchoOf != Q.EchoOf || P.Build.WeaponSet != Q.Build.WeaponSet) return;
        Lerp(P.X, Q.X); Lerp(P.Y, Q.Y); Lerp(P.Z, Q.Z);
        Turn(P.Yaw, Q.Yaw); Lerp(P.Vx, Q.Vx); Lerp(P.Vz, Q.Vz);
        if (P.Action == Q.Action) Lerp(P.Charge, Q.Charge);
        if (P.DownUntil && Q.DownUntil) Lerp(P.ReviveProgress, Q.ReviveProgress);
    });
    BlendPairs(Out.Shots, B.Shots, [&](FVigilShot& P, const FVigilShot& Q)
    {
        if (P.Kind != Q.Kind || P.By != Q.By) return;
        Lerp(P.X, Q.X); Lerp(P.Y, Q.Y); Lerp(P.Z, Q.Z);
        Lerp(P.Vx, Q.Vx); Lerp(P.Vy, Q.Vy); Lerp(P.Vz, Q.Vz);
    });
    BlendPairs(Out.Fields, B.Fields, [&](FVigilField& P, const FVigilField& Q)
    {
        if (P.Kind != Q.Kind || P.By != Q.By) return;
        Lerp(P.X, Q.X); Lerp(P.Z, Q.Z); Lerp(P.R, Q.R);
        Lerp(P.Tx, Q.Tx); Lerp(P.Tz, Q.Tz);
    });
    BlendPairs(Out.Warnings, B.Warnings, [&](FVigilWarning& P, const FVigilWarning& Q)
    {
        if (P.Tick != Q.Tick || P.By != Q.By || P.Shape != Q.Shape || P.Move != Q.Move) return;
        Lerp(P.X, Q.X); Lerp(P.Z, Q.Z); Turn(P.Yaw, Q.Yaw);
        Lerp(P.Length, Q.Length); Lerp(P.Width, Q.Width); Lerp(P.Radius, Q.Radius); Lerp(P.Angle, Q.Angle);
    });
}

bool SelfTest(FString& Error)
{
    Error.Reset();
    const auto Fail = [&Error](const TCHAR* Why) { Error = Why; return false; };
    const auto Near = [](float A, float B) { return FMath::Abs(A - B) < .0006f; };
    TArray<uint8> Bytes, Other;
    FVigilFrame F, Read;
    if (!Encode(F, Bytes) || Bytes[3] || !Decode(Bytes, Read) || Read.Phase != TEXT("hub"))
        return Fail(TEXT("Wire: empty snapshot"));
    F.Events.AddDefaulted_GetRef().Type = TEXT("wire_test_action_23");
    F.Events[0].Move = F.Events[0].Type;
    if (!Encode(F, Bytes) || !Decode(Bytes, Read) || Read.Events.Num() != 1 ||
        Read.Events[0].Type != F.Events[0].Type || Read.Events[0].Move != F.Events[0].Move)
        return Fail(TEXT("Wire: packet-local symbol definition and reuse"));
    F.Events.Reset();

    {
        FVigilFrame Old, Resumed;
        Old.Phase=TEXT("wave"); Old.Online=Old.Original=Old.Boss=true;
        Old.Watch=9; Old.NightId=TEXT("original");
        auto& Archer=Old.Bodies.AddDefaulted_GetRef();
        Archer.Id=1; Archer.Kind=TEXT("toxotes"); Archer.Hp=Archer.MaxHp=99;
        if (!Encode(Old,Bytes) || !Decode(Bytes,Resumed) || !Resumed.Original || Resumed.Watch!=9 ||
            Resumed.Bodies.Num()!=1 || !Resumed.Bodies[0].Build.WeaponSet.IsNone())
            return Fail(TEXT("Wire: original night, third Warden"));
        Archer.Build.WeaponSet=TEXT("crossbow");
        if (Encode(Old,Bytes)) return Fail(TEXT("Wire: refitted original hero"));
        Archer.Build.WeaponSet=NAME_None; Archer.Kind=TEXT("melodos");
        if (Encode(Old,Bytes)) return Fail(TEXT("Wire: expanded guest in original night"));
        Archer.Kind=TEXT("martim"); Old.Keeper=true;
        if (Encode(Old,Bytes)) return Fail(TEXT("Wire: contradictory route"));
        Old.Keeper=false; Old.Watch=10;
        if (Encode(Old,Bytes)) return Fail(TEXT("Wire: original Watch X"));
    }

    // A name changes hands without taking a new field ID. Never blend its
    // floor path into a player's shoulder or free the reserved lamps early.
    {
        FVigilFrame Source, Walking, Held, TestView;
        Source.Online=Source.Keeper=Source.Boss=true;
        Source.Phase=TEXT("wave"); Source.Tick=6060; Source.Watch=12;
        Source.NightId=TEXT("keeper");
        Source.Lamps=4095 ^ (1<<10) ^ (1<<11);
        auto& Guardian=Source.Bodies.AddDefaulted_GetRef();
        Guardian.Id=9; Guardian.Kind=TEXT("keeper"); Guardian.Hp=Guardian.MaxHp=1700;
        Guardian.Phase=2; Guardian.Phases=2; Guardian.Action=TEXT("keeper_draw");
        Guardian.Variant=0x8fcb;
        auto& Motive=Source.Fields.AddDefaulted_GetRef();
        Motive.Id=42; Motive.Kind=TEXT("lost_name"); Motive.By=9;
        Motive.X=-8; Motive.Z=-9; Motive.R=VigilKeeper::Pickup;
        Motive.Warn=5920; Motive.Start=5968; Motive.End=5995; Motive.Until=6175;
        if (!Encode(Source,Bytes) || !Decode(Bytes,Walking) || !Walking.Keeper ||
            Walking.Bodies.Num()!=1 || Walking.Bodies[0].Variant!=0x8fcb ||
            VigilKeeper::LockedLamps(Walking)!=0xc00 || !VigilKeeper::NameField(Walking))
            return Fail(TEXT("Wire: reflected Keeper snuff and loose name"));
        Source.Tick+=2;
        Motive.Kind=TEXT("carried_name"); Motive.By=3; Motive.X=-10; Motive.Z=-12;
        Motive.Start=Source.Tick; Motive.Until=Source.Tick+VigilKeeper::Carry; Motive.R=VigilKeeper::Home;
        if (!Encode(Source,Bytes) || !Decode(Bytes,Held) || Held.Fields.Num()!=1 ||
            Held.Fields[0].Kind!=TEXT("carried_name") || Held.Fields[0].Id!=42 ||
            Held.Fields[0].By!=3 || Held.Fields[0].Until!=Motive.Until)
            return Fail(TEXT("Wire: carried name and deadline"));
        Interpolate(Walking,Held,.5f,TestView);
        if (TestView.Fields.Num()!=1 || TestView.Fields[0].By!=9 ||
            TestView.Fields[0].Kind!=TEXT("lost_name") || !Near(TestView.Fields[0].X,-8))
            return Fail(TEXT("Wire: premature name transfer"));
        Interpolate(Walking,Held,1.f,TestView);
        if (TestView.Fields.Num()!=1 || TestView.Fields[0].By!=3 || !Near(TestView.Fields[0].X,-10))
            return Fail(TEXT("Wire: name transfer at catch"));
    }

    // A stale tank flag must not change an unblessed kit or a new owner.
    // The same signature can be held by a hero and a copy in the same wave.
    {
        FVigilFrame Source, Accepted;
        Source.Tick=6027;
        Source.Phase=TEXT("wave");
        Source.Oaths={TEXT("all_at_once"),TEXT("narrow_choice"),TEXT("honour_guard")};
        for (const FName Owner : {FName(TEXT("alchemist")),FName(TEXT("kandelaptes")),
            FName(TEXT("varangian")),FName(TEXT("spatharios"))})
        {
            for (bool Copy : {false,true})
            {
                const int32 Id=Source.Bodies.Num()+1;
                auto& Carrier=Source.Bodies.AddDefaulted_GetRef();
                Carrier.Id=Id; Carrier.Kind=Copy ? FName(TEXT("echo")) : Owner;
                if (Copy) Carrier.EchoOf=Owner;
                Carrier.Boons={TEXT("hot_wine"),TEXT("assay"),TEXT("passing_bell"),TEXT("backwash"),TEXT("thin_glass")};
                Carrier.Combat.bBrine=true;
                if (Owner==TEXT("alchemist")) Carrier.Boons.Add(TEXT("two_tanks"));
                if (Owner==TEXT("kandelaptes"))
                {
                    Carrier.Boons.Add(TEXT("spare_oil"));
                    Carrier.Combat.OilCharges=Copy ? 0 : 1;
                    Carrier.Combat.OilRecharge=Source.Tick+191;
                }
                if (Owner==TEXT("varangian"))
                {
                    Carrier.Boons.Add(TEXT("paid_back"));
                    Carrier.Combat.PaidUntil=Source.Tick+143;
                }
                if (Owner==TEXT("spatharios"))
                {
                    Carrier.Boons.Add(TEXT("borrowed_blow"));
                    Carrier.Combat.BorrowedUntil=Source.Tick-1;
                }
            }
        }
        FVigilShot& Spray=Source.Shots.AddDefaulted_GetRef();
        Spray.Id=30; Spray.By=2; Spray.Kind=TEXT("brine_jet");
        if (!Encode(Source,Bytes) || !Decode(Bytes,Accepted) || Accepted.Bodies.Num()!=8 ||
            Accepted.Shots.Num()!=1 || Accepted.Shots[0].Kind!=Spray.Kind || Accepted.Oaths!=Source.Oaths)
            return Fail(TEXT("Wire: signature and oath envelope"));
        for (int32 I=0; I<8; ++I)
        {
            const auto& A=Source.Bodies[I].Combat;
            const auto& B=Accepted.Bodies[I].Combat;
            if (B.bBrine!=(I<2) || B.OilCharges!=A.OilCharges || B.OilRecharge!=A.OilRecharge ||
                B.PaidUntil!=A.PaidUntil || B.BorrowedUntil!=A.BorrowedUntil)
                return Fail(TEXT("Wire: signature body or Echo"));
        }
        Source.Bodies[0].Boons.Reset();
        Source.Bodies[1].Combat.bBrine=false;
        Source.Bodies[2].Combat.OilCharges=2;
        Source.Bodies[2].Combat.OilRecharge=0;
        if (!Encode(Source,Bytes) || !Decode(Bytes,Accepted) || Accepted.Bodies.Num()!=8 ||
            Accepted.Bodies[0].Combat.bBrine || Accepted.Bodies[1].Combat.bBrine ||
            Accepted.Bodies[2].Combat.OilCharges!=2 || Accepted.Bodies[2].Combat.OilRecharge)
            return Fail(TEXT("Wire: tank reset and full oil"));
        Source.Bodies[2].Combat.OilCharges=3;
        if (Encode(Source,Bytes)) return Fail(TEXT("Wire: impossible charge count accepted"));
    }

    // Two lost datagrams, one repeated datagram, more than one hit in
    // a single tick, and a transition forced before the next fixed step.
    {
        FVigilFrame Last, Packet;
        Packet.NightId=Last.NightId=TEXT("history");
        TArray<FVigilEvent> Delivered;
        for (int32 Tick=1; Tick<=12; ++Tick)
        {
            Packet.Tick=Tick;
            for (int32 N=0; N<(Tick==5 ? 2 : 1); ++N)
            {
                auto& Strike=Packet.Events.AddDefaulted_GetRef();
                Strike.Tick=Tick; Strike.Id=++Packet.EventSequence;
                Strike.Target=8; Strike.Type=TEXT("hit");
            }
            if (!(Tick%2))
            {
                if (Tick!=4 && Tick!=6)
                {
                    if (!Encode(Packet,Bytes) || !Decode(Bytes,Read) || QueueEvents(Read,&Last,Delivered))
                        return Fail(TEXT("Wire: lost events in short datagram gap"));
                    Last=MoveTemp(Read);
                    if (QueueEvents(Last,&Last,Delivered)) return Fail(TEXT("Wire: repeated snapshot"));
                }
                TrimHistory(Packet.Events,Tick);
            }
        }
        FVigilEvent& Vote=Packet.Events.AddDefaulted_GetRef();
        Vote.Id=++Packet.EventSequence; Vote.Tick=Packet.Tick; Vote.Type=TEXT("oath");
        QueueEvents(Packet,&Last,Delivered);
        if (Delivered.Num()!=14) return Fail(TEXT("Wire: duplicate or missing contact"));
        for (int32 I=0; I<Delivered.Num(); ++I)
            if (Delivered[I].Id!=I+1) return Fail(TEXT("Wire: out-of-order contact"));
        Last=Packet; Packet.EventSequence+=4; Packet.Events.SetNum(1);
        if (QueueEvents(Packet,&Last,Delivered)!=3 || Delivered.Num()!=15)
            return Fail(TEXT("Wire: bounded history must report an unrecoverable gap"));
    }
    // A 400 ms seat outage and a burst of six lost UDP snapshots. Ensure
    // a connected peer sees no duplicate cue when the return frame arrives.
    for (const bool Room : {false,true})
    {
        FVigilFrame Before, Packet, Current;
        Before.NightId=Packet.NightId=Current.NightId=TEXT("continuity");
        const int32 Gap=Room ? 24 : 14;
        const int32 Limit=Room ? 192 : 96;
        TArray<FVigilEvent> Recovered, Uninterrupted;
        for (int32 T=1; T<=Gap; ++T)
        {
            Packet.Tick=T;
            auto& E=Packet.Events.AddDefaulted_GetRef();
            E.Type=TEXT("hit"); E.Tick=T; E.Id=++Packet.EventSequence;
            if (T==Gap-2) Current=Packet;
            if (!(T%2) && (Room || T<Gap)) TrimHistory(Packet.Events,T,Room);
        }
        if (!Encode(Packet,Bytes) || !Decode(Bytes,Read) ||
            QueueEvents(Read,&Before,Recovered) || Recovered.Num()!=Gap ||
            QueueEvents(Read,&Current,Uninterrupted) || Uninterrupted.Num()!=2 ||
            QueueEvents(Read,&Read,Uninterrupted) || Uninterrupted.Num()!=2)
            return Fail(TEXT("Wire: discontinuity on reconnect or duplicate live cue"));
        for (int32 I=0; I<Recovered.Num(); ++I)
            if (Recovered[I].Id!=I+1) return Fail(TEXT("Wire: reconnect cue order"));
        Packet.Events.Reset();
        for (int32 N=0; N<Limit+5; ++N)
        {
            auto& E=Packet.Events.AddDefaulted_GetRef();
            E.Id=N+1; E.Tick=Gap;
        }
        TrimHistory(Packet.Events,Gap,Room);
        if (Packet.Events.Num()!=Limit || Packet.Events[0].Id!=6)
            return Fail(TEXT("Wire: burst history limit"));
        TrimHistory(Packet.Events,Gap+(Room ? 60 : 12),Room);
        if (!Packet.Events.IsEmpty()) return Fail(TEXT("Wire: stale reconnect cues"));
    }
    F.Tick = 131074; F.LocalId = 1; F.Host = 2; F.LockId = 8;
    F.EventSequence=501; F.Bellfounder=true; F.Sounding=true; F.Hour=true; F.Keeper=true;
    F.NightId = TEXT("689D0728B64C4A3DBDDA68EFA5E67619");
    F.Online = true; F.State = TEXT("drowned"); F.Difficulty = TEXT("eclipse"); F.Phase = TEXT("wave");
    F.Watch = 5; F.Wave = 2; F.WaveStart = F.Tick - 3456; F.NextWave = F.Tick + 144;
    F.Lamps = 3137; F.Flood = .123f; F.EnemiesLeft = 23;
    F.Oaths = {TEXT("heavy_hands"), TEXT("keep_vigil"), TEXT("keep_vigil"), TEXT("short_wick"), TEXT("lamp_tithe"),
        TEXT("stone_nerves"), TEXT("quickening"), TEXT("twin_hounds"), TEXT("long_draw"), TEXT("shallow_cup")};
    F.OathOffers = {TEXT("two_captains"), TEXT("second_breath")};
    F.RewardNow = 1.375f; F.RewardNext = 1.525f;
    F.Address = TEXT("192.168.0.1:7777"); F.Notice = TEXT("A friend joined.");
    const FName Kinds[] = {TEXT("drowned_oarsman"), TEXT("gilt_hound"), TEXT("cinder_archer"), TEXT("bronze_sentinel")};
    for (int32 I = 0; I < 22; ++I)
    {
        FVigilBody& Actor = F.Bodies.AddDefaulted_GetRef();
        Actor.Id = I + 1;
        Actor.Kind = I < 4 ? Heroes()[I].Hero : Kinds[I % 4];
        Actor.Name = I < 4 ? Looks()[0].Options[I] : Actor.Kind.ToString();
        Actor.SpawnTick = F.Tick - 120 - I;
        Actor.X = -14.25f + I * 1.297f; Actor.Z = (I % 7) * 4.1f - 12.3f;
        Actor.Yaw = 2.04f - I * .151f; Actor.Vx = I * .13f; Actor.Vz = 2.81f - I * .37f;
        Actor.Act(F.Tick - I * 3, I % 3 ? TEXT("locomotion") : TEXT("overhead"), 45, 7, 42);
        if (I < 4)
        {
            Actor.Build.Look.Add(TEXT("face"), Actor.Name);
            Actor.Build.Look.Add(TEXT("hair"), TEXT("Iron grey"));
            Actor.Build.Look.Add(TEXT("dye"), TEXT("Madder"));
            Actor.Gear = 4095 - I; Actor.Tier = 1 + (Actor.Gear & 3);
            Actor.Drops = {TEXT("feet1"), TEXT("head2"), TEXT("feet1")};
            Actor.Boons = {TEXT("kindling"), TEXT("last_leaf"), TEXT("undertow"), TEXT("river_step"),
                TEXT("cool_blood"), TEXT("cut_glass"), TEXT("starfall"), TEXT("clear_pane")};
            Actor.Purse = TEXT("feet1"); Actor.Ready = true;
            Actor.LastSeq = 130000 + I;
        }
    }
    // Four simultaneous quiet dials use all sixteen variant bits.
    F.Bodies[20].Kind=TEXT("horologist");
    F.Bodies[20].Variant=0xffff;
    F.Bodies[20].Act(F.Tick-78,TEXT("hour_noon"),168,1,81);
    FVigilBody& Local = F.Bodies[0];
    Local.Name = TEXT("Martim \u00c1nes"); Local.Yaw = UE_PI - .2f; Local.Hp = .001f;
    Local.Conditions = 4095; Local.FrozenUntil = F.Tick + 6; Local.ActionTick = F.Tick + 3;
    Local.Active = 420; Local.Windup = 300; Local.Cooldowns[2] = F.Tick + 607;
    Local.Stamina = 37.875f; Local.Shield = 12.5f; Local.Charge = .7263f; Local.ReviveProgress = .875f;
    Local.Offers = {TEXT("lit_edge"), TEXT("toll"), TEXT("deep_voice")}; Local.Picked = TEXT("toll");
    Local.Vote = TEXT("ring"); Local.Killer = TEXT("chain_warden"); Local.Experience = 1109;
    Local.Banked = 953; Local.RungOut = true; Local.RungWatch=4; Local.SecondWind = false;
    Local.Combat.Buffered = 77; Local.Input.Seq = 45;
    Local.Combat.Haste = F.Tick + 13; Local.Combat.Soaked = F.Tick + 52; Local.Combat.Pinned = F.Tick + 28;
    Local.Combat.Regen = F.Tick + 2; Local.Combat.AuraSlow = .28f;
    Local.Build.WeaponSet=TEXT("mattock");
    Local.Build.Talents = {TEXT("steady_voice"),TEXT("wide"),TEXT("frugal_guard")};
    F.Bodies.Last().Build.Talents = {TEXT("quick_pump"),TEXT("sun_fountain")};
    Local.Input.Buttons = VigilButton::Guard | VigilButton::Light;
    F.Bodies.Last().Kind = TEXT("echo"); F.Bodies.Last().EchoOf = TEXT("toxotes");
    F.Bodies.Last().Build.WeaponSet = TEXT("crossbow");
    F.Bodies.Last().Variant = 7; F.Bodies.Last().Phase = 2; F.Bodies.Last().Phases = 3;
    F.Bodies.Last().Trait = TEXT("twinned");
    FVigilShot& P = F.Shots.AddDefaulted_GetRef();
    P.Id = 400; P.By = 2; P.Kind = TEXT("glass_arrow"); P.X = 45.555f; P.Y = 2.75f; P.Z = -17.6f;
    P.Vx = -62.f; P.Vy = .45f; P.Power = .39f; P.Friendly = true;
    FVigilField& Z = F.Fields.AddDefaulted_GetRef();
    Z.Id = 401; Z.By = 3; Z.Kind = TEXT("oil"); Z.R = 3.125f; Z.Tx = 11;
    Z.Warn = F.Tick - 7; Z.Start = F.Tick - 5; Z.End = F.Tick + 120; Z.Lit = F.Tick - 2; Z.Until = F.Tick + 240;
    FVigilWarning& W = F.Warnings.AddDefaulted_GetRef();
    W.Id = 402; W.By = 22; W.Shape = TEXT("arc"); W.Move = TEXT("keel_splitter");
    W.Angle = 360; W.Length = 5.46f; W.Width = 1.2f; W.Radius = 2.4f; W.Yaw = Local.Yaw;
    W.Tick = F.Tick - 31; W.AimLockTick = F.Tick + 2; W.Lands = F.Tick + 22; W.Red = true;
    FVigilEvent& E = F.Events.AddDefaulted_GetRef();
    E.Type = TEXT("hit"); E.Kind = P.Kind; E.Move = W.Move; E.Weight = TEXT("heavy"); E.Material = TEXT("bronze");
    E.Element = TEXT("fire"); E.Tick = F.Tick - 1; E.By = 2; E.Target = 22; E.Projectile = P.Id; E.Id = Z.Id;
    E.X = 2.12f; E.Y = 1.4f; E.Z = -4.5f; E.Yaw = .49f; E.Tx = 1; E.Tz = -2; E.Dx = -.5f; E.Dz = .75f;
    E.Damage = 13.125f; E.Amount = 47; E.Radius = 1.55f; E.Power = .9f; E.Splash = 2.1f;
    E.Watch = 5; E.Wave = 2; E.Phase = 2; E.Crit = E.Killed = E.On = E.Broken = E.Boss = true;

    if (!Encode(F, Bytes) || !Bytes[3] || Bytes.Num() > 1500 || !Decode(Bytes, Read))
        return Fail(TEXT("Wire: compressed 22-body snapshot or size budget"));
    const FVigilBody* Hero = Read.Local();
    if (!Hero || Read.Bodies.Num() != 22 || Read.Shots.Num() != 1 || Read.Fields.Num() != 1 ||
        Read.Warnings.Num() != 1 || Read.Events.Num() != 1 || Read.Tick != F.Tick || Read.NightId != F.NightId ||
        Read.Host != 2 || Read.EventSequence!=F.EventSequence || !Read.Bellfounder || !Read.Sounding || !Read.Hour || !Read.Keeper || Read.Lamps != F.Lamps || Read.Oaths != F.Oaths || Read.OathOffers != F.OathOffers ||
        Read.NextWave != F.NextWave || Read.Address != F.Address || Read.Notice != F.Notice || Read.RewardNext != F.RewardNext)
        return Fail(TEXT("Wire: room, watch, votes or entity counts"));
    if (Read.Bodies[20].Kind!=TEXT("horologist") || Read.Bodies[20].Variant!=0xffff ||
        Read.Bodies[20].Action!=TEXT("hour_noon"))
        return Fail(TEXT("Wire: four concurrent horologist latches"));
    if (Hero->Boons!=Local.Boons || Hero->Name != Local.Name || Hero->Hp != Local.Hp || !Near(Hero->Yaw, Local.Yaw) || !Near(Hero->Charge, Local.Charge) ||
        Hero->Conditions != 4095 || Hero->FrozenUntil != Local.FrozenUntil || Hero->ActionTick != Local.ActionTick ||
        Hero->Active != 420 || Hero->Windup != 300 || Hero->Cooldowns[2] != Local.Cooldowns[2] || Hero->LastSeq != Local.LastSeq ||
        Hero->Gear != 4095 || Hero->Tier != 4 || Hero->Build.Look.FindRef(TEXT("hair")) != TEXT("Iron grey") ||
        Hero->Build.Talents.Num()!=2 || !Hero->Build.Talents.Contains(TEXT("steady_voice")) || !Hero->Build.Talents.Contains(TEXT("wide")) ||
        Read.Bodies.Last().Build.Talents!=F.Bodies.Last().Build.Talents ||
        Hero->Combat.Haste!=Local.Combat.Haste || Hero->Combat.Regen!=Local.Combat.Regen ||
        Hero->Combat.Soaked!=Local.Combat.Soaked || Hero->Combat.Pinned!=Local.Combat.Pinned || !Near(Hero->Combat.AuraSlow,Local.Combat.AuraSlow) ||
        Hero->Combat.Buffered || Hero->Input.Seq || Hero->Input.Buttons != VigilButton::Guard ||
        Read.Bodies.Last().EchoOf != TEXT("toxotes") || Read.Bodies.Last().Variant != 7 ||
        Hero->Build.WeaponSet!=TEXT("mattock") || Read.Bodies.Last().Build.WeaponSet!=TEXT("crossbow"))
        return Fail(TEXT("Wire: hero presentation, action clocks or authority state"));
    if (Hero->Drops != Local.Drops || Hero->Offers != Local.Offers || Hero->Boons != Local.Boons || Hero->Picked != Local.Picked ||
        Hero->Vote != Local.Vote || Hero->Purse != Local.Purse || Hero->Killer != Local.Killer || Hero->Experience != Local.Experience ||
        Hero->Banked != Local.Banked || !Hero->RungOut || Hero->RungWatch!=4 || Hero->RungDawn || !Hero->Ready || Hero->SecondWind)
        return Fail(TEXT("Wire: per-fighter inventory, vote or result"));
    if (!Near(Read.Shots[0].X, P.X) || !Near(Read.Shots[0].Vy, P.Vy) || Read.Shots[0].By != 2 || !Read.Shots[0].Friendly ||
        Read.Fields[0].Lit != Z.Lit || Read.Fields[0].Until != Z.Until || Read.Warnings[0].AimLockTick != W.AimLockTick ||
        !Read.Warnings[0].Red || Read.Warnings[0].Angle != 360 || Read.Events[0].Damage != E.Damage ||
        Read.Events[0].Move != W.Move || !Read.Events[0].Crit || !Read.Events[0].Killed || Read.Events[0].Projectile != P.Id ||
        !Encode(Read, Other) || Other != Bytes)
        return Fail(TEXT("Wire: shot, field, telegraph, event or stable re-encoding"));

    // A short packet or a flipped bit must leave the accepted frame intact.
    Other = Bytes;
    while (!Other.IsEmpty())
    {
        Other.SetNum(Other.Num() - 1, EAllowShrinking::No);
        if (Decode(Other, Read)) return Fail(TEXT("Wire: accepted a truncated snapshot"));
    }
    Other = Bytes;
    Other[Other.Num() / 2] ^= 0x40;
    if (Decode(Other, Read) || Read.Tick != F.Tick || Read.Bodies.Num() != 22)
        return Fail(TEXT("Wire: corrupt snapshot changed accepted state"));
    const TArray<uint8> BadCount = {0x80, 0x80, 0x80, 0x80, 0x10};
    if (!Wrap(Snapshot, BadCount, Other) || Decode(Other, Read))
        return Fail(TEXT("Wire: overflowing varint"));

    FVigilFrame Next = F, Shown;
    Next.Tick += 2;
    Next.Phase = TEXT("over"); Next.Result = TEXT("dawn");
    Next.Bodies.Swap(0, 1);
    Next.Bodies.Last().Id = 99;
    Next.Bodies[1].X += 2; Next.Bodies[1].Yaw = -UE_PI + .2f; Next.Bodies[1].Vx = 2;
    Next.Shots[0].Y += 2; Next.Shots[0].Vy += 4;
    Next.Warnings[0].Yaw = -UE_PI + .2f;
    Next.Fields[0].Tx += 2;
    Interpolate(F, Next, .375f, Shown);
    if (Shown.Tick != F.Tick || !Near(Shown.PoseFraction,.75f) || !Shown.Events.IsEmpty())
        return Fail(TEXT("Wire: fractional pose without early events"));
    Interpolate(F, Next, .5f, Shown);
    if (!Shown.Local() || !Near(Shown.Local()->X, Local.X + 1) || !Near(Shown.Local()->Yaw, UE_PI) ||
        !Near(Shown.Local()->Vx, 1) || Shown.Tick != F.Tick + 1 || Shown.Phase != F.Phase || !Shown.Events.IsEmpty() ||
        Shown.Find(99) || !Shown.Find(22) || !Near(Shown.Shots[0].Y, P.Y + 1) || !Near(Shown.Shots[0].Vy, P.Vy + 2) ||
        !Near(Shown.Warnings[0].Yaw, UE_PI) || !Near(Shown.Fields[0].Tx, Z.Tx + 1))
        return Fail(TEXT("Wire: delayed interpolation, id matching or yaw seam"));
    Interpolate(F, Next, 2.f, Next);
    if (!Next.Find(99) || Next.Find(22) || !Next.Events.IsEmpty() || Next.Result != TEXT("dawn"))
        return Fail(TEXT("Wire: clamped interpolation endpoint or alias"));
    Interpolate(Next, F, 1.f, Shown);
    if (Shown.Tick != Next.Tick || Shown.Result != Next.Result) return Fail(TEXT("Wire: stale sample rewound playback"));
    Next.Events.AddDefaulted_GetRef().Result = Next.Result;
    if (!Encode(Next, Bytes) || !Decode(Bytes, Read) || Read.Result != Next.Result || Read.Events.Num() != 1 ||
        Read.Events[0].Result != Next.Result || !Read.Local() || Read.Local()->Banked != Local.Banked)
        return Fail(TEXT("Wire: final receipt"));

    FVigilBuild Build, Got;
    FString Name;
    for (int32 I = 0; I < Heroes().Num(); ++I)
    {
        const FHeroRule& Rule = Heroes()[I];
        Build = FVigilBuild();
        Build.Hero = Rule.Hero;
        Build.Look.Add(TEXT("face"), Looks()[0].Options[I]);
        for (int32 Path = 0; Path < 2; ++Path)
            for (FName Tile : Rule.Paths[Path]) Build.Talents.Add(Tile);
        if (!Vigil::Hero(Build.Hero) || !PackBuild(Build, Local.Name, Other) || !ReadBuild(Other, Got, Name) ||
            Got.Hero != Build.Hero || Got.Talents != Build.Talents || Name != Local.Name ||
            Got.Look.FindRef(TEXT("face")) != Looks()[0].Options[I] || Decode(Other, Read) || ReadBuild(Bytes, Got, Name))
            return Fail(TEXT("Wire: fighter, paths, name or packet type"));
        for (const TCHAR* Variant : {TEXT("mattock"),TEXT("crossbow"),TEXT("codex"),TEXT("invalid_kit")})
        {
            Build.WeaponSet=Variant;
            const bool Supported=(Build.Hero==TEXT("martim") && Build.WeaponSet==TEXT("mattock")) ||
                (Build.Hero==TEXT("toxotes") && Build.WeaponSet==TEXT("crossbow")) ||
                (Build.Hero==TEXT("kandelaptes") && Build.WeaponSet==TEXT("codex"));
            if (PackBuild(Build,Local.Name,Other)!=Supported) return Fail(TEXT("Wire: weapon class mismatch"));
            if (Supported && (!ReadBuild(Other,Got,Name) || Got.Hero!=Build.Hero || Got.WeaponSet!=Build.WeaponSet ||
                Got.Talents!=Build.Talents || Got.Gear!=Build.Gear)) return Fail(TEXT("Wire: alternate weapon submission"));
        }
        Build.WeaponSet=NAME_None;
        Build.Talents.Add(Rule.Paths[2][0]);
        if (PackBuild(Build, Local.Name, Other)) return Fail(TEXT("Wire: accepted eleven talents"));
    }

    Build = FVigilBuild();
    Build.Gear = 4095;
    Build.Talents.Add(TEXT("frugal_guard"));
    Build.Damage = Build.Health = Build.SkillDamage = Build.PerfectWindow = 999.f;
    Build.CritChance = 10.f; Build.GuardCost = -10.f;
    if (!PackBuild(Build, Local.Name, Bytes) || !ReadBuild(Bytes, Got, Name) || Got.Tier != 4 || Got.Perks.Num() != 6 ||
        !Near(Got.Damage, 1.24f) || !Near(Got.Stagger, 1.24f) || !Near(Got.Health, 1.24f) || !Near(Got.Stamina, 1.39f) ||
        !Near(Got.SkillDamage, 1.14f) || !Near(Got.FervourGain, 1.39f) || !Near(Got.CritChance, .184f) ||
        !Near(Got.DodgeCost, .69f) || !Near(Got.PerfectWindow, 1.42f) || !Near(Got.Execution, 1.25f) || !Near(Got.GuardCost, .8f))
        return Fail(TEXT("Wire: gear and rank bounds"));
    Build = FVigilBuild();
    if (!PackBuild(Build, TEXT("A"), Bytes) || Bytes.Num() != 27)
        return Fail(TEXT("Wire: default build or layout"));
    // Re-seal malformed payloads to exercise the parser past the checksum.
    const auto RejectChange = [&](int32 Offset, uint8 Value)
    {
        Other = Bytes;
        Other[Prefix + Offset] = Value;
        Other.SetNum(Other.Num() - Checksum, EAllowShrinking::No);
        AppendLE(Other, FCrc::MemCrc32(Other.GetData(), Other.Num()), Checksum);
        return !ReadBuild(Other, Got, Name) && Name == Local.Name && Got.Gear == 4095;
    };
    if (!RejectChange(0, 127) || !RejectChange(0, 16) || !RejectChange(0, 7) || !RejectChange(2, 6) || !RejectChange(5, 99) || !RejectChange(9, 33) ||
        !RejectChange(15, 0) || !RejectChange(15, 2) || !RejectChange(15, 127) ||
        !RejectChange(16, 0xff) || !RejectChange(16, 0) || !RejectChange(16, '\n'))
        return Fail(TEXT("Wire: malformed submission or non-atomic read"));
    if (PackBuild(Build, TEXT("   "), Other) || PackBuild(Build, TEXT("1234567890123456789012345"), Other))
        return Fail(TEXT("Wire: invalid player name"));
    Build.Hero = TEXT("echo");
    if (PackBuild(Build, Local.Name, Other)) return Fail(TEXT("Wire: non-hero build"));
    Build.Hero = TEXT("martim"); Build.Talents = {TEXT("living_gate")};
    if (PackBuild(Build, Local.Name, Other)) return Fail(TEXT("Wire: skipped prerequisites"));
    Build.Talents = {TEXT("farsight")};
    if (PackBuild(Build, Local.Name, Other)) return Fail(TEXT("Wire: cross-class talent"));
    Build.Talents.Reset();
    Build.Look.Add(TEXT("face"), TEXT("Yusuf"));
    if (PackBuild(Build, Local.Name, Other)) return Fail(TEXT("Wire: cross-class appearance"));
    Build.Look.Reset();
    const uint32 Invalid = 0x7fc00000u;
    FMemory::Memcpy(&Build.Damage, &Invalid, sizeof(Invalid));
    if (PackBuild(Build, Local.Name, Other) || !Other.IsEmpty()) return Fail(TEXT("Wire: non-finite modifier"));
    F.Bodies[0].Hp = Build.Damage;
    if (Encode(F, Other) || !Other.IsEmpty()) return Fail(TEXT("Wire: non-finite health"));
    return true;
}
}
