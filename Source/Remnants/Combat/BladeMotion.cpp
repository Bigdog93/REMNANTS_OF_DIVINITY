#include "Combat/BladeMotion.h"

FBladePose FBladePose::Blend(const FBladePose& A,const FBladePose& B,float Time)
{
    return Mix(A,B,FMath::SmoothStep(0.f,1.f,Time));
}

FBladePose FBladePose::Mix(const FBladePose& A,const FBladePose& B,float U)
{
    return {FMath::Lerp(A.Grip,B.Grip,U), A.Edge+(B.Edge-A.Edge)*U,
        FMath::Lerp(A.Weight,B.Weight,U),FMath::Lerp(A.Twist,B.Twist,U),FMath::Lerp(A.TwoHand,B.TwoHand,U)};
}

const FBladePhrase& FBladePhrase::For(EBladeMove Move)
{
    // Draw, edge crossing the opponent, and follow-through. Each stroke has its own plane.
    static const FBladePhrase Cleave = {
        {{-7,43,55},{56,109,-35},{-12,7,-16},38,.55f},
        {{49,7,33},{4,-5,28},{8,-3,-14},-8,.55f},
        {{30,-22,9},{-27,-83,44},{14,-8,-17},-49,.7f}, .62f};
    static const FBladePhrase GreatSweep = {
        {{8,23,66},{98,43,40},{-12,6,-18},39,1},
        {{46,4,37},{4,-5,52},{10,-3,-15},-13,1},
        {{26,-15,14},{-22,-66,54},{14,-7,-21},-42,1}, .49f,.47f};
    static const FBladePhrase Overhead = {
        {{4,18,83},{132,-8,78},{-17,7,-19},35,1},
        {{49,5,35},{-4,3,78},{13,-4,-19},-13,1},
        {{37,-4,12},{-24,-11,82},{17,-7,-23},-26,1}, .67f,.58f};
    static const FBladePhrase Reversal = {
        {{13,-14,23},{-12,-123,8},{-12,-8,-24},-47,1},
        {{51,1,36},{12,4,5},{12,3,-13},4,.9f},
        {{16,44,63},{60,108,-14},{16,6,-8},53,.7f}, .62f};
    static const FBladePhrase Quick = {
        {{0,48,39},{12,116,-12},{-5,6,-14},30,0},
        {{53,6,37},{1,-4,5},{10,-2,-12},-6,0},
        {{22,-18,32},{-8,-94,16},{11,-7,-15},-47,0}, .28f};
    static const FBladePhrase Back = {
        {{19,-21,28},{-23,-109,22},{-2,-7,-19},-43,0},
        {{49,4,43},{16,5,-4},{8,1,-13},-2,0},
        {{7,49,60},{43,109,-14},{7,7,-8},43,0}, .20f};
    static const FBladePhrase Finish = {
        {{-3,44,72},{57,145,-20},{-10,6,-16},51,0},
        {{50,-2,39},{5,-12,50},{13,-4,-12},-14,0},
        {{20,-24,6},{-39,-117,47},{17,-8,-23},-62,0}, .36f};
    static const FBladePhrase Thrust = {
        {{4,36,19},{5,1,3},{-13,2,-25},35,0},
        {{64,9,30},{3,-3,0},{17,0,-21},-14,0},
        {{59,5,34},{8,-8,5},{21,-2,-17},-22,0}, .49f};
    static const FBladePhrase Rising = {
        {{11,36,-2},{-53,73,-30},{-8,6,-28},31,0},
        {{50,8,37},{18,-6,64},{7,0,-10},-9,0},
        {{18,-8,85},{82,-54,55},{11,-4,4},-43,0}, .40f};
    static const FBladePhrase Air = {
        {{0,38,73},{56,117,-14},{-5,3,-7},38,0},
        {{50,4,32},{-8,-6,42},{7,0,-8},-4,0},
        {{21,-19,2},{-55,-86,62},{9,-5,-14},-44,0}, .32f};
    static const FBladePhrase Reap = {
        {{-14,48,44},{3,145,-5},{-15,8,-21},55,.35f},
        {{54,4,33},{-2,-8,5},{10,-2,-15},-8,.5f},
        {{14,-27,36},{4,-127,15},{15,-8,-20},-68,.5f}, .83f};
    static const FBladePhrase Bell = {
        {{-6,10,89},{48,173,6},{-11,0,-18},15,1},
        {{53,4,37},{-5,0,83},{12,0,-16},-8,1},
        {{37,-2,-5},{-58,-8,88},{21,-2,-30},-19,1}, .88f};
    switch (Move)
    {
    case EBladeMove::GreatSweep: return GreatSweep;
    case EBladeMove::Overhead: return Overhead;
    case EBladeMove::Reversal: return Reversal;
    case EBladeMove::QuickCut: return Quick;
    case EBladeMove::BackCut: return Back;
    case EBladeMove::CrossFinish: return Finish;
    case EBladeMove::Lunge: return Thrust;
    case EBladeMove::RisingCut: return Rising;
    case EBladeMove::AirCut: return Air;
    case EBladeMove::Reap: return Reap;
    case EBladeMove::Bellfall: return Bell;
    default: return Cleave;
    }
}
