#pragma once

namespace Tennis
{
struct Pose;
struct DriveMotion;
struct Practice;
void ApplySlice(Pose& Body,const DriveMotion& Drive,const Practice& Game);
}
