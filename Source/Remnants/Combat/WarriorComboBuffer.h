#pragma once

#include "Combat/WarriorComboGraph.h"

// One pending input per attack. Times use the source clip clock (not wall clock).
class FWarriorComboBuffer
{
public:
    void Clear() { Pending.Reset(); }

    bool Queue(const UWarriorComboGraph& Graph, FName From, EWarriorComboInput Input, float ClipTime)
    {
        const FWarriorComboNode* Node = Graph.FindNode(From);
        if (!Node || !FMath::IsFinite(ClipTime) || ClipTime < 0.f) return false;
        const auto& Window = WindowFor(*Node, Input);
        FName Target;
        if (!Window.IsWithinClip(TNumericLimits<float>::Max()) || ClipTime >= Window.Close || !Graph.FindTransition(From, Input, Target)) return false;
        Pending = FPending{From, Target, Input, ClipTime};
        return true;
    }

    FName Consume(const UWarriorComboGraph& Graph, FName From, float PreviousTime, float CurrentTime)
    {
        if (!Pending.IsSet()) return NAME_None;
        const FWarriorComboNode* Node = Graph.FindNode(From);
        if (!Node || Pending->From != From || !FMath::IsFinite(PreviousTime) || !FMath::IsFinite(CurrentTime) || CurrentTime < PreviousTime)
        {
            Clear();
            return NAME_None;
        }
        const auto& Window = WindowFor(*Node, Pending->Input);
        const float Earliest = FMath::Max3(PreviousTime, Pending->QueuedAt, Window.Open);
        if (Earliest <= CurrentTime && Earliest < Window.Close)
        {
            const FName Target = Pending->Target;
            Clear();
            return Target;
        }
        if (CurrentTime >= Window.Close) Clear();
        return NAME_None;
    }

private:
    struct FPending { FName From; FName Target; EWarriorComboInput Input; float QueuedAt; };
    TOptional<FPending> Pending;

    static const FWarriorComboWindow& WindowFor(const FWarriorComboNode& Node, EWarriorComboInput Input)
    {
        return Input == EWarriorComboInput::Basic ? Node.ComboInputWindow : Node.CancelWindow;
    }
};
