#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GraveWalker.generated.h"

class USphereComponent;
class AAshMage;
class UMaterialInstanceDynamic;

UENUM()
enum class EGraveAction : uint8 { Locked, Strike, Howl, Sprint, Stalk, Idle };

UCLASS()
class MVZ_API AGraveWalker : public ACharacter
{
    GENERATED_BODY()
public:
    AGraveWalker();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    void Scorch(float Damage, bool bDirect);
    void Freeze(float Seconds);
    void Decide(EGraveAction Action, AAshMage* Target);
    void Halt();
    bool HasSight(const AAshMage* Target) const;
    bool IsDead() const { return Health <= 0; }
    bool IsLocked() const { return bSuspended || Stun > 0 || StrikeTime > 0 || RoarTime > 0; }
    void SuspendInHorizon(bool bSuspend);
    void Consume(float Fraction, float Clock, UMaterialInterface* Base);
    float Consumed = 0;
    bool bSuspended = false;

    UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> Claw;
    float Health = 100, Stun = 0, RoarTime = 0, StrikeTime = 0, Cooldown = 0;
    float FrostEffect = 0, HitFeedback = 0;
    bool bEngaged = false, bEnraged = false, bChilled = false, bRoared = false;
    EGraveAction Current = EGraveAction::Idle;
private:
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> VoidSkin;
    UPROPERTY() TObjectPtr<UMaterialInterface> NormalSkin;
    void Vanish(bool bDomainKill);
    void EndStrike();
    void Swing(float From, float To);
    void StopAction();
    FVector LastClaw;
    bool bHitThisSwing = false;
    float Footstep = 0, Snarl = 0, Repath = 0;
};
