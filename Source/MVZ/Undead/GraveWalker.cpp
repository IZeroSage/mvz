#include "Undead/GraveWalker.h"
#include "Undead/GraveTree.h"
#include "Game/AshGame.h"
#include "Game/AshMage.h"
#include "Spells/MagicLight.h"
#include "Animation/MVZAnimation.h"
#include "Audio/MVZAudio.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "BrainComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Navigation/PathFollowingComponent.h"

namespace Grave
{
    constexpr float SwipeLength = 1.18f;
    constexpr float RoarLength = 1.42f;
}

AGraveWalker::AGraveWalker()
{
    PrimaryActorTick.bCanEverTick = true;
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    AIControllerClass = AGraveMind::StaticClass();
    bUseControllerRotationYaw = false;
    GetCapsuleComponent()->InitCapsuleSize(37, 98);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetMesh()->SetRelativeTransform(FTransform(FRotator(0,-90,0), FVector(0,0,-97), FVector(.95)));
    Claw = CreateDefaultSubobject<USphereComponent>(TEXT("Right claw"));
    Claw->SetupAttachment(GetMesh());
    Claw->SetAbsolute(false, false, true);
    Claw->InitSphereRadius(29);
    Claw->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Claw->SetCollisionResponseToAllChannels(ECR_Ignore);
    Claw->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Claw->SetCanEverAffectNavigation(false);
    UCharacterMovementComponent* Move = GetCharacterMovement();
    Move->bOrientRotationToMovement = true;
    Move->RotationRate = FRotator(0,600,0);
    Move->MaxAcceleration = 1920;
    Move->BrakingDecelerationWalking = 2200;
    Move->bUseRVOAvoidance = true;
    Move->AvoidanceConsiderationRadius = 210;
    Move->AvoidanceWeight = .42f;
}

void AGraveWalker::BeginPlay()
{
    Super::BeginPlay();
    MVZAnimation::Configure(GetMesh(), true);
    Claw->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("RightHand"));
    Snarl = FMath::FRandRange(.8f, 4.f);
    LastClaw = Claw->GetComponentLocation();
    if (auto* Anim = Cast<UMVZAnimInstance>(GetMesh()->GetAnimInstance()))
    {
        Anim->OnFootstep.AddWeakLambda(this, [this]()
        {
            if (!IsDead() && !IsLocked() && GetVelocity().Size2D() > 35 && Footstep <= 0)
            {
                FMVZAudio::Play(this, TEXT("ZombieStep"), GetActorLocation());
                Footstep = .16f;
            }
        });
        Anim->OnHandOpen.AddWeakLambda(this, [this]()
        {
            if (StrikeTime > 0) Claw->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        });
        Anim->OnHandClose.AddWeakLambda(this, [this]() { Claw->SetCollisionEnabled(ECollisionEnabled::NoCollision); });
    }
}

bool AGraveWalker::HasSight(const AAshMage* Target) const
{
    FCollisionQueryParams Params(SCENE_QUERY_STAT(GraveSight),false,this);
    Params.AddIgnoredActor(Target);
    return !GetWorld()->LineTraceTestByChannel(GetActorLocation(),Target->GetActorLocation(), ECC_Visibility, Params);
}

void AGraveWalker::Halt()
{
    if (auto* AI = Cast<AAIController>(GetController())) AI->StopMovement();
    GetCharacterMovement()->StopMovementImmediately();
    Repath = 0;
}

void AGraveWalker::Decide(EGraveAction Action, AAshMage* Target)
{
    if (IsDead() || IsLocked()) return;
    AAshGame* Game = AshGame(this);
    if (!Target || !Game->IsLive() || Action == EGraveAction::Locked || Action == EGraveAction::Idle)
    {
        if (Current != EGraveAction::Idle) Halt();
        Current = EGraveAction::Idle;
        return;
    }
    Current = Action;
    if (Action == EGraveAction::Strike || Action == EGraveAction::Howl)
    {
        Halt();
        FRotator Look = (Target->GetActorLocation()-GetActorLocation()).Rotation();
        SetActorRotation(FRotator(0,Look.Yaw,0));
        if (Action == EGraveAction::Strike)
        {
            if (Cooldown > 0) return;
            bHitThisSwing = false;
            StrikeTime = Grave::SwipeLength;
            LastClaw = Claw->GetComponentLocation();
            MVZAnimation::Play(GetMesh(), TEXT("HitRight"), StrikeTime);
        }
        else
        {
            bRoared = true;
            RoarTime = Grave::RoarLength;
            MVZAnimation::Play(GetMesh(), TEXT("Roar"), RoarTime);
            FMVZAudio::Play(this, TEXT("Roar"), GetActorLocation());
        }
        return;
    }
    const float Sprint = Game->Rules->RunSpeed + FMath::Min(85.f,(Game->Wave-1)*7.f);
    GetCharacterMovement()->MaxWalkSpeed = bChilled ? Game->Rules->WalkSpeed*.68f :
        (Action == EGraveAction::Sprint ? Sprint : Game->Rules->WalkSpeed);
    if (auto* AI = Cast<AAIController>(GetController()); AI && Repath <= 0)
    {
        if (AI->GetMoveStatus() != EPathFollowingStatus::Moving)
            AI->MoveToActor(Target, 43.f, false, true, false, nullptr, true);
        Repath = .27f;
    }
}

void AGraveWalker::EndStrike()
{
    Claw->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    StrikeTime = 0;
}

void AGraveWalker::Swing(float From, float To)
{
    // Sweep between sampled hand positions even when a frame spans the whole window.
    constexpr float Open = .37f, Close = .485f;
    const FVector Hand = Claw->GetComponentLocation();
    if (To >= Open && From < Close)
    {
        if (From < Open) FMVZAudio::Play(this,TEXT("Attack"),Hand);
        Claw->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        AAshMage* Target = AshGame(this)->Mage;
        if (!bHitThisSwing && Target && Target->IsAlive())
        {
            FVector Begin = FMath::Lerp(LastClaw,Hand,FMath::Clamp((Open-From)/(To-From),0.f,1.f));
            FVector End = FMath::Lerp(LastClaw,Hand,FMath::Clamp((Close-From)/(To-From),0.f,1.f));
            TArray<FHitResult> Contacts;
            GetWorld()->SweepMultiByObjectType(Contacts, Begin, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
                Claw->GetCollisionShape(), FCollisionQueryParams(SCENE_QUERY_STAT(ClawWindow),false,this));
            for (const FHitResult& Contact : Contacts)
            {
                if (Contact.GetComponent() == Target->GetCapsuleComponent() && HasSight(Target))
                {
                    bHitThisSwing = true;
                    Target->ReceiveClaw(AshGame(this)->Rules->ClawDamage, GetActorLocation());
                    break;
                }
            }
        }
    }
    if (To >= Close) Claw->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    LastClaw = Hand;
}

void AGraveWalker::Tick(float DT)
{
    Super::Tick(DT);
    if (IsDead() || bSuspended) return;
    Cooldown -= DT;
    HitFeedback = FMath::Max(0.f, HitFeedback - DT);
    Repath -= DT;
    Footstep -= DT;
    if (Stun > 0)
    {
        Stun -= DT;
        if (Stun <= 0 && bChilled)
        {
            FMVZAudio::Play(this,TEXT("IceThaw"),GetActorLocation());
            AMagicLight::Create(this,EMagic::Thaw,GetActorLocation(),FVector::UpVector,.55f,95);
        }
    }
    if (StrikeTime > 0)
    {
        const float Old = StrikeTime;
        StrikeTime -= DT;
        if (DT > 0) Swing(1-Old/Grave::SwipeLength, 1-StrikeTime/Grave::SwipeLength);
        if (StrikeTime <= 0) { EndStrike(); Cooldown = .48f; }
    }
    if (RoarTime > 0)
    {
        RoarTime -= DT;
        if (RoarTime <= 0) bEnraged = !bChilled;
    }
    if (bEngaged && !IsLocked() && (Snarl -= DT) <= 0)
    {
        FMVZAudio::Play(this,TEXT("Growl"),GetActorLocation());
        Snarl = FMath::FRandRange(4.f,9.f);
    }
}

void AGraveWalker::SuspendInHorizon(bool bSuspend)
{
    if (bSuspended == bSuspend) return;
    bSuspended = bSuspend;
    GetMesh()->bPauseAnims = bSuspend;
    if (bSuspend)
    {
        Halt();
        EndStrike();
        if (RoarTime > 0) bRoared = false;
        RoarTime = 0;
        GetCharacterMovement()->DisableMovement();
    }
    else if (!IsDead())
    {
        if (VoidSkin && NormalSkin) GetMesh()->SetMaterial(0,NormalSkin);
        VoidSkin = nullptr;
        Consumed = 0;
        if (auto* Anim = GetMesh()->GetAnimInstance()) Anim->Montage_Stop(.18f);
        GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        Cooldown = FMath::Max(Cooldown,.45f);
    }
}

void AGraveWalker::Consume(float Fraction, float Clock, UMaterialInterface* Base)
{
    if (IsDead() || !bSuspended) return;
    if (!VoidSkin)
    {
        NormalSkin = GetMesh()->GetMaterial(0);
        if (Base) VoidSkin = GetMesh()->CreateDynamicMaterialInstance(0,Base);
    }
    Consumed = FMath::Clamp(Fraction,0.f,1.f);
    if (VoidSkin)
    {
        VoidSkin->SetScalarParameterValue(TEXT("Burn"),Consumed);
        VoidSkin->SetScalarParameterValue(TEXT("ErosionTime"),Clock);
    }
    if (Consumed >= 1.f) Vanish(true);
}

void AGraveWalker::Vanish(bool bDomainKill)
{
    // Keep the pose frozen until the last fragment. No fall montage or second kill.
    Health = 0;
    EndStrike();
    GetCharacterMovement()->DisableMovement();
    if (auto* AI = Cast<AAIController>(GetController()); AI && AI->GetBrainComponent())
        AI->GetBrainComponent()->StopLogic(TEXT("Consumed by the horizon"));
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetMesh()->SetHiddenInGame(true);
    FMVZAudio::Play(this,TEXT("Dissolve"),GetActorLocation());
    SetLifeSpan(1.6f);
    AshGame(this)->Killed(this,bDomainKill);
}

void AGraveWalker::StopAction()
{
    Halt();
    EndStrike();
    RoarTime = 0;
    if (auto* Anim = GetMesh()->GetAnimInstance()) Anim->Montage_Stop(.09f);
}

void AGraveWalker::Scorch(float Damage, bool bDirect)
{
    AAshGame* Game = AshGame(this);
    if (IsDead() || !Game->IsLive()) return;
    if (bSuspended && bDirect) { Vanish(false); return; }
    StopAction();
    // Splash is explicitly non-lethal, even for an already wounded enemy.
    Health = bDirect ? 0.f : FMath::Max(1.f, Health-Damage);
    HitFeedback = .9f;
    bEngaged = true;
    bChilled = false;
    if (!bDirect)
    {
        bEnraged = true;
        Stun = .8f;
        FMVZAudio::Play(this,TEXT("ZombieHurt"),GetActorLocation());
        Game->AwardHit(15);
        return;
    }
    SuspendInHorizon(false);
    GetCharacterMovement()->DisableMovement();
    if (auto* AI = Cast<AAIController>(GetController()); AI && AI->GetBrainComponent())
        AI->GetBrainComponent()->StopLogic(TEXT("Fallen"));
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MVZAnimation::Play(GetMesh(), FMath::RandBool() ? TEXT("FallBack") : TEXT("FallForward"), 1.95f, true);
    FMVZAudio::Play(this,TEXT("ZombieDeath"),GetActorLocation());
    SetLifeSpan(6.5f);
    Game->Killed(this);
}

void AGraveWalker::Freeze(float Seconds)
{
    if (IsDead() || !AshGame(this)->IsLive()) return;
    StopAction();
    bEngaged = true;
    bEnraged = false;
    bChilled = true;
    Stun = Seconds;
    HitFeedback = .7f;
    FMVZAudio::Play(this,TEXT("IceImpact"),GetActorLocation());
    AMagicLight::Create(this,EMagic::Frozen,GetActorLocation(),FVector::UpVector,Seconds,90,true);
    AshGame(this)->AwardHit(10);
}
