#include "VigilArena.h"
#include "VigilTypes.h"
#include <cmath>

namespace
{
    struct FColumn { float X,Z,R; };
    struct FPier { float X,Z; };
    static constexpr FColumn Columns[]={
        {-14.6f,-6.6f,.62f},{14.6f,-6.6f,.62f},{-14.6f,-2.2f,.62f},{14.6f,-2.2f,.62f},
        {-14.6f, 2.2f,.62f},{14.6f, 2.2f,.62f},{-14.6f, 6.6f,.62f},{14.6f, 6.6f,.62f},
        {-10.6f,17.4f,.55f},{10.6f,17.4f,.55f},{-10.6f,-17.4f,.55f},{10.6f,-17.4f,.55f}
    };
    static constexpr FPier Piers[]={{-15.2f,11.5f},{15.2f,11.5f},{-15.2f,-11.5f},{15.2f,-11.5f}};

    bool Push(float& X,float& Z,float CX,float CZ,float R)
    {
        const float DX=X-CX, DZ=Z-CZ, D2=DX*DX+DZ*DZ;
        if (D2>=R*R) return false;
        if (D2<1.e-9f) { X=CX+(CX>0 ? -R:R); Z=CZ; }
        else { const float Scale=R*FMath::InvSqrt(D2); X=CX+DX*Scale; Z=CZ+DZ*Scale; }
        return true;
    }
    bool Crosses(float X,float Z,float DX,float DZ,float CX,float CZ,float R)
    {
        const float T=FMath::Clamp(((CX-X)*DX+(CZ-Z)*DZ)/FMath::Max(DX*DX+DZ*DZ,1.e-8f),0.f,1.f);
        return FMath::Square(X+T*DX-CX)+FMath::Square(Z+T*DZ-CZ)<R*R;
    }
    bool Slab(float Offset,float Delta,float Half,float& NearT,float& FarT)
    {
        if (FMath::Abs(Delta)<1.e-8f) return FMath::Abs(Offset)<=Half;
        float A=(-Half-Offset)/Delta,B=(Half-Offset)/Delta;
        if (A>B) Swap(A,B);
        NearT=FMath::Max(NearT,A); FarT=FMath::Min(FarT,B);
        return NearT<=FarT;
    }
}

float VigilArena::Clearance(float X,float Z)
{
    const float DZ=FMath::Max(0.f,FMath::Abs(Z)-6.f);
    return 16.f-FMath::Sqrt(X*X+DZ*DZ);
}

bool VigilArena::SlidePier(float& X,float& Z,float Radius,float Dx,float Dz)
{
    // Mirror the four outer corners. In this strip the only two possible
    // contacts are the curved wall and the adjacent pier at (15.2, 11.5).
    if (FMath::Abs(X+Dx)<13.f-Radius || FMath::Abs(Z+Dz)<14.1f-Radius) return false;
    const double WantX=double(X)+Dx, WantZ=double(Z)+Dz;
    double A=std::abs(WantX), B=std::abs(WantZ);
    // All original actor radii are authored in whole centimetres.
    const double R=std::round(double(Radius)*100.)/100., Edge=16.-R;
    bool Pier=false;
    const auto Distance=[&](){return std::hypot(A,B-6.);};
    const auto Resolve=[&]()
    {
        // The old Body.place delegates to two passes of resolveCircle,
        // always wall first. Keep the intermediate coordinates in double.
        for (int32 Pass=0;Pass<2;++Pass)
        {
            const double D=Distance();
            if (D>Edge) { A=A/D*Edge; B=6.+(B-6.)/D*Edge; }
            const double PX=A<13. ? 13. : A, PZ=B>14.1 ? 14.1 : B;
            const double U=A-PX, V=B-PZ, D2=U*U+V*V;
            if (D2>=R*R) continue;
            Pier=true;
            if (D2>1.e-8)
            {
                const double L=std::sqrt(D2);
                A=PX+U/L*R; B=PZ+V/L*R;
            }
            else A=13.-R;
        }
    };
    Resolve();
    if (!Pier || Distance()<=Edge+1.e-7) return false;
    // The first game tries 10 cm inward and 5 cm toward midfield,
    // projecting again after every attempt. A failed search stays put.
    for (int32 I=0;I<12 && Distance()>Edge+1.e-7;++I)
    {
        A-=.1; B-=.05;
        Resolve();
    }
    if (Distance()<=Edge+1.e-7)
    {
        X=float(WantX<0 ? -A : A);
        Z=float(WantZ<0 ? -B : B);
    }
    return true;
}

bool VigilArena::Place(float& X,float& Z,float R)
{
    bool Hit=false;
    for (int32 Pass=0;Pass!=3;++Pass)
    {
        bool Changed=false;
        const float CZ=FMath::Clamp(Z,-6.f,6.f);
        const float D=FMath::Square(X)+FMath::Square(Z-CZ);
        const float Edge=16.f-R;
        if (D>Edge*Edge)
        {
            const float S=Edge*FMath::InvSqrt(D);
            X*=S; Z=CZ+(Z-CZ)*S; Changed=true;
        }
        for (auto C:Columns) Changed|=Push(X,Z,C.X,C.Z,R+C.R);
        for (auto P:Piers)
        {
            const float PX=FMath::Clamp(X,P.X-2.2f,P.X+2.2f);
            const float PZ=FMath::Clamp(Z,P.Z-2.6f,P.Z+2.6f);
            if (PX==X && PZ==Z)
            {
                X=P.X-FMath::Sign(P.X)*(2.2f+R); Changed=true;
            }
            else Changed|=Push(X,Z,PX,PZ,R);
        }
        if (!Changed) break;
        Hit=true;
    }
    // At the arcade an expanded column touches the capsule wall. Repeated
    // normal projections can cycle forever on the column's outward normal.
    // Keep the closest feasible point on either side of that contact.
    if (Hit && Clearance(X,Z)<R-.00001f)
    {
        const float Edge=16.f-R;
        float Best=BIG_NUMBER,BestX=0,BestZ=0;
        auto Try=[&](float PX,float PZ)
        {
            const float D=FMath::Square(PX-X)+FMath::Square(PZ-Z);
            if (D>=Best || Clearance(PX,PZ)<R-.00001f) return;
            for (auto C:Columns)
                if (FMath::Square(PX-C.X)+FMath::Square(PZ-C.Z)<FMath::Square(R+C.R)-.00001f) return;
            for (auto P:Piers)
                if (FMath::Square(FMath::Max(0.f,FMath::Abs(P.X-PX)-2.2f))+
                    FMath::Square(FMath::Max(0.f,FMath::Abs(P.Z-PZ)-2.6f))<R*R-.00001f) return;
            Best=D; BestX=PX; BestZ=PZ;
        };
        for (auto C:Columns)
        {
            if (FMath::Abs(C.X-X)>C.R+R+.1f || FMath::Abs(C.Z-Z)>C.R+R+.1f) continue;
            const float RR=R+C.R+.0001f;
            const float Offset2=RR*RR-FMath::Square(FMath::Abs(C.X)-Edge);
            if (Offset2>=0)
            {
                const float H=FMath::Sqrt(Offset2);
                Try(FMath::Sign(C.X)*Edge,C.Z+H); Try(FMath::Sign(C.X)*Edge,C.Z-H);
            }
            // Intersect the circular endcap with the expanded column.
            const float CZ=FMath::Sign(C.Z)*6.f,DZ=C.Z-CZ,L=FMath::Sqrt(C.X*C.X+DZ*DZ);
            const float A=(Edge*Edge-RR*RR+L*L)/(2*L);
            if (FMath::Abs(A)<=Edge)
            {
                const float H=FMath::Sqrt(Edge*Edge-A*A);
                Try((C.X*A-DZ*H)/L,CZ+(DZ*A+C.X*H)/L);
                Try((C.X*A+DZ*H)/L,CZ+(DZ*A-C.X*H)/L);
            }
            Try(C.X-FMath::Sign(C.X)*RR,C.Z);
        }
        if (Best==BIG_NUMBER)
        {
            // Interior-facing pier shoulder, or an exceptionally large boss.
            for (int32 I=0;I<=64 && Best==BIG_NUMBER;++I)
                Try(X*(1.f-I/64.f),Z*(1.f-I/64.f));
        }
        X=BestX; Z=BestZ;
    }
    return Hit;
}

bool VigilArena::Place(const FVigilFrame& F,float& X,float& Z,float R)
{
    bool Hit=Place(X,Z,R);
    for (const auto& V:F.Fields)
        if (V.Kind==TEXT("column") && F.Tick<V.Until && Push(X,Z,V.X,V.Z,R+V.R))
        { Hit=true; Place(X,Z,R); }
    return Hit;
}

bool VigilArena::Blocked(float AX,float AZ,float BX,float BZ)
{
    const float DX=BX-AX,DZ=BZ-AZ;
    for (auto C:Columns) if (Crosses(AX,AZ,DX,DZ,C.X,C.Z,C.R)) return true;
    for (auto P:Piers)
    {
        float A=0,B=1;
        if (Slab(AX-P.X,DX,2.2f,A,B) && Slab(AZ-P.Z,DZ,2.6f,A,B)) return true;
    }
    return false;
}

bool VigilArena::Blocked(const FVigilFrame& F,float AX,float AZ,float BX,float BZ)
{
    if (Blocked(AX,AZ,BX,BZ)) return true;
    for (const auto& V:F.Fields)
        if (V.Kind==TEXT("column") && F.Tick<V.Until && Crosses(AX,AZ,BX-AX,BZ-AZ,V.X,V.Z,V.R)) return true;
    return false;
}
