#include "Animation/MVZAnimation.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Pawn.h"

namespace MVZAnimation
{
    static FString CharacterAsset(bool bZombie, const FString& Prefix, const FString& Suffix = {})
    {
        const FString Rig = bZombie ? TEXT("Zombie") : TEXT("Hero");
        const FString Name = Prefix + Rig + Suffix;
        return TEXT("/Game/MVZ/Characters/") + Rig + TEXT("/") + Name + TEXT(".") + Name;
    }

    UAnimSequence* Clip(bool bZombie, FName Name)
    {
        const FString Prefix = bZombie ? TEXT("SK_Zombie_Anim_") : TEXT("SK_Hero_Anim_");
        const FString Path = CharacterAsset(bZombie, Prefix, TEXT("_") + Name.ToString());
        return LoadObject<UAnimSequence>(nullptr, *Path);
    }

    void Configure(USkeletalMeshComponent* Mesh, bool bIsZombie)
    {
        if (!Mesh) return;
        const FString ModelPath = CharacterAsset(bIsZombie, TEXT("SK_"));
        const FString ClassPath = CharacterAsset(bIsZombie, TEXT("ABP_")) + TEXT("_C");
        USkeletalMesh* Model = LoadObject<USkeletalMesh>(nullptr, *ModelPath);
        UClass* AnimClass = LoadClass<UMVZAnimInstance>(nullptr, *ClassPath);
        if (!Model || !AnimClass)
        {
            UE_LOG(LogTemp, Error, TEXT("MVZ: missing character assets %s / %s"), *ModelPath, *ClassPath);
            return;
        }
        Mesh->SetSkeletalMesh(Model);
        // Offscreen attacks also sample the hand socket for collision.
        Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        Mesh->SetAnimInstanceClass(AnimClass);
        if (UMVZAnimInstance* Instance = Cast<UMVZAnimInstance>(Mesh->GetAnimInstance()))
        {
            Instance->InitializeActions(bIsZombie);
        }
    }

    float Play(USkeletalMeshComponent* Mesh, FName Action, float Duration, bool bHold)
    {
        UMVZAnimInstance* Instance = Mesh ? Cast<UMVZAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
        return Instance ? Instance->PlayAction(Action, Duration, bHold) : 0.f;
    }
}

void UMVZAnimInstance::InitializeActions(bool bIsZombie)
{
    bZombie = bIsZombie;
    Actions.Reset();
    const TArray<FName> Names = bZombie
        ? TArray<FName>{TEXT("HitRight"), TEXT("Roar"), TEXT("FallForward"), TEXT("FallBack"), TEXT("Biting")}
        : TArray<FName>{TEXT("SpellCast"), TEXT("SpellBurst"), TEXT("GotHit"), TEXT("Damaged"), TEXT("Death"), TEXT("Jump")};
    for (FName Name : Names)
    {
        Actions.Add(Name, MVZAnimation::Clip(bZombie, Name));
    }
}

float UMVZAnimInstance::PlayAction(FName Name, float Duration, bool bHold)
{
    UAnimSequence* Sequence = Actions.FindRef(Name);
    if (!Sequence || bHoldingEndPose) return 0.f;
    const bool bUpperBody = !bZombie && !bHold && Name != TEXT("Jump") && Name != TEXT("Death");
    const FName Slot = bUpperBody ? TEXT("Spell") : TEXT("DefaultSlot");
    const float Rate = Duration > UE_SMALL_NUMBER ? Sequence->GetPlayLength() / Duration : 1.f;
    UAnimMontage* Action = UAnimMontage::CreateSlotAnimationAsDynamicMontage(Sequence, Slot, 0.075f, 0.12f);
    if (!Action) return 0.f;
    Action->bEnableAutoBlendOut = !bHold;
    if (Montage_Play(Action, Rate) <= 0.f) return 0.f;
    bHoldingEndPose = bHold;
    return Sequence->GetPlayLength() / Rate;
}

void UMVZAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);
    const APawn* Owner = TryGetPawnOwner();
    if (!Owner || bHoldingEndPose) return;

    const FVector Velocity = Owner->GetActorRotation().UnrotateVector(Owner->GetVelocity());
    GroundSpeed = Velocity.Size2D();
    LocomotionPose = 0;
    GaitRate = 1.f;
    if (GroundSpeed < 8.f) return;

    if (bZombie)
    {
        // The source walk is a slow shuffle with only two footfalls in four seconds.
        // Match ground speed with the measured toe travel rather than the clip length.
        const bool bRun = GroundSpeed > 190.f;
        LocomotionPose = bRun ? 2 : 1;
        GaitRate = bRun ? FMath::Clamp(GroundSpeed / 308.f, .65f, 1.6f)
                        : FMath::Clamp(GroundSpeed / 29.f, .65f, 3.95f);
    }
    else
    {
        const bool bRun = GroundSpeed > 330.f;
        const bool bLateral = FMath::Abs(Velocity.Y) > FMath::Abs(Velocity.X) * 1.01f;
        const int32 Direction = bLateral ? (Velocity.Y > 0 ? 3 : 2) : (Velocity.X > 0 ? 0 : 1);
        LocomotionPose = (bRun ? 5 : 1) + Direction;
        // cm/s measured by Tools/Characters/sample_feet.py while each toe is planted.
        static constexpr float StrideSpeed[] = {1.f, 179.f, 130.f, 137.f, 141.f, 421.f, 298.f, 359.f, 405.f};
        GaitRate = FMath::Clamp(GroundSpeed / StrideSpeed[LocomotionPose], .65f, 2.f);
    }
}
