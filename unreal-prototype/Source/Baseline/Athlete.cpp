#include "Athlete.h"
#include "AthleteSurface.h"

namespace Tennis
{
namespace
{
using V=FVector;
constexpr uint32 Strings=0xb1bfc5, Handle=0xe9eaea, Accent=0x32aca9, Frame=0x162233;
}

void DrawRacket(Surface& M,const Pose& P)
{
    const V Grip=P.Hands[1], D=P.Axis, R=P.Racket, W=(P.Face^D).GetSafeNormal();
    using namespace Racquet;
    M.Tube(Grip-D*ButtToPalm,Grip+D*14,1.76,Handle,12);
    M.Tube(Grip+D*14,Grip+D*17,1.36,Frame);
    for (double S : {-1.,1.})
        M.Tube(Grip+D*17,R-D*14.5+W*S*7,BeamRadius,Frame);
    auto Rim = [&](double A){ return R+D*((InnerLong+BeamRadius)*FMath::Cos(A))+W*((InnerShort+BeamRadius)*FMath::Sin(A)); };
    for (int i=0;i<40;++i)
        M.Tube(Rim(PI*i/20),Rim(PI*(i+1)/20),BeamRadius,i%20<4 ? Accent : Frame);
    for (int i=-9;i<=9;++i)
    {
        const double Offset=i*.1, Span=FMath::Sqrt(1-Offset*Offset);
        const V Center=R+D*InnerLong*Offset;
        M.Tube(Center-W*InnerShort*Span,Center+W*InnerShort*Span,.065,Strings,4);
    }
    for (int i=0;i<16;++i)
    {
        const double Offset=(i-7.5)/8.5, Span=FMath::Sqrt(1-Offset*Offset);
        const V Center=R+W*InnerShort*Offset;
        M.Tube(Center-D*InnerLong*Span,Center+D*InnerLong*Span,.065,Strings,4);
    }
}
}
