#pragma once
#include "CoreMinimal.h"

struct FVigilFrame;

// The same floor bounds, pier footprints and columns serve attacks, movement,
// obstacle steering, camera placement, projectiles and the playtest controller.
namespace VigilArena
{
    inline constexpr float Rivers[4]={15.f,5.f,-5.f,-15.f};
    float Clearance(float X, float Z);
    bool Place(float& X, float& Z, float Radius);
    bool Place(const FVigilFrame& Frame, float& X, float& Z, float Radius);
    // Resolve one first-edition body step where a curved end meets a
    // pier. False leaves both coordinates untouched for normal movement.
    bool SlidePier(float& X,float& Z,float Radius,float Dx,float Dz);
    bool Blocked(float AX,float AZ,float BX,float BZ);
    bool Blocked(const FVigilFrame& Frame,float AX,float AZ,float BX,float BZ);
}
