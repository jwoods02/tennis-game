#pragma once

#include "Practice.h"

class UProceduralMeshComponent;

namespace Tennis
{
struct Pose
{
    FVector Hip, Chest, Head, Hands[2], Knees[2], Elbows[2], Shoulders[2], Ankles[2];
    FVector Racket, Axis, Face;
    double Turn, Hips, Look;
    explicit Pose(const Practice& Game);
};

void DrawPlayer(UProceduralMeshComponent& Mesh, const Practice& Game, const Pose& Body, bool RacketOnly=false);
void MakeBall(UProceduralMeshComponent& Mesh);
}
