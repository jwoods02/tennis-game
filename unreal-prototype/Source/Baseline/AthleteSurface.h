#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

namespace Tennis
{
struct Ring { double T, Depth, Width, Offset = 0; };
struct Surface
{
    using V=FVector;
    inline static const V Up{0,0,1}, Right{0,1,0};
    TArray<V> Vertices, Normals;
    TArray<int32> Indices;
    TArray<FColor> Colors;
    TArray<FVector4f> Coordinates;
    TArray<FVector3f> Bases;
    bool BuildTopology=true;
    bool Record=false;

    void BeginFrame(bool FirstFrame,bool Capture=false)
    {
        Record=Capture;
        Bases.Reset();
        Vertices.Reset();
        Normals.Reset();
        BuildTopology=FirstFrame;
        if (FirstFrame)
        {
            Colors.Reset();
            Indices.Reset();
            Coordinates.Reset();
        }
    }

    void Loft(V A,V B,V Facing,uint32 RGB,std::initializer_list<Ring> Profile,int N=16,double Wrinkle=0)
    {
        const V Axis = (B-A).GetSafeNormal();
        V Across = (Axis^Facing).GetSafeNormal();
        if (Across.IsNearlyZero()) Across = (Axis^Right).GetSafeNormal();
        const V Forward = Across^Axis;
        if (Record)
            Bases.Append({FVector3f(A),FVector3f(Forward),FVector3f(Across),FVector3f(B-A)});
        const FColor Swatch((RGB>>16)&255,(RGB>>8)&255,RGB&255,184);
        const FColor Color = FLinearColor::FromSRGBColor(Swatch).ToFColor(false);
        const Ring* First = Profile.begin();
        for (auto It=First; It!=Profile.end(); ++It)
        {
            const Ring& R = *It;
            const Ring& Prev = It==First ? R : *(It-1);
            const Ring& Next = It+1==Profile.end() ? R : *(It+1);
            const V Center = FMath::Lerp(A,B,R.T)+R.Offset*Forward;
            const int Base = Vertices.Num();
            for (int i=0;i<N;++i)
            {
                const double Angle = 2*PI*i/N, C = FMath::Cos(Angle), S = FMath::Sin(Angle);
                const double Ripple = Wrinkle ? Wrinkle*FMath::Sin(7*Angle+3*R.T)*FMath::Sin(13*R.T+S) : 0;
                const V Radial = Forward*(C*R.Depth)+Across*(S*R.Width);
                Vertices.Add(Center+Radial*(1+Ripple));
                const V Around = Across*(C*R.Width)-Forward*(S*R.Depth);
                const V Along = (B-A)*(Next.T-Prev.T)+Forward*((Next.Depth-Prev.Depth)*C+Next.Offset-Prev.Offset)
                    +Across*((Next.Width-Prev.Width)*S);
                Normals.Add((Around^Along).GetSafeNormal());
                if (!BuildTopology) continue;
                if (Record)
                    Coordinates.Emplace(R.Offset+C*R.Depth*(1+Ripple),S*R.Width*(1+Ripple),R.T,Bases.Num()/4-1);
                Colors.Add(Color);
                if (It==First) continue;
                const int I=Base+i, J=Base+(i+1)%N;
                Indices.Append({I-N,I,J-N,J-N,I,J});
            }
        }
    }

    void WriteFrame(FArchive& Stream,V Hip,V Ball)
    {
        if (BuildTopology)
        {
            int32 Count=Coordinates.Num(), Triangles=Indices.Num(), Parts=Bases.Num()/4;
            Stream << Count << Triangles << Parts;
            Stream.Serialize(Coordinates.GetData(),Count*sizeof(FVector4f));
            Stream.Serialize(Colors.GetData(),Count*sizeof(FColor));
            Stream.Serialize(Indices.GetData(),Triangles*sizeof(int32));
        }
        Bases.Append({FVector3f(Hip),FVector3f(Ball)});
        Stream.Serialize(Bases.GetData(),Bases.Num()*sizeof(FVector3f));
    }

    void Tube(V A,V B,double R,uint32 Color,int N=8)
    {
        Loft(A,B,Up,Color,{{0,R,R},{1,R,R}},N);
    }

    void Oval(V Center,V Size,V Direction,uint32 Color)
    {
        const double X=Size.X,Y=Size.Y;
        Loft(Center-Up*Size.Z,Center+Up*Size.Z,Direction,Color,
            {{0,.03,.03},{.08,.54*X,.54*Y},{.26,.88*X,.88*Y},{.5,X,Y},
             {.74,.88*X,.88*Y},{.92,.54*X,.54*Y},{1,.03,.03}},12);
    }

    void Apply(UProceduralMeshComponent& Mesh)
    {
        if (!Mesh.GetNumSections())
            Mesh.CreateMeshSection(0,Vertices,Indices,Normals,{},Colors,{},false);
        else
            Mesh.UpdateMeshSection(0,Vertices,Normals,{},Colors,{});
    }
};
}
