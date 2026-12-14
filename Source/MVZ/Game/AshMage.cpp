#include "Game/AshMage.h"
#include "Game/AshGame.h"
#include "Spells/MagicLight.h"
#include "Spells/StarHorizon.h"
#include "Undead/GraveWalker.h"
#include "Animation/MVZAnimation.h"
#include "Audio/MVZAudio.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Components/InputComponent.h"
#if PLATFORM_MAC
#include "Game/Mac/WindowPointer.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#endif

AAshMage::AAshMage()
{
    PrimaryActorTick.bCanEverTick = true;
    GetCapsuleComponent()->InitCapsuleSize(37,92);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera,ECR_Ignore);
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetMesh()->SetRelativeTransform(FTransform(FRotator(0,-90,0),FVector(0,0,-91),FVector(.105)));
    bUseControllerRotationYaw = true;
    auto* Move = GetCharacterMovement();
    Move->MaxWalkSpeed = 260;
    Move->MaxAcceleration = 2900;
    Move->BrakingDecelerationWalking = 2300;
    Move->JumpZVelocity = 455;
    Move->GravityScale = 1.36f;
    Move->AirControl = .65f;
    Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Shoulder"));
    Arm->SetupAttachment(RootComponent);
    Arm->TargetArmLength = 340;
    Arm->TargetOffset = FVector(0,0,66);
    Arm->SocketOffset = FVector(69,-98,3);
    Arm->bUsePawnControlRotation = true;
    Arm->ProbeSize = 14;
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Eye"));
    Camera->SetupAttachment(Arm,USpringArmComponent::SocketName);
    Camera->FieldOfView = 78;
}

void AAshMage::BeginPlay()
{
    Super::BeginPlay();
    MVZAnimation::Configure(GetMesh(),false);
    if (auto* Anim = ::Cast<UMVZAnimInstance>(GetMesh()->GetAnimInstance()))
    {
        Anim->OnCastRelease.AddUObject(this,&AAshMage::Release);
        Anim->OnFootstep.AddWeakLambda(this,[this]()
        {
            if (IsAlive() && Step <= 0 && GetCharacterMovement()->IsMovingOnGround() && GetVelocity().Size2D() > 45)
            {
                FMVZAudio::Play(this, TEXT("HeroStep"),GetActorLocation());
                Step = .135f;
            }
        });
    }
    InitialView = FRotator(-6.f, GetActorRotation().Yaw,0);
    if (Controller) Controller->SetControlRotation(InitialView);
}

void AAshMage::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindAxisKey(EKeys::MouseX,this,&AAshMage::LookX);
    Input->BindAxisKey(EKeys::MouseY,this,&AAshMage::LookY);
    Input->BindKey(EKeys::LeftMouseButton,IE_Pressed,this,&AAshMage::Primary);
    Input->BindKey(EKeys::RightMouseButton,IE_Pressed,this,&AAshMage::Secondary);
    Input->BindKey(EKeys::E,IE_Pressed,this,&AAshMage::OpenHorizon);
    Input->BindKey(EKeys::SpaceBar,IE_Pressed,this,&AAshMage::Leap);
    Input->BindKey(EKeys::Enter,IE_Pressed,this,&AAshMage::Accept).bExecuteWhenPaused = true;
    Input->BindKey(EKeys::P,IE_Pressed,this,&AAshMage::Pause).bExecuteWhenPaused = true;
    if (GetWorld()->WorldType == EWorldType::Game)
    {
        Input->BindKey(EKeys::Escape,IE_Pressed,this,&AAshMage::Pause).bExecuteWhenPaused = true;
        Input->BindKey(EKeys::Q,IE_Pressed,this,&AAshMage::QuitFromPause).bExecuteWhenPaused = true;
    }
    Input->BindKey(EKeys::R,IE_Pressed,this,&AAshMage::Retry);
    Input->BindKey(EKeys::One,IE_Pressed,this,&AAshMage::FirstBlessing);
    Input->BindKey(EKeys::Two,IE_Pressed,this,&AAshMage::SecondBlessing);
    Input->BindKey(EKeys::Three,IE_Pressed,this,&AAshMage::ThirdBlessing);
    Input->BindKey(EKeys::Four,IE_Pressed,this,&AAshMage::FourthBlessing);
}

void AAshMage::CalcCamera(float DeltaSeconds, FMinimalViewInfo& Out)
{
    Super::CalcCamera(DeltaSeconds,Out);
    auto* Game = AshGame(this);
    if (Game && Game->Horizon && Game->Horizon->InShot()) Game->Horizon->Direct(Out);
}

void AAshMage::OpenHorizon()
{
    AAshGame* Game = AshGame(this);
    if (!IsAlive() || !Game->IsLive() || Game->Horizon->IsOpen()) return;
    if (StarCharge < StarCost() || CastLength > 0 || !GetCharacterMovement()->IsMovingOnGround() || Game->Enemies.IsEmpty())
    {
        StarDenied = 1.3f;
        FMVZAudio::UI(this,TEXT("Denied"));
        return;
    }
    StarCharge = 0;
    StarDenied = FireBuffer = FrostBuffer = CameraKick = DamageFlash = 0;
    GetCharacterMovement()->StopMovementImmediately();
    ConsumeMovementInputVector();
    Game->Horizon->Open(this);
}

void AAshMage::LookX(float X)
{
    if (IsAlive() && AshGame(this)->IsLive() && !AshGame(this)->Horizon->InShot()) AddControllerYawInput(X*.93f);
}
void AAshMage::LookY(float Y)
{
    // This project uses the legacy PlayerController pitch scale (-2.5).
    if (IsAlive() && AshGame(this)->IsLive() && !AshGame(this)->Horizon->InShot()) AddControllerPitchInput(-Y*.93f);
}

void AAshMage::Leap()
{
    if (!IsAlive() || !AshGame(this)->IsLive() || !CanJump() || AshGame(this)->Horizon->InShot()) return;
    Jump();
    FMVZAudio::Play(this,TEXT("Jump"),GetActorLocation());
    if (CastLength <= 0) MVZAnimation::Play(GetMesh(),TEXT("Jump"),.69f);
}

void AAshMage::Landed(const FHitResult& Hit)
{
    Super::Landed(Hit);
    if (IsAlive() && GetVelocity().Z < -240)
        FMVZAudio::Play(this,TEXT("Land"),GetActorLocation());
}

void AAshMage::Accept()
{
    if (UGameplayStatics::IsGamePaused(this)) { Pause(); return; }
    if (AshGame(this)->Phase == ERound::Title) AshGame(this)->StartRun();
    else if (!IsAlive()) Retry();
}

void AAshMage::Pause()
{
    if (!IsAlive() || !AshGame(this)->IsLive()) return;
    const bool bPaused = UGameplayStatics::IsGamePaused(this);
    if (UGameplayStatics::SetGamePaused(this,!bPaused) && bPaused)
    {
        AshGame(this)->CaptureGameplayMouse();
        FMVZAudio::UI(this,TEXT("Menu"));
    }
}

void AAshMage::QuitFromPause()
{
    if (GetWorld()->WorldType == EWorldType::Game && UGameplayStatics::IsGamePaused(this))
        UKismetSystemLibrary::QuitGame(this,::Cast<APlayerController>(Controller),EQuitPreference::Quit,false);
}

void AAshMage::Retry()
{
    if (!IsAlive() && AshGame(this)->PhaseTime > 2.45f)
        UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}

void AAshMage::FirstBlessing() { AshGame(this)->ChooseBlessing(1); }
void AAshMage::SecondBlessing() { AshGame(this)->ChooseBlessing(2); }
void AAshMage::ThirdBlessing() { AshGame(this)->ChooseBlessing(3); }
void AAshMage::FourthBlessing() { AshGame(this)->ChooseBlessing(4); }

void AAshMage::ApplyBlessing(int32 Choice)
{
    if (Choice == 1) { HeartLevel++; MaxHealth += 15; Health += 45; }
    if (Choice == 2) { FlameLevel++; PowerScale += .12f; if (FlameLevel == 3) FirePeriod = .64f; }
    if (Choice == 3) { IceLevel++; IcePeriod = FMath::Max(2.4f,IcePeriod-.45f); }
    if (Choice == 4)
    {
        ++StarLevel;
        StarCharge = StarLevel == 3 ? StarCost() : FMath::Min(StarCharge,StarCost());
    }
    Health = FMath::Min(MaxHealth,Health+15);
    FireCD = IceCD = 0;
    AMagicLight::Create(this,EMagic::Heal,GetActorLocation()-FVector(0,0,89),FVector::UpVector,1.3f,96);
}

void AAshMage::Primary()
{
    if (AshGame(this)->Phase == ERound::Title) { Accept(); return; }
    if (!AshGame(this)->IsLive() || AshGame(this)->Horizon->InShot()) return;
    FireBuffer = .18f;
    Cast(false);
}

void AAshMage::Secondary()
{
    if (!AshGame(this)->IsLive() || AshGame(this)->Horizon->InShot()) return;
    if (IceCD > .3f) FMVZAudio::UI(this,TEXT("Denied"));
    FrostBuffer = .28f;
    Cast(true);
}

void AAshMage::Cast(bool bFrost)
{
    if (!AshGame(this)->IsLive() || !IsAlive() || AshGame(this)->Horizon->InShot() || CastLength > 0 || (bFrost ? IceCD : FireCD) > 0) return;
    FireBuffer = FrostBuffer = 0;
    bFrostCast = bFrost;
    bReleased = false;
    CastElapsed = 0;
    CastLength = bFrost ? 1.04f : FirePeriod - .045f;
    ReleaseTime = CastLength * (bFrost ? .555f : .425f);
    if (bFrost) IceCD = IcePeriod;
    else FireCD = FirePeriod;
    MVZAnimation::Play(GetMesh(), bFrost ? TEXT("SpellBurst") : TEXT("SpellCast"), CastLength);
    FMVZAudio::Play(this,bFrost ? TEXT("IceCharge") : TEXT("FireCharge"),Palm());
    CastingLight = AMagicLight::Create(this,bFrost ? EMagic::Rime : EMagic::Ember,Palm(),
        GetActorForwardVector(),ReleaseTime+.08f,42,true);
}

FVector AAshMage::Palm() const
{
    const FVector Hand = GetMesh()->GetSocketLocation(TEXT("RightHand"));
    if (bFrostCast) return (Hand+GetMesh()->GetSocketLocation(TEXT("LeftHand")))*.5;
    return Hand;
}

FVector AAshMage::AimPoint() const
{
    const FVector Eye = Camera->GetComponentLocation();
    const FVector Forward = Camera->GetForwardVector();
    const FVector End = Eye + Forward*8700;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(Aim),false,this);
    // Centre-line occlusion first, then a small assist cone for the third-person parallax.
    FHitResult Hit;
    GetWorld()->LineTraceSingleByChannel(Hit,Eye,End,ECC_Visibility,Params);
    float Best = .9993f;
    FVector Aim = Hit.bBlockingHit ? Hit.ImpactPoint : End;
    for (AGraveWalker* Zombie : AshGame(this)->Enemies)
    {
        if (!Zombie || Zombie->IsDead()) continue;
        FVector Centre = Zombie->GetActorLocation()+FVector(0,0,16);
        const FVector Delta = Centre-Eye;
        const double Along = FVector::DotProduct(Delta,Forward);
        if (Along < 0 || (Hit.bBlockingHit && Along > Hit.Distance + 60)) continue;
        const FVector OnRay = Eye + Along*Forward;
        Centre.Z = FMath::Clamp(OnRay.Z,Centre.Z-67,Centre.Z+53);
        const float Dot = FVector::DotProduct((Centre-Eye).GetSafeNormal(),Forward);
        if (Dot <= Best && FVector::Dist(Centre,OnRay) > 44) continue;
        if (Dot < Best && Best > .9993f) continue;
        FHitResult Wall;
        if (GetWorld()->LineTraceSingleByChannel(Wall,Eye,Centre,ECC_Visibility,Params) &&
            Wall.GetActor() != Zombie) continue;
        Best = Dot;
        Aim = Centre;
    }
    return Aim;
}

void AAshMage::Release()
{
    if (bReleased || !IsAlive() || !AshGame(this)->IsLive()) return;
    bReleased = true;
    if (CastingLight.IsValid()) CastingLight->Destroy();
    const FVector From = Palm();
    const FVector Target = AimPoint();
    FVector Dir = (Target-From).GetSafeNormal();
    if (FVector::DotProduct(Dir,GetActorForwardVector()) < .1) Dir = Camera->GetForwardVector();
    CameraKick = bFrostCast ? 1.4f : .83f;
    if (bFrostCast)
    {
        FMVZAudio::Play(this,TEXT("IceCast"),From);
        AMagicLight::FrostCone(this,GetActorLocation(),GetActorForwardVector());
    }
    else
    {
        FMVZAudio::Play(this,TEXT("FireCast"),From);
        AMagicLight::Create(this,EMagic::Fireball,From,Dir,2.7f,22);
    }
}

void AAshMage::ReceiveClaw(float Damage, FVector AttackFrom)
{
    if (!IsAlive() || Invulnerability > 0 || !AshGame(this)->IsLive() || AshGame(this)->Horizon->IsOpen()) return;
    Health = FMath::Max(0.f,Health-Damage);
    LastAttackFrom = AttackFrom;
    Invulnerability = .48f;
    DamageFlash = .55f;
    CameraKick = 2.45f;
    AMagicLight::Create(this,EMagic::Blood, GetActorLocation()+FVector(0,0,35), GetActorForwardVector(),.42f,80);
    FMVZAudio::Play(this,TEXT("Hit"),GetActorLocation());
    if (IsAlive())
    {
        FMVZAudio::UI(this,TEXT("HeroHurt"));
        if (CastLength <= 0) MVZAnimation::Play(GetMesh(),FMath::RandBool()?TEXT("GotHit"):TEXT("Damaged"),.395f);
        return;
    }
    CastLength = 0;
    bReleased = true;
    if (CastingLight.IsValid()) CastingLight->Destroy();
    StopJumping();
    bUseControllerRotationYaw = false;
    GetCharacterMovement()->StopMovementImmediately();
    if (!GetCharacterMovement()->IsFalling()) GetCharacterMovement()->DisableMovement();
    FMVZAudio::UI(this,TEXT("HeroDeath"));
    MVZAnimation::Play(GetMesh(),TEXT("Death"),2.45f,true);
    AshGame(this)->EndRun();
}

void AAshMage::EndPlay(const EEndPlayReason::Type Reason)
{
#if PLATFORM_MAC
    WindowPointer.Reset();
#endif
    Super::EndPlay(Reason);
}

void AAshMage::Tick(float DT)
{
    Super::Tick(DT);
    auto* PC = ::Cast<APlayerController>(Controller);
    AAshGame* Game = AshGame(this);
    if (!PC || !Game) return;
#if PLATFORM_MAC
    if (UGameViewportClient* Client = GetWorld()->GetGameViewport())
    {
        FViewport* View = Client->Viewport;
        if (!WindowPointer && View && FApp::CanEverRender())
            WindowPointer = FMVZWindowPointer::Attach(Client);
        if (WindowPointer)
        {
            const FVector2D Delta = WindowPointer->Consume();
            if (!Delta.IsNearlyZero() && View && (View->HasMouseCapture() || View->HasFocus()) &&
                Game->IsLive() && !Game->Horizon->InShot() && IsAlive() && !PC->IsLookInputIgnored())
            {
                float X = 0, Y = 0;
                PC->GetInputMouseDelta(X,Y);
                if (X == 0.f && Y == 0.f)
                {
                    LookX(Delta.X*.07f);
                    LookY(Delta.Y*.07f);
                }
            }
        }
    }
#endif
    if (Game->Horizon && Game->Horizon->InShot()) return;
    StarDenied = FMath::Max(0.f,StarDenied-DT);
    if (Game->Phase == ERound::Title)
    {
        const float T = Game->PhaseTime;
        PC->SetControlRotation(FRotator(-2.2f+.65f*FMath::Sin(T*.38f), InitialView.Yaw+4.f*FMath::Sin(T*.17f),0));
        return;
    }
    const bool bDead = !IsAlive();
    Arm->TargetArmLength = FMath::FInterpTo(Arm->TargetArmLength,bDead ? 430.f : 315.f, DT,3.8f);
    Arm->SocketOffset = FMath::VInterpTo(Arm->SocketOffset,bDead ? FVector::ZeroVector : FVector(0,73,4),DT,6);
    if (bDead)
    {
        Arm->TargetOffset.Z = FMath::FInterpTo(Arm->TargetOffset.Z,-42.,DT,3.);
        PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(),
            FRotator(-22,GetActorRotation().Yaw,0),DT,3.f));
        if (GetCharacterMovement()->IsMovingOnGround()) GetCharacterMovement()->DisableMovement();
    }
    CameraKick = FMath::FInterpTo(CameraKick,0,DT,9);
    Camera->SetRelativeRotation(FRotator(CameraKick*.32,0,CameraKick*.45));
    DamageFlash = FMath::Max(0.f,DamageFlash - DT);
    HitFlash = FMath::Max(0.f,HitFlash - DT);
    Invulnerability -= DT;
    Step -= DT;
    if (bDead) return;
    if (CastLength > 0)
    {
        CastElapsed += DT;
        // A safety margin for offscreen and low frame-rate animation ticks.
        if (!bReleased && CastElapsed > ReleaseTime+.045f) Release();
        if (CastElapsed >= CastLength) CastLength = 0;
    }
    if (!Game->IsLive()) return;
    if (IceCD > 0 && IceCD <= DT) FMVZAudio::UI(this,TEXT("Ready"),.53f);
    IceCD = FMath::Max(0.f,IceCD-DT);
    FireCD = FMath::Max(0.f,FireCD-DT);
    FireBuffer -= DT;
    FrostBuffer -= DT;
    if (FrostBuffer > 0) Cast(true);
    else if (FireBuffer > 0 || PC->IsInputKeyDown(EKeys::LeftMouseButton)) Cast(false);
    const float Forward = int32(PC->IsInputKeyDown(EKeys::W)) - int32(PC->IsInputKeyDown(EKeys::S));
    const float Right = int32(PC->IsInputKeyDown(EKeys::D)) - int32(PC->IsInputKeyDown(EKeys::A));
    const bool bRun = PC->IsInputKeyDown(EKeys::LeftShift);
    GetCharacterMovement()->MaxWalkSpeed = bRun ? 485 : 260;
    AddMovementInput((GetActorForwardVector()*Forward + GetActorRightVector()*Right).GetSafeNormal());
    Camera->FieldOfView = FMath::FInterpTo(Camera->FieldOfView, (bRun && GetVelocity().Size2D()>375 ? 85.f:78.f) + CameraKick, DT,6);
}
