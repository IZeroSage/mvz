#include "Animation/MVZAnimation.h"

#if WITH_EDITOR
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AnimGraphNode_BlendListByInt.h"
#include "AnimGraphNode_LayeredBoneBlend.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_SaveCachedPose.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "AnimGraphNode_Slot.h"
#include "AnimGraphNode_UseCachedPose.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"

namespace MVZAnimation
{
    UAnimSequence* Clip(bool bZombie, FName Name);

    template<class T, class Setup>
    static T* AddNode(UEdGraph& Graph, int32 X, int32 Y, Setup Configure)
    {
        FGraphNodeCreator<T> Creator(Graph);
        T* Node = Creator.CreateNode(false);
        Node->NodePosX = X;
        Node->NodePosY = Y;
        Configure(Node);
        Creator.Finalize();
        return Node;
    }

    static bool Connect(UEdGraphNode* From, UEdGraphNode* To, FName TargetPin, FName Output = TEXT("Pose"))
    {
        UEdGraphPin* A = From->FindPin(Output, EGPD_Output);
        UEdGraphPin* B = To->FindPin(TargetPin, EGPD_Input);
        if (!A || !B)
        {
            UE_LOG(LogTemp, Error, TEXT("MVZ: pin missing %s.%s -> %s.%s"),
                *From->GetName(), *Output.ToString(), *To->GetName(), *TargetPin.ToString());
            return false;
        }
        A->MakeLinkTo(B);
        return true;
    }
}

bool UMVZAnimInstance::BuildLocomotionGraph(UAnimBlueprint* Blueprint, bool bIsZombie)
{
    using namespace MVZAnimation;
    if (!Blueprint || !Blueprint->TargetSkeleton) return false;
    TArray<UAnimGraphNode_Root*> Roots;
    FBlueprintEditorUtils::GetAllNodesOfClass(Blueprint, Roots);
    UAnimGraphNode_Root* Output = nullptr;
    for (UAnimGraphNode_Root* Candidate : Roots)
    {
        if (Candidate->GetGraph()->GetFName() == TEXT("AnimGraph"))
        {
            Output = Candidate;
            break;
        }
    }
    if (!Output) return false;
    UEdGraph& Graph = *Output->GetGraph();
    // Author only a blank graph. Never overwrite manual designer edits.
    if (Graph.Nodes.Num() > 1) return false;
    const TArray<FName> States = bIsZombie
        ? TArray<FName>{TEXT("Idle"), TEXT("Walk"), TEXT("Running")}
        : TArray<FName>{TEXT("Idle"), TEXT("Walking"), TEXT("WalkBack"), TEXT("WalkLeft"), TEXT("WalkRight"),
                        TEXT("Running"), TEXT("RunBack"), TEXT("RunLeft"), TEXT("RunRight")};

    auto Variable = [&](FName Name, int32 X, int32 Y)
    {
        return AddNode<UK2Node_VariableGet>(Graph, X, Y, [Name](UK2Node_VariableGet* Get)
        {
            Get->VariableReference.SetSelfMember(Name);
        });
    };
    auto Slot = [&](FName Name, int32 X, int32 Y)
    {
        Blueprint->TargetSkeleton->RegisterSlotNode(Name);
        return AddNode<UAnimGraphNode_Slot>(Graph, X, Y, [Name](UAnimGraphNode_Slot* Node)
        {
            Node->Node.SlotName = Name;
            Node->Node.bAlwaysUpdateSourcePose = true;
        });
    };

    const int32 Column = bIsZombie ? -780 : -1600;
    const int32 Top = bIsZombie ? -160 : -544;
    auto* Blend = AddNode<UAnimGraphNode_BlendListByInt>(Graph, Column, Top + 96,
        [&States](UAnimGraphNode_BlendListByInt* Node)
        {
            // The constructor and PostPlacedNewNode each add one initial pose.
            for (int32 Index = 2; Index < States.Num(); ++Index) Node->Node.AddPose();
        });
    for (int32 Index = 0; Index < States.Num(); ++Index)
    {
        const int32 Y = Top + Index * 134;
        UAnimSequence* Animation = Clip(bIsZombie, States[Index]);
        if (!Animation || Animation->GetSkeleton() != Blueprint->TargetSkeleton) return false;
        auto* Player = AddNode<UAnimGraphNode_SequencePlayer>(Graph, Column - 530, Y,
            [Animation, Index](UAnimGraphNode_SequencePlayer* Node)
            {
                Node->Node.SetSequence(Animation);
                Node->Node.SetLoopAnimation(true);
                if (Index != 0)
                {
                    Node->Node.SetGroupName(TEXT("Stride"));
                    Node->Node.SetGroupMethod(EAnimSyncMethod::SyncGroup);
                }
            });
        if (Index > 0)
        {
            const int32 RatePin = Player->ShowPinForProperties.IndexOfByPredicate(
                [](const FOptionalPinFromProperty& P){ return P.PropertyName == TEXT("PlayRate"); });
            if (RatePin == INDEX_NONE) return false;
            Player->SetPinVisibility(true, RatePin);
            auto* Rate = Variable(TEXT("GaitRate"), Column - 752, Y + 52);
            if (!Connect(Rate, Player, TEXT("PlayRate"), TEXT("GaitRate"))) return false;
        }
        if (!Connect(Player, Blend, FName(*FString::Printf(TEXT("BlendPose_%d"), Index)))) return false;
    }
    auto* IndexGet = Variable(TEXT("LocomotionPose"), Column - 228, Top - 32);
    if (!Connect(IndexGet, Blend, TEXT("ActiveChildIndex"), TEXT("LocomotionPose"))) return false;

    UEdGraphNode* Body = Blend;
    if (!bIsZombie)
    {
        // Keep contact with the ground while aiming and casting on the upper body.
        auto* Save = AddNode<UAnimGraphNode_SaveCachedPose>(Graph, -1190, -448,
            [](auto* Node){ Node->CacheName = TEXT("Locomotion"); });
        if (!Connect(Blend, Save, TEXT("Pose"))) return false;
        auto Reuse = [Save](UAnimGraphNode_UseCachedPose* Node){ Node->SaveCachedPoseNode = Save; };
        auto* Base = AddNode<UAnimGraphNode_UseCachedPose>(Graph, -1180, 40, Reuse);
        auto* Upper = AddNode<UAnimGraphNode_UseCachedPose>(Graph, -1180, 230, Reuse);
        auto* Spell = Slot(TEXT("Spell"), -903, 230);
        auto* Layer = AddNode<UAnimGraphNode_LayeredBoneBlend>(Graph, -602, 32, [](auto* Node)
        {
            auto& Filter = Node->Node.LayerSetup[0].BranchFilters.AddDefaulted_GetRef();
            Filter.BoneName = TEXT("Spine");
            Filter.BlendDepth = 2;
            Node->Node.bMeshSpaceRotationBlend = true;
        });
        if (!Connect(Upper, Spell, TEXT("Source")) ||
            !Connect(Spell, Layer, TEXT("BlendPoses_0")) ||
            !Connect(Base, Layer, TEXT("BasePose"))) return false;
        Body = Layer;
    }
    auto* Full = Slot(TEXT("DefaultSlot"), -250, 32);
    Output->NodePosX = 64;
    Output->NodePosY = 32;
    if (!Connect(Body, Full, TEXT("Source")) || !Connect(Full, Output, TEXT("Result"))) return false;
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
    FKismetEditorUtilities::CompileBlueprint(Blueprint);
    UE_LOG(LogTemp, Display, TEXT("MVZ: %s built with %d graph nodes. Status %d."),
        *Blueprint->GetName(), Graph.Nodes.Num(), int32(Blueprint->Status));
    return Blueprint->Status != BS_Error;
}
bool UMVZAnimInstance::SetTimingEvents(UAnimSequence* Sequence, FName EventName, const TArray<float>& Fractions)
{
    if (!Sequence || EventName.IsNone() || !Sequence->GetSkeleton()) return false;
    Sequence->Modify();
    Sequence->GetSkeleton()->AddNewAnimationNotify(EventName);
    // Keep any hand-authored tracks and events intact on a subsequent bake.
    Sequence->Notifies.RemoveAll([EventName](const FAnimNotifyEvent& Event)
    {
        return Event.NotifyName == EventName && !Event.Notify && !Event.NotifyStateClass;
    });
    for (float Fraction : Fractions)
    {
        const float Time = Sequence->GetPlayLength() * Fraction;
        FAnimNotifyEvent& Event = Sequence->Notifies.AddDefaulted_GetRef();
        Event.NotifyName = EventName;
        Event.Guid = FGuid::NewGuid();
        Event.TrackIndex = 0;
        Event.Link(Sequence, Time);
        Event.TriggerTimeOffset = GetTriggerTimeOffsetForType(Sequence->CalculateOffsetForNotify(Time));
        // Don't double-trigger footsteps while two players cross-fade.
        Event.TriggerWeightThreshold = EventName == TEXT("MVZFootstep") ? .5f : .01f;
    }
    Sequence->SortNotifies();
    Sequence->RefreshCacheData();
    return true;
}
#endif
