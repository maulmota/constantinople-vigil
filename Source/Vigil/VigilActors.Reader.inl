// Shared reader for offline mesh packets and the smaller runtime motion payload.
// No native structs are serialized. Every field is checked before reading.
namespace VigilActorArt
{
    class FReader
    {
    public:
        explicit FReader(const TArray<uint8>& Source) : Bytes(Source) {}

        const TArray<uint8>& Bytes;
        int32 Pos = 0;
        bool Valid = true;

        int32 Remaining() const { return Bytes.Num() - Pos; }
        const uint8* Take(int32 Size)
        {
            if (!Valid || Size < 0 || Size > Remaining())
            {
                Valid = false;
                return nullptr;
            }
            const uint8* Result = Bytes.GetData() + Pos;
            Pos += Size;
            return Result;
        }
        int32 Int()
        {
            int32 I = 0;
            if (const uint8* P = Take(4)) FMemory::Memcpy(&I, P, 4);
            return I;
        }
        int32 Count(int32 Limit)
        {
            const int32 N = Int();
            if (N < 0 || N > Limit)
            {
                Valid = false;
                return 0;
            }
            return N;
        }
        FString String()
        {
            const int32 N = Count(2048);
            if (N == 0) return {};
            const uint8* P = Take(N);
            if (!P) return {};
            const FUTF8ToTCHAR Text(reinterpret_cast<const ANSICHAR*>(P), N);
            return FString(Text.Length(), Text.Get());
        }
        FName Name() { return FName(*String()); }
        float Float()
        {
            float V = 0;
            if (const uint8* P = Take(4)) FMemory::Memcpy(&V, P, 4);
            if (!FMath::IsFinite(V))
            {
                Valid = false;
                return 0;
            }
            return V;
        }
        FVector2f V2()
        {
            FVector2f V;
            V.X = Float(); V.Y = Float();
            return V;
        }
        FVector3f V3()
        {
            FVector3f V;
            V.X = Float(); V.Y = Float(); V.Z = Float();
            return V;
        }
        FVector4f V4()
        {
            FVector4f V;
            V.X = Float(); V.Y = Float(); V.Z = Float(); V.W = Float();
            return V;
        }
        FQuat Quat()
        {
            const auto V = V4();
            FQuat Q(V.X, V.Y, V.Z, V.W);
            if (Q.SizeSquared() < 0.01) Valid = false;
            Q.Normalize();
            return Q;
        }
        FTransform Transform()
        {
            const FVector T(V3());
            const FQuat Q = Quat();
            const FVector S(V3());
            return FTransform(Q,T,S);
        }
    };
}
