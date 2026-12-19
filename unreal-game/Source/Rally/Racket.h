#pragma once

#include "CoreMinimal.h"

class APawn;
class UStaticMeshComponent;

namespace Racket
{
// Puts a racket on the right hand's weapon bone of any pawn that has one, and returns null otherwise.
// The returned component's frame has the grip at its origin, +X up the shaft to the head and +Z out of the string face.
UStaticMeshComponent* Hold(APawn& Player);
}
