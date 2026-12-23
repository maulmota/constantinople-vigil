#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"

// UE's TryGet helpers intentionally coerce strings/numbers/bools. Profile data
// has a stricter contract, especially for item ownership and money.
namespace VigilProfileJson
{
    using FObject = TSharedPtr<FJsonObject>;
    using FValue = TSharedPtr<FJsonValue>;
    using FArray = TArray<FValue>;
    inline constexpr int64 MaxBytes = 16 * 1024 * 1024;

    template<class T>
    bool Read(const FString& Path, T& Out)
    {
        const int64 Bytes = IFileManager::Get().FileSize(*Path);
        FString Raw;
        return Bytes > 0 && Bytes <= MaxBytes && FFileHelper::LoadFileToString(Raw, *Path)
            && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Raw), Out);
    }

    inline FObject Object(const FValue& Value)
    {
        return Value && Value->Type == EJson::Object ? Value->AsObject() : nullptr;
    }

    inline const FArray* Array(const FObject& Obj, const TCHAR* Key)
    {
        const FArray* Result = nullptr;
        return Obj && Obj->TryGetArrayField(Key, Result) ? Result : nullptr;
    }

    inline bool String(const FValue& Value, FString& Out)
    {
        return Value && Value->Type == EJson::String && Value->TryGetString(Out);
    }

    inline bool String(const FObject& Obj, const TCHAR* Key, FString& Out)
    {
        return Obj && String(Obj->TryGetField(Key), Out);
    }

    inline bool Name(const FValue& Value, FName& Out)
    {
        FString Text;
        if (!String(Value, Text) || Text.IsEmpty() || Text.Len() > 96) return false;
        Out = FName(*Text);
        return !Out.IsNone();
    }

    inline bool Name(const FObject& Obj, const TCHAR* Key, FName& Out)
    {
        return Obj && Name(Obj->TryGetField(Key), Out);
    }

    inline bool Whole(const FValue& Value, int32& Out)
    {
        if (!Value || Value->Type != EJson::Number) return false;
        const double N = Value->AsNumber();
        if (!FMath::IsFinite(N) || N < 0 || N > MAX_int32 || N != static_cast<int32>(N)) return false;
        Out = static_cast<int32>(N);
        return true;
    }

    inline bool Whole(const FObject& Obj, const TCHAR* Key, int32& Out)
    {
        return Obj && Whole(Obj->TryGetField(Key), Out);
    }
}
