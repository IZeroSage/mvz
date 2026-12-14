#pragma once
#include "CoreMinimal.h"

namespace VigilFX
{
    const FLinearColor Clear(0,0,0,0);

    // One dynamic, additive surface for all the particles, ribbons and glyphs of an effect.
    struct FBrush
    {
        TArray<FVector> P;
        TArray<int32> I;
        TArray<FLinearColor> C;
        FVector Eye, Right, Up;

        explicit FBrush(const FVector& View) : Eye(View)
        {
            Eye.FindBestAxisVectors(Right,Up);
            P.Reserve(1800); C.Reserve(1800); I.Reserve(3000);
        }
        void Quad(FVector A,FVector B,FVector D,FVector E,FLinearColor C0,FLinearColor C1)
        {
            int32 N = P.Num();
            P.Append({A,B,D,E});
            C.Append({C0,C0,C1,C1});
            I.Append({N,N+1,N+2,N,N+2,N+3});
        }
        void Thread(FVector A,FVector B,float W,FLinearColor Start,FLinearColor End)
        {
            FVector Side = FVector::CrossProduct(B-A,Eye).GetSafeNormal()*W;
            Quad(A-Side,A+Side,B+Side*.76,B-Side*.76,Start,End);
        }
        void Glow(FVector At, float R, FLinearColor Color, int32 Sides=10)
        {
            int32 N = P.Num();
            P.Add(At); C.Add(Color);
            for (int32 J=0; J<Sides; ++J)
            {
                float A = J*2*PI/Sides;
                P.Add(At + (Right*FMath::Cos(A)+Up*FMath::Sin(A))*R);
                C.Add(Clear);
                I.Append({N,N+J+1,N+(J+1)%Sides+1});
            }
        }
        void Arc(FVector At, FVector U, FVector V, float R, float Width, FLinearColor Color,
            float Start=0, float Span=2*PI, int32 Count=48)
        {
            auto Dir = [&](float A){ return U*FMath::Cos(A)+V*FMath::Sin(A); };
            for (int J=0; J<Count; ++J)
            {
                FVector A=Dir(Start+Span*J/Count), B=Dir(Start+Span*(J+1)/Count);
                Quad(At+A*(R-Width),At+A*(R+Width),At+B*(R+Width),At+B*(R-Width),Color,Color);
            }
        }
        void Crystal(FVector Foot,FVector Tip,float Radius,FLinearColor Tint)
        {
            FVector U,V;
            (Tip-Foot).GetSafeNormal().FindBestAxisVectors(U,V);
            const FVector Base = Foot + .31*(Tip-Foot);
            for (int J=0;J<5;J++)
            {
                const double A = 2*PI*J/5, B = A + 2*PI/5;
                const FVector L = Base + Radius*(U*FMath::Cos(A)+V*FMath::Sin(A));
                const FVector R = Base + Radius*(U*FMath::Cos(B)+V*FMath::Sin(B));
                const int N = P.Num();
                P.Append({Foot,L,R,Tip});
                C.Append({Clear,Tint*.55f,Tint*.32f,Tint});
                I.Append({N,N+1,N+2,N+1,N+2,N+3});
                Thread(L,Tip,.65,Tint*.35f,Tint);
            }
        }
    };
}
