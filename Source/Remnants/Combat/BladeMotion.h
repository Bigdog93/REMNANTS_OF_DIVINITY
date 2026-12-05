#pragma once

#include "CoreMinimal.h"

enum class EBladeMove : uint8
{
    Cleave, GreatSweep, Overhead, Reversal, QuickCut, BackCut, CrossFinish, Lunge, RisingCut, AirCut, Reap, Bellfall
};

// All positions are centimetres relative to the pelvis. Blade rotation follows an authored arc.
struct FBladePose
{
    FVector Grip = FVector(28,29,16);
    FRotator Edge = FRotator(34,10,-12);
    FVector Weight = FVector(-2,0,-9);
    float Twist = 0.f;
    float TwoHand = 0.f;
    static FBladePose Mix(const FBladePose& A,const FBladePose& B,float Weight);
    static FBladePose Blend(const FBladePose& A,const FBladePose& B,float Time);
};

struct FBladePhrase
{
    FBladePose Draw, Contact, Follow;
    float Hold;
    float FollowHold = 0.f;
    static const FBladePhrase& For(EBladeMove Move);
};
