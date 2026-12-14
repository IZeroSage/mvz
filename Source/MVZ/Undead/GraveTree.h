#pragma once
#include "CoreMinimal.h"
#include "Undead/GraveWalker.h"
#include "AIController.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/BTDecorator.h"
#include "BehaviorTree/BTService.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GraveTree.generated.h"

UCLASS()
class MVZ_API AGraveMind : public AAIController
{
    GENERATED_BODY()
public:
    virtual void OnPossess(APawn* InPawn) override;
};

UCLASS()
class MVZ_API UBTService_WatchMage : public UBTService
{
    GENERATED_BODY()
public:
    UBTService_WatchMage();
    virtual void TickNode(UBehaviorTreeComponent& Owner, uint8* Memory, float DeltaSeconds) override;
};

UCLASS()
class MVZ_API UBTDecorator_GraveSense : public UBTDecorator
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere,Category="Condition") FName Key;
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& Owner, uint8* Memory) const override;
    virtual FString GetStaticDescription() const override;
};

UCLASS()
class MVZ_API UBTTask_GraveAction : public UBTTaskNode
{
    GENERATED_BODY()
public:
    UBTTask_GraveAction();
    UPROPERTY(EditAnywhere,Category="Response") EGraveAction Action;
    void SetAction(EGraveAction Value, const TCHAR* Label);
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& Owner, uint8* Memory) override;
    virtual void TickTask(UBehaviorTreeComponent& Owner, uint8* Memory, float DeltaSeconds) override;
};

UCLASS()
class MVZ_API UGraveTreeTools : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable,Category="MVZ|Authoring")
    static bool BuildTree(UBehaviorTree* Tree, UBlackboardData* Keys);
};
