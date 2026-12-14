#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AshMage.generated.h"

class UCameraComponent;
class USpringArmComponent;
class AMagicLight;
class FMVZWindowPointer;

UCLASS()
class MVZ_API AAshMage : public ACharacter
{
    GENERATED_BODY()
public:
    AAshMage();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void CalcCamera(float DeltaSeconds, FMinimalViewInfo& Out) override;
    virtual void Landed(const FHitResult& Hit) override;
    void ReceiveClaw(float Damage, FVector AttackFrom);
    void Cast(bool bFrost);
    void Release();
    void ApplyBlessing(int32 Choice);
    FVector Palm() const;
    FVector AimPoint() const;
    bool IsAlive() const { return Health > 0; }

    UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> Arm;

    float Health = 100, MaxHealth = 100, HitFlash = 0, DamageFlash = 0;
    float FireCD = 0, IceCD = 0, FirePeriod = 0.79f, IcePeriod = 5.5f;
    float CastElapsed = 0, CastLength = 0, ReleaseTime = 0;
    float PowerScale = 1.f;
    int32 HeartLevel = 0, FlameLevel = 0, IceLevel = 0;
    int32 StarLevel = 0, StarCharge = 8;
    int32 StarCost() const { return 8 - StarLevel; }
    float StarDenied = 0;
    bool bFrostCast = false, bReleased = true;
    FVector LastAttackFrom;
private:
#if PLATFORM_MAC
    TSharedPtr<FMVZWindowPointer> WindowPointer;
#endif
    void Primary();
    void Secondary();
    void Accept();
    void Pause();
    void QuitFromPause();
    void Retry();
    void FirstBlessing();
    void SecondBlessing();
    void ThirdBlessing();
    void FourthBlessing();
    void OpenHorizon();
    void Leap();
    void LookX(float Value);
    void LookY(float Value);
    FRotator InitialView;
    float Step = 0, Invulnerability = 0, CameraKick = 0, FireBuffer = 0, FrostBuffer = 0;
    TWeakObjectPtr<AMagicLight> CastingLight;
};
