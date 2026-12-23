// The controller owns this local, skippable clock. Never derive a sunrise
// from simulation ticks or a replicated result, which includes early exits.
namespace VigilNavePrivate
{
    constexpr float MorningAzimuth=.072f;
    constexpr float LastSlope=.1945f;

    // Only a live Watch takes the light out of the clerestory. A lens
    // study, the empty reference cameras and practice keep their old light.
    float NightGlass(const FVigilFrame& Frame)
    {
        if (!Frame.Fighting() || !Frame.Practice.IsNone() || Frame.HeroPreview ||
            Frame.Bodies.IsEmpty() || Frame.NightId.IsEmpty() || Frame.Watch<1 || Frame.Watch>12) return 0.f;
        static constexpr float Hours[]={0.f,0.f,0.f,.44f,.51f,.59f,.72f,.81f,.89f,.93f,.97f,1.f};
        const float First=Frame.State==TEXT("drowned") ? .40f : Frame.State==TEXT("burning") ? .70f : 0.f;
        return FMath::Lerp(First,1.f,Hours[Frame.Watch-1]);
    }

    struct FDawn
    {
        float Time, Slope, Light, Gold, Petals;
        bool Snuff;

        static FDawn At(float Seconds,bool LastWatch=true)
        {
            const float T=FMath::IsFinite(Seconds) && Seconds>=0.f ? FMath::Min(5.f,Seconds) : -1.f;
            const auto Rise=[T](float From,float To)
            {
                const float U=FMath::Clamp((T-From)/(To-From),0.f,1.f);
                return U*U*(3.f-2.f*U);
            };
            // The real east window occupies z=560..1150 cm. Seen from
            // (-3.2,9.85,1.43) the final sun is in the middle of pane 15.
            return {T,FMath::Lerp(.057f,LastSlope,Rise(.25f,3.2f)),
                    Rise(.26f,2.48f),Rise(.94f,3.42f),Rise(1.55f,3.5f),T>=0.f && LastWatch};
        }

        static FDawn Scene(const FVigilFrame& Frame,bool InHall,float Seconds)
        {
            const bool Show=!InHall && Frame.Practice.IsNone() && Frame.DawnSeconds>=0.f &&
                Frame.Watch>=9 && Frame.Watch<=12;
            return At(Show ? Seconds : -1.f,Frame.Watch==12);
        }

        float Lamp(float ZMetres) const
        {
            if (!Snuff) return 1.f;
            const float Row=FMath::Clamp((ZMetres+15.f)/30.f,0.f,1.f);
            const float U=FMath::Clamp((Time-2.48f-.47f*Row)/(.54f+.01f*Row),0.f,1.f);
            return 1.f-U*U*(3.f-2.f*U);
        }
    };

    // The original sanctuary has seven facets on a 6.8 m radius and
    // two rows of arched windows. Sample the air in each extrusion at
    // fixed world intervals. The planes share one additive draw and the
    // ordinary depth test, so the shafts stay behind the living crew.
    void EastLight(FProcMeshSection& Section)
    {
        const FVector Travel(1.,MorningAzimuth,-LastSlope);
        for (int32 Bay=-3;Bay<=3;++Bay)
        {
            const double A=double(Bay)*UE_PI/7.;
            const double S=FMath::Sin(A), C=FMath::Cos(A);
            const FVector Across(S,-C,0.);
            for (int32 Row=0;Row<2;++Row)
            {
                // Two-metre midpoint quadrature. End before the weakest
                // sections become large, nearly transparent foreground sheets.
                const int32 Layers=Row ? 11 : 16;
                const FVector Center(-2800.-676.*C,-676.*S,855.+770.*Row);
                for (int32 Layer=0;Layer<Layers;++Layer)
                {
                    const double D=Layer*2.+1.;
                    const double Feather=.052+.013*D;
                    const FVector U=Across*(158.+200.*Feather);
                    const FVector V(0.,0.,590.+200.*Feather);
                    const FVector P=Center+Travel*(100.*D)-(U+V)*.5;
                    Quad(Section,P,U,V,{double(Bay),D},6.+Row);
                }
            }
        }
        // The vertex shader raises the extrusions as the sun approaches
        // the sill. Include both extrema so culling cannot clip a shaft.
        Section.SectionLocalBox+=FVector(-3480,0,2050);
    }
}

