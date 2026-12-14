#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MagicLight.generated.h"

class UProceduralMeshComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;
class USphereComponent;
class AAshMage;

enum class EMagic : uint8 { Ember, Rime, Fireball, Detonation, Cone, Frozen, Blood, Arrival, Thaw, Heal, Vigil };

UCLASS()
class MVZ_API AMagicLight : public AActor
{
    GENERATED_BODY()
public:
    AMagicLight();
    static AMagicLight* Create(AActor* Source, EMagic Mode, FVector Origin, FVector Aim,
        float Duration, float Size, bool bFollow = false);
    static void FrostCone(AAshMage* Mage, FVector Origin, FVector Aim);
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Runes;
    UPROPERTY() TObjectPtr<UPointLightComponent> Light;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Material;
    UPROPERTY() TObjectPtr<USphereComponent> Sphere;
    EMagic Mode = EMagic::Ember;
    float Age = 0, Duration = 1, Size = 1;
    FVector Direction, Origin;
    bool bFollow = false;
    TArray<FVector> Trail;
    TArray<float> ConeEdges;
    void Paint();
    void Explode(AActor* Direct);
};
