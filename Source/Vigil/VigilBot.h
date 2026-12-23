#pragma once

#include "VigilTypes.h"

namespace VigilBot
{
    // One command per fixed tick. Purely observational, with no per-match globals.
    // The caller remains responsible for menu choices and the player's camera.
    FVigilInput Command(const FVigilFrame& Frame, int32 Id);
}
