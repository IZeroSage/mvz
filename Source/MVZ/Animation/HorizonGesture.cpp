#include "Animation/MVZAnimation.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"
#include "TwoBoneIK.h"
#include "Spells/StarHorizon.h"

namespace HorizonGesture
{
    // At 55.5% of the supplied burst clip both palms start to spring apart.
    constexpr float Duration = AStarHorizon::StrikeTime / .555f;

    struct FArm
    {
        FName Upper, Forearm, Wrist, Index, Middle, Ring, Pinky, Thumb;
        double Side;
    };

    // The imported mesh faces +Y. The mage's right is -X (screen left from the front).
    const FArm Left = {TEXT("LeftArm"), TEXT("LeftForeArm"), TEXT("LeftHand"),
        TEXT("LeftHandIndex1"), TEXT("LeftHandMiddle1"), TEXT("LeftHandRing1"),
        TEXT("LeftHandPinky1"), TEXT("LeftHandThumb1"), 1.};
    const FArm Right = {TEXT("RightArm"), TEXT("RightForeArm"), TEXT("RightHand"),
        TEXT("RightHandIndex1"), TEXT("RightHandMiddle1"), TEXT("RightHandRing1"),
        TEXT("RightHandPinky1"), TEXT("RightHandThumb1"), -1.};

    struct FPose
    {
        const FReferenceSkeleton& Rig;
        TArray<FTransform>& Bones;
        FVector Head;
        double UnitsPerCm;
        double Time;
        double Weight;

        // Work in component space. A rigid delta on each subtree keeps every
        // phalanx at its authored length and maintains the glove's skin weights.
        void RotateBranch(int32 Root, const FQuat& Turn, const FVector& Pivot)
        {
            const FVector Destination = Bones[Root].GetLocation();
            Bones[Root].SetRotation((Turn * Bones[Root].GetRotation()).GetNormalized());
            for (int32 Child = Root + 1; Child < Bones.Num(); ++Child)
            {
                if (!Rig.BoneIsChildOf(Child, Root)) continue;
                Bones[Child].SetLocation(Destination + Turn.RotateVector(Bones[Child].GetLocation() - Pivot));
                Bones[Child].SetRotation((Turn * Bones[Child].GetRotation()).GetNormalized());
            }
        }

        void Finger(int32 First, FVector Proximal, FVector Middle, FVector Tip)
        {
            // Hero stores each finger as a contiguous 1 -> 2 -> 3 -> 4 chain,
            // with joint 4 at the fingertip. Rotate only the three actual links.
            if (First == INDEX_NONE || !Bones.IsValidIndex(First + 3)) return;
            const FVector Directions[] = {Proximal, Middle, Tip};
            for (int32 Link = 0; Link < 3; ++Link)
            {
                const int32 Joint = First + Link;
                if (Rig.GetParentIndex(Joint + 1) != Joint) return;
                const FVector Pivot = Bones[Joint].GetLocation();
                const FVector Axis = (Bones[Joint + 1].GetLocation() - Pivot).GetSafeNormal();
                if (Axis.IsNearlyZero()) return;
                const FQuat Delta = FQuat::FindBetweenNormals(Axis, Directions[Link].GetSafeNormal());
                RotateBranch(Joint, FQuat::Slerp(FQuat::Identity, Delta, Weight), Pivot);
            }
        }

        void PoseArm(const FArm& Arm)
        {
            const int32 Shoulder = Rig.FindBoneIndex(Arm.Upper);
            const int32 Elbow = Rig.FindBoneIndex(Arm.Forearm);
            const int32 Hand = Rig.FindBoneIndex(Arm.Wrist);
            const int32 Index = Rig.FindBoneIndex(Arm.Index);
            const int32 Middle = Rig.FindBoneIndex(Arm.Middle);
            const int32 Pinky = Rig.FindBoneIndex(Arm.Pinky);
            if (!Bones.IsValidIndex(Shoulder) || !Bones.IsValidIndex(Elbow) || !Bones.IsValidIndex(Hand) ||
                !Bones.IsValidIndex(Index) || !Bones.IsValidIndex(Middle) || !Bones.IsValidIndex(Pinky)) return;

            const bool bRight = Arm.Side < 0;
            const FVector Origin = Bones[Hand].GetLocation();
            const FVector Fingers = Bones[Middle].GetLocation() - Origin;
            const FVector Across = Bones[Index].GetLocation() - Bones[Pinky].GetLocation();
            if (Fingers.IsNearlyZero() || Across.IsNearlyZero()) return;

            const double Lift = FMath::SmoothStep(.26, 1.42, Time);
            const double Accent = FMath::SmoothStep(2.07, 2.98, Time);
            const FVector Target = bRight
                ? FVector(-14. - 10. * (1. - Lift), 18. + Accent, -6. - 19. * (1. - Lift) + .8 * Accent)
                : FVector(9. + 10. * (1. - Lift), 18., -19. + 1.5 * Accent);
            const FVector PoleOffset(Arm.Side * (bRight ? 14. : 28.), 9., -54.);
            const FVector Pole = FMath::Lerp(Bones[Elbow].GetLocation(),
                Bones[Shoulder].GetLocation() + PoleOffset * UnitsPerCm, Weight);
            const FVector Goal = FMath::Lerp(Origin, Head + Target * UnitsPerCm, Weight);
            AnimationCore::SolveTwoBoneIK(Bones[Shoulder], Bones[Elbow], Bones[Hand], Pole, Goal, false, 1., 1.);

            const FQuat Source = FRotationMatrix::MakeFromXY(Fingers, Across).ToQuat();
            const FVector Up = (bRight ? FVector(-.055, .025, 1.) : FVector(-.48, -.12, .91)).GetSafeNormal();
            const FVector Radial = bRight ? FVector(.83, -.56, 0.) : FVector(.75, .68, 0.);
            const FQuat Palm = FRotationMatrix::MakeFromXY(Up, Radial).ToQuat();
            RotateBranch(Hand, FQuat::Slerp(FQuat::Identity, Palm * Source.Inverse(), Weight), Origin);

            const FVector ThumbSide = Palm.GetAxisY();
            const FVector Inward = Palm.GetAxisZ() * -Arm.Side;
            auto Curl = [&](double Degrees, double Spread)
            {
                const double A = FMath::DegreesToRadians(Degrees);
                return Up * FMath::Cos(A) + Inward * FMath::Sin(A) + ThumbSide * Spread;
            };

            if (bRight)
            {
                // Offset the index behind the middle finger so the silhouettes
                // cross without the fingers passing through each other.
                Finger(Index, FVector(-.69, -.11, 1.), FVector(-.75, .05, 1.), FVector(-.47, .26, 1.));
                Finger(Middle, FVector(.70, .17, 1.), FVector(.62, .02, 1.), FVector(.30, -.09, 1.));
            }
            else
            {
                Finger(Index, Curl(46, -.09), Curl(105, -.07), Curl(147, -.04));
                Finger(Middle, Curl(55, 0.), Curl(120, 0.), Curl(167, 0.));
            }
            Finger(Rig.FindBoneIndex(Arm.Ring), Curl(76, .07), Curl(155, .05), Curl(200, 0.));
            Finger(Pinky, Curl(74, .24), Curl(145, .15), Curl(190, .07));
            Finger(Rig.FindBoneIndex(Arm.Thumb),
                Up * .86 + Inward * .40 - ThumbSide * .36,
                Up * .39 + Inward * .03 - ThumbSide * .90,
                -Up * .31 - Inward * .45 - ThumbSide * .82);
        }

        void FollowVoice(int32 Skull)
        {
            // This rig has eye and head joints, but no jaw or mouth morphs.
            // Retain the neck motion and accent the two spoken phrases with the chin.
            const int32 EyeL = Rig.FindBoneIndex(TEXT("LeftEye"));
            const int32 EyeR = Rig.FindBoneIndex(TEXT("RightEye"));
            const int32 Crown = Rig.FindBoneIndex(TEXT("HeadTop_End"));
            if (!Bones.IsValidIndex(EyeL) || !Bones.IsValidIndex(EyeR) || !Bones.IsValidIndex(Crown)) return;
            const FVector Across = Bones[EyeL].GetLocation() - Bones[EyeR].GetLocation();
            const FVector Up = Bones[Crown].GetLocation() - Head;
            if (Across.IsNearlyZero() || Up.IsNearlyZero()) return;
            auto Beat = [&](double In, double Peak, double Out)
            {
                return FMath::SmoothStep(In, Peak, Time) * (1. - FMath::SmoothStep(Peak, Out, Time));
            };
            const double Tilt = .14 + .041 * Beat(1.42,1.59,1.85) + .028 * Beat(1.83,1.92,2.01)
                + .058 * Beat(2.0,2.11,2.22) - .055 * Beat(2.21,2.35,2.50)
                - .080 * Beat(6.10,6.52,6.95) + .052 * Beat(6.95,7.36,7.67);
            const FQuat Original = FRotationMatrix::MakeFromXZ(Across, Up).ToQuat();
            const FQuat Facing = FRotationMatrix::MakeFromXZ(FVector(1., .055, -.038), FVector(0., Tilt, 1.)).ToQuat();
            RotateBranch(Skull, FQuat::Slerp(FQuat::Identity, Facing * Original.Inverse(), Weight), Head);
        }
    };
}

void MVZAnimation::PlayHorizon(USkeletalMeshComponent* Mesh, AStarHorizon* Scope)
{
    if (auto* Instance = Mesh ? Cast<UMVZAnimInstance>(Mesh->GetAnimInstance()) : nullptr)
        Instance->BeginHorizon(Scope);
}

void UMVZAnimInstance::BeginHorizon(AStarHorizon* Scope)
{
    if (bZombie || bHoldingEndPose) return;
    GestureClock = Scope;
    if (UAnimSequence* Burst = Actions.FindRef(TEXT("SpellBurst")))
    {
        HorizonMontage = PlaySlotAnimationAsDynamicMontage(Burst, TEXT("Spell"), .15f, .23f,
            Burst->GetPlayLength() / HorizonGesture::Duration);
    }
}

void UMVZAnimInstance::AnimNotify_MVZCastRelease()
{
    if (!HorizonMontage.IsValid() || !Montage_IsActive(HorizonMontage.Get()))
        OnCastRelease.Broadcast();
}

void UMVZAnimInstance::NativePostEvaluateAnimation()
{
    Super::NativePostEvaluateAnimation();
    const AStarHorizon* Scope = GestureClock.Get();
    if (!Scope || !Scope->InShot()) return;
    const double Time = Scope->Age;
    const bool bReprise = Time >= AStarHorizon::RepriseTime - .30;
    const double Weight = bReprise
        ? FMath::SmoothStep(5.56, 5.86, Time) * (1. - FMath::SmoothStep(7.68, 7.95, Time))
        : FMath::SmoothStep(.10, 1.38, Time) *
          (1. - FMath::SmoothStep(double(AStarHorizon::StrikeTime), 3.77, Time));
    if (Weight <= UE_SMALL_NUMBER) return;

    // Apply the constraints after graph evaluation, before the pose buffers flip.
    USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
    if (!Mesh || !Mesh->GetSkeletalMeshAsset()) return;
    TArray<FTransform>& Pose = Mesh->GetEditableComponentSpaceTransforms();
    const FReferenceSkeleton& Rig = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
    const int32 Head = Rig.FindBoneIndex(TEXT("Head"));
    if (!Pose.IsValidIndex(Head) || Pose.Num() != Rig.GetNum()) return;
    const double UnitsPerCm = 1. / FMath::Max(.001, FMath::Abs(Mesh->GetComponentScale().Z));
    HorizonGesture::FPose Gesture{Rig, Pose, Pose[Head].GetLocation(), UnitsPerCm, Time, Weight};
    Gesture.FollowVoice(Head);
    if (bReprise) return; // Relax the arms for the second line.
    Gesture.PoseArm(HorizonGesture::Right);
    Gesture.PoseArm(HorizonGesture::Left);
}
