#include "Undead/GraveTree.h"
#include "Game/AshGame.h"
#include "Game/AshMage.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Bool.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Float.h"
#include "BehaviorTree/Composites/BTComposite_Selector.h"
#if WITH_EDITOR
#include "BehaviorTreeGraph.h"
#include "BehaviorTreeGraphNode_Decorator.h"
#include "BehaviorTreeGraphNode_Root.h"
#include "EdGraph/EdGraphSchema.h"
#include "Kismet2/BlueprintEditorUtils.h"
#endif

void AGraveMind::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    UBehaviorTree* Tree = LoadObject<UBehaviorTree>(nullptr, TEXT("/Game/MVZ/AI/BT_GraveWalker.BT_GraveWalker"));
    if (!Tree || !RunBehaviorTree(Tree))
    {
        UE_LOG(LogTemp, Error, TEXT("MVZ couldn't start BT_GraveWalker"));
    }
}

UBTService_WatchMage::UBTService_WatchMage()
{
    NodeName = TEXT("Observe mage and resolve status");
    Interval = .075f;
    RandomDeviation = .01f;
    bCallTickOnSearchStart = true;
}

void UBTService_WatchMage::TickNode(UBehaviorTreeComponent& Owner, uint8* Memory, float DeltaSeconds)
{
    Super::TickNode(Owner, Memory, DeltaSeconds);
    AAshGame* Game = AshGame(&Owner);
    AGraveWalker* Zombie = Owner.GetAIOwner() ? Cast<AGraveWalker>(Owner.GetAIOwner()->GetPawn()) : nullptr;
    UBlackboardComponent* Board = Owner.GetBlackboardComponent();
    if (!Zombie || !Game || !Board || !Game->Rules) return;
    AAshMage* Target = Game->Mage;
    const bool bActive = Game->IsLive() && Target && Target->IsAlive() && !Zombie->IsDead();
    const float Range = Target ? FVector::Dist2D(Target->GetActorLocation(), Zombie->GetActorLocation()) : MAX_flt;
    if (bActive && Range <= Game->Rules->DetectionRadius) Zombie->bEngaged = true;
    const bool bHunting = bActive && Zombie->bEngaged;
    const bool bReachable = bHunting && Range < 135 && Zombie->HasSight(Target);
    Board->SetValueAsFloat(TEXT("Distance"), Range);
    Board->SetValueAsObject(TEXT("Prey"), bHunting ? Target : nullptr);
    Board->SetValueAsBool(TEXT("Locked"), !bActive || Zombie->IsLocked());
    Board->SetValueAsBool(TEXT("InReach"), bReachable);
    Board->SetValueAsBool(TEXT("Alert"), bHunting && !Zombie->bRoared && !Zombie->bChilled &&
        !Zombie->bEnraged && Range < Game->Rules->RoarRadius);
    Board->SetValueAsBool(TEXT("Frenzy"), bHunting && Zombie->bEnraged && !Zombie->bChilled);
    Board->SetValueAsBool(TEXT("Hunting"), bHunting);
}

bool UBTDecorator_GraveSense::CalculateRawConditionValue(UBehaviorTreeComponent& Owner, uint8* Memory) const
{
    const UBlackboardComponent* Board = Owner.GetBlackboardComponent();
    return Board && Board->GetValueAsBool(Key);
}

FString UBTDecorator_GraveSense::GetStaticDescription() const
{
    return Key.ToString() + TEXT(" is true");
}

UBTTask_GraveAction::UBTTask_GraveAction()
{
    bTickIntervals = true;
    bNotifyTick = true;
}

void UBTTask_GraveAction::SetAction(EGraveAction Value, const TCHAR* Label)
{
    Action = Value;
    NodeName = Label;
}

EBTNodeResult::Type UBTTask_GraveAction::ExecuteTask(UBehaviorTreeComponent& Owner, uint8* Memory)
{
    if (AAIController* AI = Owner.GetAIOwner())
    {
        if (AGraveWalker* Zombie = Cast<AGraveWalker>(AI->GetPawn()))
        {
            auto* Mage = Cast<AAshMage>(Owner.GetBlackboardComponent()->GetValueAsObject(TEXT("Prey")));
            Zombie->Decide(Action, Mage);
        }
    }
    // A real latent task, with no mutable state on nodes shared between enemies.
    SetNextTickTime(Memory, .085f);
    return EBTNodeResult::InProgress;
}

void UBTTask_GraveAction::TickTask(UBehaviorTreeComponent& Owner, uint8* Memory, float DeltaSeconds)
{
    FinishLatentTask(Owner, EBTNodeResult::Succeeded);
}

bool UGraveTreeTools::BuildTree(UBehaviorTree* Tree, UBlackboardData* Keys)
{
#if WITH_EDITOR
    if (!Tree || !Keys || Tree->BTGraph) return false;
    Tree->BlackboardAsset = Keys;
    Keys->UpdatePersistentKey<UBlackboardKeyType_Object>(TEXT("Prey"))->BaseClass = AAshMage::StaticClass();
    Keys->UpdatePersistentKey<UBlackboardKeyType_Float>(TEXT("Distance"));
    UBTComposite_Selector* Priorities = NewObject<UBTComposite_Selector>(Tree);
    Tree->RootNode = Priorities;
    Priorities->Services.Add(NewObject<UBTService_WatchMage>(Tree));
    TMap<UObject*, UBTDecorator_GraveSense*> Guards;
    auto Branch = [&](const TCHAR* Key, EGraveAction Response, const TCHAR* Label)
    {
        FBTCompositeChild& Child = Priorities->Children.AddDefaulted_GetRef();
        auto* Task = NewObject<UBTTask_GraveAction>(Tree);
        Task->SetAction(Response, Label);
        Child.ChildTask = Task;
        if (Key)
        {
            Keys->UpdatePersistentKey<UBlackboardKeyType_Bool>(Key);
            auto* Check = NewObject<UBTDecorator_GraveSense>(Tree);
            Check->Key = Key;
            Check->NodeName = Key;
            Guards.Add(Task,Check);
        }
    };
    Branch(TEXT("Locked"), EGraveAction::Locked, TEXT("Wait for recovery"));
    Branch(TEXT("InReach"), EGraveAction::Strike, TEXT("Turn and strike"));
    Branch(TEXT("Alert"), EGraveAction::Howl, TEXT("Roar before sprint"));
    Branch(TEXT("Frenzy"), EGraveAction::Sprint, TEXT("Rush the mage"));
    Branch(TEXT("Hunting"), EGraveAction::Stalk, TEXT("Walk around obstacles"));
    Branch(nullptr, EGraveAction::Idle, TEXT("Lurk"));

    auto* Graph = CastChecked<UBehaviorTreeGraph>(FBlueprintEditorUtils::CreateNewGraph(Tree, TEXT("Behavior Tree"),
        UBehaviorTreeGraph::StaticClass(), GetDefault<UBehaviorTreeGraph>()->Schema));
    Tree->BTGraph = Graph;
    Graph->LockUpdates();
    Graph->GetSchema()->CreateDefaultNodesForGraph(*Graph);
    Graph->OnCreated();
    for (UEdGraphNode* Node : Graph->Nodes)
    {
        if (auto* Root = Cast<UBehaviorTreeGraphNode_Root>(Node))
        {
            Root->BlackboardAsset = Keys;
            Root->UpdateBlackboard();
        }
        auto* AI = CastChecked<UAIGraphNode>(Node);
        if (UBTDecorator_GraveSense* Check = Guards.FindRef(AI->NodeInstance))
        {
            auto* Guard = NewObject<UBehaviorTreeGraphNode_Decorator>(Graph);
            Guard->NodeInstance = Check;
            Guard->UpdateNodeClassData();
            AI->AddSubNode(Guard,Graph);
        }
        AI->UpdateNodeClassData();
        if (Node->NodePosY <= 75) Node->NodePosX += 1000;
        else Node->NodePosY = 430;
        if (Node->NodePosY == 75) Node->NodePosY = 155;
    }
    Graph->UnlockUpdates();
    Graph->Initialize();
    Keys->MarkPackageDirty();
    Tree->MarkPackageDirty();
    return Tree->RootNode && Tree->RootNode->Children.Num() == 6;
#else
    return false;
#endif
}
