#pragma once

#include "CoreMinimal.h"

namespace Tennis
{
template<int N,int M>
struct LeastSquares
{
    using Variables=TStaticArray<double,N>;
    using Residuals=TStaticArray<double,M>;

    static double Norm(const Residuals& E)
    {
        double Total=0;
        for (int j=0;j<M;++j) Total+=E[j]*E[j];
        return Total;
    }

    template<class Evaluate,class Clamp>
    static void Solve(Variables& X,Evaluate Errors,Clamp Project,int Iterations,double Damping)
    {
        Residuals E{};
        Errors(X,E);
        double Score=Norm(E);
        for (int k=0;k<Iterations && Score>1.e-5;++k)
        {
            Residuals J[N]{};
            double H[N][N+1]{};
            for (int j=0;j<N;++j)
            {
                Variables B=X;
                B[j]+=.001;
                Errors(B,J[j]);
                for (int m=0;m<M;++m)
                {
                    J[j][m]=(J[j][m]-E[m])*1000;
                    H[j][N]-=J[j][m]*E[m];
                }
            }
            for (int i=0;i<N;++i)
            {
                for (int j=0;j<=i;++j)
                {
                    double Value=0;
                    for (int m=0;m<M;++m) Value+=J[i][m]*J[j][m];
                    H[i][j]=H[j][i]=Value;
                }
                H[i][i]+=Damping;
            }
            double System[N][N+1];
            for (int j=0;j<N;++j)
                for (int i=0;i<=N;++i) System[j][i]=H[j][i];
            double Scale=1;
            bool Fixed[N]{};
            for (int pass=0;pass<=N;++pass)
            {
                for (int i=0;i<N;++i)
                {
                    const double Inverse=1/H[i][i];
                    for (int j=i;j<=N;++j) H[i][j]*=Inverse;
                    for (int row=i+1;row<N;++row)
                    {
                        const double Factor=H[row][i];
                        for (int j=i;j<=N;++j) H[row][j]-=Factor*H[i][j];
                    }
                }
                for (int i=N-1;i>=0;--i)
                    for (int j=i+1;j<N;++j) H[i][N]-=H[i][j]*H[j][N];
                Scale=1;
                for (int i=0;i<N;++i) Scale=FMath::Max(Scale,FMath::Abs(H[i][N]));
                bool Changed=false;
                for (int i=0;i<N;++i)
                {
                    const double Next=X[i]+H[i][N]/Scale;
                    const double Bounded=Project(i,Next);
                    if (Fixed[i] || FMath::Abs(Next-Bounded)<1e-7) continue;
                    Fixed[i]=true;
                    Changed=true;
                    const double Bound=Bounded-X[i];
                    for (int j=0;j<N;++j)
                    {
                        System[j][N]-=System[j][i]*Bound;
                        System[i][j]=System[j][i]=0;
                    }
                    System[i][i]=1;
                    System[i][N]=Bound;
                }
                if (!Changed) break;
                for (int j=0;j<N;++j)
                    for (int i=0;i<=N;++i) H[j][i]=System[j][i];
            }
            double Improvement=0;
            for (int Attempt=0;Attempt<4;++Attempt)
            {
                Variables B=X;
                for (int j=0;j<N;++j) B[j]=Project(j,B[j]+H[j][N]/Scale);
                Residuals Trial{};
                Errors(B,Trial);
                const double Cost=Norm(Trial);
                if (Cost<Score)
                {
                    X=B;
                    E=Trial;
                    Improvement=Score-Cost;
                    Score=Cost;
                    break;
                }
                Scale*=2;
            }
            if (Improvement<1.e-5) break;
        }
        Errors(X,E);
    }
};
}
