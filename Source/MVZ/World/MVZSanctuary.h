#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MVZSanctuary.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;

/** Local origin is the centre of the walkable surface. One Unreal unit = one cm. */
UCLASS()
class MVZ_API AMVZSanctuary : public AActor
{
    GENERATED_BODY()

public:
    AMVZSanctuary();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void PostInitializeComponents() override;
    virtual void Tick(float DeltaSeconds) override;

    static constexpr int32 HalfLength = 3200;
    static constexpr int32 HalfWidth = 2700;

    UPROPERTY(EditAnywhere, Category="Sanctuary")
    int32 RuinSeed = 1287;

    UPROPERTY(EditAnywhere, Category="Sanctuary", meta=(ClampMin="0", Units="lm"))
    float FireLightFlux = 1390.f;

private:
    void ResolveSculptures();

    UPROPERTY(VisibleAnywhere, Category="Arena")
    TObjectPtr<UInstancedStaticMeshComponent> Collision;

    UPROPERTY()
    TMap<FName,TObjectPtr<UInstancedStaticMeshComponent>> Sculptures;

    UPROPERTY()
    TArray<TObjectPtr<UPointLightComponent>> Flames;

    float FireTime = 0.f;
};
