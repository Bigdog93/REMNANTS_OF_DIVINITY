#include "Combat/WarriorComboGraph.h"
#include "Animation/AnimSequenceBase.h"
#include "Combat/WarriorComboBuffer.h"
#include "Misc/AutomationTest.h"

bool FWarriorComboWindow::IsWithinClip(float ClipLength) const
{
    return FMath::IsFinite(Open) && FMath::IsFinite(Close) && Open >= 0.f && Open < Close && Close <= ClipLength;
}

const FWarriorComboNode* UWarriorComboGraph::FindTransition(FName From, EWarriorComboInput Input, FName& OutTarget) const
{
    OutTarget = NAME_None;
    if (const FWarriorComboNode* Node = FindNode(From))
    {
        for (const FWarriorComboTransition& Edge : Node->AllowedTransitions)
        {
            if (Edge.Input != Input) continue;
            if (const FWarriorComboNode* Target = FindNode(Edge.Target))
            {
                OutTarget = Edge.Target;
                return Target;
            }
        }
    }
    return nullptr;
}

bool UWarriorComboGraph::CanExitToEvade(FName From, float ClipTime) const
{
    const FWarriorComboNode* Node = FindNode(From);
    return Node && Node->CancelWindow.Contains(ClipTime) && Node->AllowedTransitions.ContainsByPredicate(
        [](const FWarriorComboTransition& Edge) { return Edge.Input == EWarriorComboInput::Evade && Edge.Target.IsNone(); });
}

bool UWarriorComboGraph::ValidateGraph(TArray<FString>& OutErrors) const
{
    const int32 StartErrors = OutErrors.Num();
    const FWarriorComboNode* Entry = FindNode(EntryNode);
    if (EntryNode.IsNone() || !Entry) OutErrors.Add(TEXT("Missing combo entry node."));
    const USkeleton* RequiredSkeleton = Entry && Entry->Animation ? Entry->Animation->GetSkeleton() : nullptr;
    for (const auto& Pair : Nodes)
    {
        const FName Name = Pair.Key;
        const FWarriorComboNode& Node = Pair.Value;
        const auto Error = [&](const TCHAR* Message) { OutErrors.Add(FString::Printf(TEXT("%s: %s"), *Name.ToString(), Message)); };
        if (Name.IsNone()) Error(TEXT("Node requires an identifier."));
        if (!Node.Animation || !Node.Animation->GetSkeleton()) Error(TEXT("Expected an animation with a skeleton."));
        else
        {
            if (RequiredSkeleton && Node.Animation->GetSkeleton() != RequiredSkeleton) Error(TEXT("Animation skeleton differs from entry skeleton."));
            const float Length = Node.Animation->GetPlayLength();
            if (!Node.HitWindow.IsWithinClip(Length)) Error(TEXT("Missing or invalid hit window."));
            for (const FWarriorComboTransition& Edge : Node.AllowedTransitions)
            {
                const bool bBasic = Edge.Input == EWarriorComboInput::Basic;
                const auto& Window = bBasic ? Node.ComboInputWindow : Node.CancelWindow;
                if (!Window.IsWithinClip(Length)) Error(bBasic ? TEXT("Invalid combo input window.") : TEXT("Invalid cancel window."));
            }
        }
        if (!FMath::IsFinite(Node.AttackSpeed) || Node.AttackSpeed <= 0.f || !FMath::IsFinite(Node.DamageMultiplier) || Node.DamageMultiplier < 0.f ||
            !FMath::IsFinite(Node.StaggerPower) || Node.StaggerPower < 0.f || !FMath::IsFinite(Node.RecoveryDuration) || Node.RecoveryDuration < 0.f)
        {
            Error(TEXT("Invalid speed, damage, stagger or recovery value."));
        }
        TSet<EWarriorComboInput> Inputs;
        for (const FWarriorComboTransition& Edge : Node.AllowedTransitions)
        {
            const bool bEvadeExit = Edge.Input == EWarriorComboInput::Evade && Edge.Target.IsNone();
            if (!bEvadeExit && (Edge.Target.IsNone() || !FindNode(Edge.Target))) Error(TEXT("Transition targets a missing node."));
            if (Inputs.Contains(Edge.Input)) Error(TEXT("Multiple transitions for the same input are ambiguous."));
            Inputs.Add(Edge.Input);
        }
    }
    return OutErrors.Num() == StartErrors;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWarriorComboBufferTest, "Remnants.Combat.WarriorCombo.InputBuffer",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWarriorComboBufferTest::RunTest(const FString& Parameters)
{
    auto* Graph = NewObject<UWarriorComboGraph>();
    const FName Start(TEXT("Start")), Light(TEXT("Light")), Heavy(TEXT("Heavy"));
    Graph->Nodes.Add(Light);
    Graph->Nodes.Add(Heavy);
    auto& Node = Graph->Nodes.Add(Start);
    Node.ComboInputWindow.Open = .4f;
    Node.ComboInputWindow.Close = .5f;
    Node.CancelWindow.Open = .6f;
    Node.CancelWindow.Close = .8f;
    Node.AllowedTransitions = {{EWarriorComboInput::Basic, Light}, {EWarriorComboInput::Heavy, Heavy}};
    FWarriorComboBuffer Buffer;
    TestTrue(TEXT("Early input queues"), Buffer.Queue(*Graph, Start, EWarriorComboInput::Basic, .2f));
    TestTrue(TEXT("Input waits before window"), Buffer.Consume(*Graph, Start, .2f, .3f).IsNone());
    TestEqual(TEXT("Short window crossed in a single frame still consumes once"), Buffer.Consume(*Graph, Start, .3f, .55f), Light);
    TestTrue(TEXT("Consumed input is cleared"), Buffer.Consume(*Graph, Start, .3f, .55f).IsNone());
    TestFalse(TEXT("End of input window is exclusive"), Buffer.Queue(*Graph, Start, EWarriorComboInput::Basic, .5f));
    TestFalse(TEXT("No edge means no buffered cancel"), Buffer.Queue(*Graph, Start, EWarriorComboInput::Evade, .3f));
    TestTrue(TEXT("Heavy uses separate cancel window"), Buffer.Queue(*Graph, Start, EWarriorComboInput::Heavy, .55f));
    TestTrue(TEXT("Heavy waits before cancel window"), Buffer.Consume(*Graph, Start, .55f, .59f).IsNone());
    TestEqual(TEXT("Heavy resolves its designated edge"), Buffer.Consume(*Graph, Start, .59f, .65f), Heavy);
    TestTrue(TEXT("A new input queues"), Buffer.Queue(*Graph, Start, EWarriorComboInput::Basic, .2f));
    TestTrue(TEXT("Changing nodes drops the previous input"), Buffer.Consume(*Graph, Heavy, .3f, .55f).IsNone());
    TestTrue(TEXT("That input cannot leak back to the previous node"), Buffer.Consume(*Graph, Start, .3f, .55f).IsNone());
    Node.AllowedTransitions.Add({EWarriorComboInput::Evade, NAME_None});
    TestFalse(TEXT("Evade rejected before cancel window"), Graph->CanExitToEvade(Start,.599f));
    TestTrue(TEXT("Evade accepted at opening boundary"), Graph->CanExitToEvade(Start,.6f));
    TestTrue(TEXT("Evade accepted just before closing boundary"), Graph->CanExitToEvade(Start,.799f));
    TestFalse(TEXT("Evade rejected at closing boundary"), Graph->CanExitToEvade(Start,.8f));
    return true;
}
#endif
