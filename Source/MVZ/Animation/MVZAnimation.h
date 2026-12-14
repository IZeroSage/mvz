#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "MVZAnimation.generated.h"

class AStarHorizon;
class UAnimBlueprint;
class USkeletalMeshComponent;
class UAnimSequence;

namespace MVZAnimation
{
    /** Call on the game thread after the actor has entered play. */
    MVZ_API void Configure(USkeletalMeshComponent* Mesh, bool bIsZombie);

    /** Duration = 0 uses the original clip speed. Hold the final pose for deaths. */
    MVZ_API float Play(USkeletalMeshComponent* Mesh, FName Action, float Duration = 0.f, bool bHold = false);

    /** Hold the right-hand sign through the reveal and release on the camera cut. */
    MVZ_API void PlayHorizon(USkeletalMeshComponent* Mesh, AStarHorizon* Scope);
}

/** Shared motion parameters read by ABP_Hero and ABP_Zombie. */
UCLASS(Blueprintable, Transient)
class MVZ_API UMVZAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

public:
    FSimpleMulticastDelegate OnCastRelease;
    FSimpleMulticastDelegate OnHandOpen;
    FSimpleMulticastDelegate OnHandClose;
    FSimpleMulticastDelegate OnFootstep;

    UFUNCTION() void AnimNotify_MVZCastRelease();
    UFUNCTION() void AnimNotify_MVZHandOpen() { OnHandOpen.Broadcast(); }
    UFUNCTION() void AnimNotify_MVZHandClose() { OnHandClose.Broadcast(); }
    UFUNCTION() void AnimNotify_MVZFootstep() { OnFootstep.Broadcast(); }

    virtual void NativeUpdateAnimation(float DeltaSeconds) override;
    virtual void NativePostEvaluateAnimation() override;
    void InitializeActions(bool bIsZombie);
    float PlayAction(FName Name, float Duration, bool bHold);
    void BeginHorizon(AStarHorizon* Scope);

    UPROPERTY(BlueprintReadOnly, Category="Movement")
    float GroundSpeed = 0.f;

    UPROPERTY(BlueprintReadOnly, Category="Movement")
    int32 LocomotionPose = 0;

    UPROPERTY(BlueprintReadOnly, Category="Movement")
    float GaitRate = 1.f;

#if WITH_EDITOR
    /** Offline construction via Tools/Characters/build_graphs.py. Not needed in game builds. */
    UFUNCTION(BlueprintCallable, Category="MVZ|Authoring")
    static bool BuildLocomotionGraph(UAnimBlueprint* Blueprint, bool bIsZombie);

    UFUNCTION(BlueprintCallable, Category="MVZ|Authoring")
    static bool SetTimingEvents(UAnimSequence* Sequence, FName EventName, const TArray<float>& Fractions);
#endif

private:
    UPROPERTY(Transient)
    TMap<FName,TObjectPtr<UAnimSequence>> Actions;

    TWeakObjectPtr<UAnimMontage> HorizonMontage;
    TWeakObjectPtr<AStarHorizon> GestureClock;
    bool bZombie = false;
    bool bHoldingEndPose = false;
};
