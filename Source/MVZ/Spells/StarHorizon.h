#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StarHorizon.generated.h"

class AAshMage;
class AGraveWalker;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;

// A single reusable domain per match. Time advances on the game clock so pause is safe.
UCLASS()
class MVZ_API AStarHorizon : public AActor
{
    GENERATED_BODY()
public:
    AStarHorizon();
    virtual void BeginPlay() override;
    void Open(AAshMage* Caster);
    void Close();
    void Advance(float Delta);
    void Direct(FMinimalViewInfo& Out) const;
    bool IsOpen() const { return Age >= 0; }
    bool InShot() const { return IsOpen() && Age < ReturnTime; }
    virtual void Tick(float DT) override;

    // Seconds from E in the Japanese master. Camera, material and IK share this clock.
    static constexpr float StrikeTime = 3.30f;
    static constexpr float RepriseTime = 5.86f;
    static constexpr float WitnessTime = 7.72f;
    static constexpr float ImpactTime = 8.39f;
    static constexpr float UnveilTime = 9.14f;
    static constexpr float ReturnTime = 9.30f;
    static constexpr float EchoTime = 12.48f;
    static constexpr float EndTime = 13.f;
    float Age = -1;
    float Afterglow = 0;
private:
    void UnveilRuins();
    FVector Focus() const;
    void Draw();
    void ReleaseFace();
    void Burn(float Clock);
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Sky;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Stream;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Ash;
    UPROPERTY() TObjectPtr<UMaterialInterface> Face;
    UPROPERTY() TObjectPtr<UMaterialInterface> WordTemplate;
    UPROPERTY() TObjectPtr<UMaterialInterface> BurnTemplate;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Voice;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Night;
    UPROPERTY() TObjectPtr<UPointLightComponent> KeyLight;
    UPROPERTY() TObjectPtr<UPointLightComponent> RimLight;
    UPROPERTY() TObjectPtr<AAshMage> Mage;
    TArray<TWeakObjectPtr<USceneComponent>> Stage, Backdrop;
    TWeakObjectPtr<USceneComponent> AbbeySky;
    TArray<TWeakObjectPtr<AActor>> Cutaways;
    TArray<TWeakObjectPtr<AGraveWalker>> Captured;
    FVector Witness;
    FVector F, R;
};
