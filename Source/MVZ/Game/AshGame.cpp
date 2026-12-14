#include "Game/AshGame.h"
#include "Game/AshMage.h"
#include "Audio/MVZAudio.h"
#include "Spells/MagicLight.h"
#include "Spells/StarHorizon.h"
#include "Undead/GraveWalker.h"
#include "Interface/VigilWidget.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "EngineUtils.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif
#if !UE_BUILD_SHIPPING
#include "Checks/VerifyVigil.h"
#include "Checks/VisualPass.h"
#include "Checks/HorizonDemo.h"
#endif

ARitualRules::ARitualRules()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Rules"));
}

AAshGame::AAshGame()
{
    DefaultPawnClass = AAshMage::StaticClass();
    PrimaryActorTick.bCanEverTick = true;
}

void AAshGame::CaptureGameplayMouse()
{
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC || !PC->IsLocalController()) return;
    PC->bShowMouseCursor = false;
    PC->SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
}

void AAshGame::BeginPlay()
{
    Super::BeginPlay();
    Rules = Cast<ARitualRules>(UGameplayStatics::GetActorOfClass(this, ARitualRules::StaticClass()));
    if (!Rules) Rules = GetWorld()->SpawnActor<ARitualRules>();
    Mage = Cast<AAshMage>(UGameplayStatics::GetPlayerPawn(this,0));
    // A freshly reconstructed editor map may serialize an empty Recast actor.
    // Only build when the player start cannot be projected onto a saved tile.
    if (auto* Nav = UNavigationSystemV1::GetCurrent(GetWorld()); Nav && Mage)
    {
        FNavLocation Start;
        if (!Nav->ProjectPointToNavigation(Mage->GetActorLocation(), Start, FVector(85,85,180))) Nav->Build();
    }
    if (auto* PC = GetWorld()->GetFirstPlayerController())
    {
        if (PC->IsLocalController())
        {
            if (auto* UI = CreateWidget<UVigilWidget>(PC,UVigilWidget::StaticClass()))
            {
                UI->SetVisibility(ESlateVisibility::HitTestInvisible);
                UI->AddToViewport();
            }
            CaptureGameplayMouse();
            if (PC->PlayerCameraManager)
            {
                PC->PlayerCameraManager->ViewPitchMin = -57;
                PC->PlayerCameraManager->ViewPitchMax = 48;
            }
        }
    }
    if (UGameplayStatics::DoesSaveGameExist(TEXT("Vigil"),0))
    {
        if (auto* Record = Cast<UArenaRecord>(UGameplayStatics::LoadGameFromSlot(TEXT("Vigil"),0)))
            BestScore = Record->BestScore;
    }
    Random.GenerateNewSeed();
    FMVZAudio::StartScore(this);
    Horizon = GetWorld()->SpawnActor<AStarHorizon>();
#if WITH_EDITOR
    // Let Metal finish compiling newly imported effects before a timed recording.
    if (FParse::Param(FCommandLine::Get(),TEXT("MVZHorizonDemo")) && FApp::CanEverRender())
    {
        FAssetCompilingManager::Get().FinishAllCompilation();
        if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
    }
#endif
    // The effect follows the hand from its first tick, after the pawn has configured its mesh.
    if (Mage) AMagicLight::Create(Mage,EMagic::Vigil,Mage->GetActorLocation(),FVector::UpVector,86400,11,true);
    UE_LOG(LogTemp,Display,TEXT("MVZ game loaded, player=%s, detection=%.0f"),*GetNameSafe(Mage),Rules->DetectionRadius);
}

void AAshGame::StartRun()
{
    if (Phase != ERound::Title || !Mage) return;
    FMVZAudio::UI(this, TEXT("Menu"));
    NextWave();
}

void AAshGame::NextWave()
{
    Wave++;
    Phase = ERound::Playing;
    CaptureGameplayMouse();
    PhaseTime = 0;
    SpawnDelay = 0;
    Remaining = FMath::Min(32, Rules->FirstWaveSize + (Wave-1)*2);
    BannerTime = 2.45f;
    FMVZAudio::SetIntensity(this,FMath::Min(1.f,.17f + Wave*.115f));
    FMVZAudio::UI(this,TEXT("Wave"));
    UE_LOG(LogTemp, Display, TEXT("MVZ wave %d, count %d"), Wave, Remaining);
}

void AAshGame::SpawnWaveMember()
{
    const FVector Origin = Mage->GetActorLocation();
    auto* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
    if (!Nav || !Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate)) return;
    // The opening encounter puts one stationary target directly in the player's line of sight.
    for (int32 Attempt = 0; Attempt < 16; ++Attempt)
    {
        const float Angle = Random.FRandRange(-PI,PI);
        FVector Point = Origin + FVector(FMath::Cos(Angle), FMath::Sin(Angle),0)*Random.FRandRange(1170,2120);
        if (Wave == 1 && Attempt == 0)
        {
            const FVector Entry[] = {{480,0,0},{800,580,0},{650,-590,0},{-1060,-1520,0},{-1040,1650,0}};
            const int32 Index = Rules->FirstWaveSize - Remaining;
            if (Index >= 0 && Index < UE_ARRAY_COUNT(Entry)) Point = Entry[Index];
        }
        Point.Z = 20;
        FNavLocation Spot;
        if (!Nav->ProjectPointToNavigation(Point,Spot,FVector(225,225,120))) continue;
        if (FMath::Abs(Spot.Location.Z) > 40 || FVector::Dist2D(Spot.Location,Origin) < 910) continue;
        const FVector SpawnPoint(Spot.Location.X, Spot.Location.Y, 101);
        if (Enemies.ContainsByPredicate([&](const AGraveWalker* Z)
            { return Z && FVector::Dist2D(Z->GetActorLocation(),SpawnPoint) < 155; })) continue;
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
        const FRotator Facing(0,(Origin - SpawnPoint).Rotation().Yaw,0);
        if (auto* Zombie = GetWorld()->SpawnActor<AGraveWalker>(AGraveWalker::StaticClass(),SpawnPoint,Facing,Params))
        {
            Enemies.Add(Zombie);
            AMagicLight::Create(Zombie,EMagic::Arrival,SpawnPoint-FVector(0,0,95),FVector::UpVector,.94f,83);
            Remaining--;
            SpawnDelay = FMath::Max(.33f, 1.13f - Wave*.085f);
            return;
        }
    }
}

void AAshGame::Tick(float DT)
{
    Super::Tick(DT);
    PhaseTime += DT;
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(),TEXT("MVZVerify"))) VerifyVigil(this, DT);
    if (FParse::Param(FCommandLine::Get(),TEXT("MVZGallery"))) CaptureVigil(this, DT);
    if (FParse::Param(FCommandLine::Get(),TEXT("MVZHorizonDemo"))) CaptureHorizon(this, DT);
#endif
    BannerTime -= DT;
    AwardTime -= DT;
    if (!IsLive() || !Mage) return;
    const bool bWasInShot = Horizon->InShot();
    Horizon->Advance(DT);
    if (Horizon->InShot()) return;
    if (bWasInShot) CaptureGameplayMouse();
    Survival += DT;
    if ((ComboTime -= DT) <= 0) Combo = 0;
    if (!Horizon->IsOpen() && Remaining > 0 && Enemies.Num() < 15 && (SpawnDelay -= DT) <= 0)
    {
        SpawnDelay = .17f;
        SpawnWaveMember();
    }
    if (Enemies.IsEmpty() && Horizon->IsOpen()) Horizon->Close();
    if (Remaining == 0 && Enemies.IsEmpty())
    {
        Phase = ERound::Intermission;
        PhaseTime = 0;
        Score += 100*Wave;
        Combo = 0;
        FMVZAudio::SetIntensity(this,0);
        FMVZAudio::UI(this,TEXT("Ready"));
    }
}

void AAshGame::AwardHit(int32 Amount)
{
    if (!IsLive()) return;
    Score += Amount;
    LastAward = Amount;
    AwardTime = .8f;
    Mage->HitFlash = .21f;
}

void AAshGame::Killed(AGraveWalker* Victim, bool bConsumed)
{
    if (!IsLive() || Enemies.RemoveSingleSwap(Victim) == 0) return;
    Kills++;
    if (!bConsumed) Mage->StarCharge = FMath::Min(Mage->StarCost(), Mage->StarCharge + 1);
    if (Mage->HeartLevel >= 3) Mage->Health = FMath::Min(Mage->MaxHealth,Mage->Health+3);
    Combo = FMath::Min(5,Combo + 1);
    ComboTime = 3.f;
    AwardHit(100 + (Combo-1)*25);
}

void AAshGame::ChooseBlessing(int32 Number)
{
    if (Phase != ERound::Intermission || PhaseTime < .45f || Number < 1 || Number > 4) return;
    if (Number == 4 && Mage->StarLevel >= 3) { FMVZAudio::UI(this,TEXT("Denied")); return; }
    Mage->ApplyBlessing(Number);
    FMVZAudio::UI(this,TEXT("Menu"));
    NextWave();
}

void AAshGame::EndRun()
{
    if (!IsLive()) return;
    Phase = ERound::Defeat;
    Horizon->Close();
    PhaseTime = 0;
    for (AGraveWalker* Zombie : Enemies) if (Zombie) Zombie->Halt();
    FMVZAudio::SetIntensity(this,0);
    FMVZAudio::UI(this,TEXT("Defeat"));
    bNewRecord = Score > BestScore;
    if (bNewRecord) BestScore = Score;
    if (bNewRecord && !FParse::Param(FCommandLine::Get(),TEXT("MVZVerify")) &&
        !FParse::Param(FCommandLine::Get(),TEXT("MVZGallery")) && !FParse::Param(FCommandLine::Get(),TEXT("MVZHorizonDemo")))
    {
        auto* Record = CastChecked<UArenaRecord>(UGameplayStatics::CreateSaveGameObject(UArenaRecord::StaticClass()));
        Record->BestScore = Score;
        UGameplayStatics::SaveGameToSlot(Record,TEXT("Vigil"),0);
    }
}
