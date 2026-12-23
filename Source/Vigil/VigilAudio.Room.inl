#pragma once
#include "VigilAudio.Bank.inl"

namespace VigilSound
{
// Both rooms use the original stereo impulses. The dark return can run at
// 12 kHz while the direct sound stays at 48 kHz. One mono send accumulates
// all the world sources, so adding a body does not add a convolver.
class FRoom
{
    static constexpr int Hop = 128, N = 2*Hop;
    static constexpr int NaveBlocks = 525, HubBlocks = 141;
    struct FSpectrum
    {
        float Re[Hop+1], Im[Hop+1];
    };

    FSpectrum Filter[2][NaveBlocks+HubBlocks]{};
    FSpectrum History[NaveBlocks]{};
    int Partitions[2]{};
    float Cos[Hop]{}, Sin[Hop]{};
    int Reverse[N]{};
    float Input[Hop]{}, Output[2][Hop]{}, Tail[2][Hop]{};
    int Room = 0, Write = 0, Valid = 0, Fill = 0, Sub = 0, Active = 0;
    float Low = 0, Filtered = 0, Left = 0, Right = 0;

    // Radix-two transform. The real spectra store just the useful half.
    void Transform(float* Re, float* Im, bool Inverse) const
    {
        for (int I=0; I<N; ++I)
        {
            const int J = Reverse[I];
            if (J > I)
            {
                std::swap(Re[I], Re[J]);
                std::swap(Im[I], Im[J]);
            }
        }
        for (int Half=1; Half<N; Half*=2)
        {
            const int Step = Hop/Half;
            for (int Start=0; Start<N; Start+=2*Half)
            {
                for (int K=0; K<Half; ++K)
                {
                    const int A=Start+K, B=A+Half;
                    const float C = Cos[K*Step], S = Inverse ? Sin[K*Step] : -Sin[K*Step];
                    const float X = C*Re[B] - S*Im[B], Y = C*Im[B] + S*Re[B];
                    Re[B]=Re[A]-X; Im[B]=Im[A]-Y;
                    Re[A]+=X; Im[A]+=Y;
                }
            }
        }
    }

    void Spectrum(const float* Block, FSpectrum& Out) const
    {
        float Re[N]{}, Im[N]{};
        std::copy_n(Block, Hop, Re);
        Transform(Re, Im, false);
        std::copy_n(Re, Hop+1, Out.Re);
        std::copy_n(Im, Hop+1, Out.Im);
    }

    void Convolve()
    {
        const bool Sound = std::any_of(Input, Input+Hop, [](float V) { return std::abs(V) > 1.e-9f; });
        if (Sound) Active = Partitions[Room]+2;
        if (Active == 0)
        {
            Valid = 0;
            return;
        }
        Spectrum(Input, History[Write]);
        Valid = std::min(Valid+1, Partitions[Room]);
        for (int Channel=0; Channel<2; ++Channel)
        {
            float Re[N]{}, Im[N]{};
            const FSpectrum* Impulse = Filter[Channel] + (Room ? NaveBlocks : 0);
            int T = Write;
            for (int P=0; P<Valid; ++P)
            {
                const FSpectrum& H = Impulse[P];
                const FSpectrum& X = History[T];
                for (int K=0; K<=Hop; ++K)
                {
                    Re[K] += H.Re[K]*X.Re[K] - H.Im[K]*X.Im[K];
                    Im[K] += H.Im[K]*X.Re[K] + H.Re[K]*X.Im[K];
                }
                if (--T < 0) T = NaveBlocks-1;
            }
            for (int K=1; K<Hop; ++K)
            {
                Re[N-K] = Re[K]; Im[N-K] = -Im[K];
            }
            Transform(Re, Im, true);
            for (int I=0; I<Hop; ++I)
            {
                Output[Channel][I] = Re[I]*(1.f/N) + Tail[Channel][I];
                Tail[Channel][I] = Re[Hop+I]*(1.f/N);
            }
        }
        Write = (Write+1) % NaveBlocks;
        if (--Active == 0)
        {
            // The last block is zero padding. Discard transform round-off too.
            for (auto& Side : Output) std::fill_n(Side, Hop, 0.f);
            for (auto& Side : Tail) std::fill_n(Side, Hop, 0.f);
        }
    }

public:
    bool Prepare(const FBank& Bank)
    {
        for (int I=0; I<Hop; ++I)
        {
            Cos[I] = std::cos(TwoPi*I/N);
            Sin[I] = std::sin(TwoPi*I/N);
        }
        for (int I=0; I<N; ++I)
        {
            int Bits = 0;
            for (int J=N/2; J>0; J/=2) Bits = 2*Bits + ((I & (N/(J*2))) != 0);
            Reverse[I] = Bits;
        }
        for (int Space=0; Space<2; ++Space)
        {
            const FTake* Take = Bank.First(Space ? "room_narthex" : "room_nave");
            if (!Take || Take->Row.Bus != EBus::Room || Take->Row.SampleRate != 12000 ||
                Take->Row.Channels != 2 || Take->Row.Length <= 2*Hop) return false;
            // Compensate the block delay out of the silent pre-roll.
            const int Trim = Space ? 91 : Hop;
            const int Length = static_cast<int>(Take->Row.Length);
            Partitions[Space] = (Length - Trim + Hop - 1)/Hop;
            if (Partitions[Space] > (Space ? HubBlocks : NaveBlocks)) return false;
            for (int C=0; C<2; ++C)
            {
                for (int Block=0; Block<Partitions[Space]; ++Block)
                {
                    float X[Hop]{};
                    for (int I=0; I<Hop && Trim+Block*Hop+I < Length; ++I)
                        X[I] = Take->Read(Trim+Block*Hop+I, C)*Take->Row.Gain;
                    Spectrum(X, Filter[C][(Space ? NaveBlocks : 0)+Block]);
                }
            }
        }
        return true;
    }

    void Clear(bool Hub)
    {
        Room = Hub ? 1 : 0;
        Write = Valid = Fill = Sub = Active = 0;
        Low = Filtered = Left = Right = 0;
        for (auto& Side : Output) std::fill_n(Side, Hop, 0.f);
        for (auto& Side : Tail) std::fill_n(Side, Hop, 0.f);
    }

    void Sample(float Send, float& L, float& R)
    {
        Low += .41f*(Send - Low);
        Filtered += .4f*(Low - Filtered);
        const float Blend = (Sub + 1)*.25f;
        L = Left + (Output[0][Fill]-Left)*Blend;
        R = Right + (Output[1][Fill]-Right)*Blend;
        if (++Sub != 4) return;
        Sub=0;
        Left = Output[0][Fill]; Right = Output[1][Fill];
        Input[Fill++] = Filtered;
        if (std::abs(Filtered) < 1.e-13f && std::abs(Low) < 1.e-13f) Filtered = Low = 0;
        if (Fill == Hop)
        {
            Fill = 0;
            Convolve();
        }
    }
};
}
