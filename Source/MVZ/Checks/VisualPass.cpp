#include "Checks/VisualPass.h"

#if !UE_BUILD_SHIPPING
#include "Game/AshGame.h"
#include "Game/AshMage.h"
#include "Undead/GraveWalker.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Containers/Ticker.h"
#include "Kismet/GameplayStatics.h"
#include "AudioMixerBlueprintLibrary.h"
#include "UnrealClient.h"
#include "Engine/World.h"

namespace VigilReview
{
    static void Frame(const TCHAR* Name)
    {
        const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots") / (FString(Name)+TEXT(".png")));
        FScreenshotRequest::RequestScreenshot(Path,true,false,false,FIntRect(),true);
        UE_LOG(LogTemp, Display, TEXT("MVZ_FRAME %s"), *Path);
    }
}

// Deterministic short visual review of actual gameplay with the game viewport and Slate HUD.
void CaptureVigil(AAshGame* Game, float DT)
{
    using namespace VigilReview;
    static float Time = 0;
    const float Previous = Time;
    Time += DT;
    auto At = [Previous](float Check) { return Previous < Check && Time >= Check; };
    // Optional export of the game's master bus only, for checking the mix outside the editor.
    static const bool MixCheck = FParse::Param(FCommandLine::Get(),TEXT("MVZCheckMix"));
    if (MixCheck && At(.15f)) UAudioMixerBlueprintLibrary::StartRecordingOutput(Game,25.f);
    if (MixCheck && At(16.7f))
        UAudioMixerBlueprintLibrary::StopRecordingOutput(Game,EAudioRecordingExportType::WavFile,
            TEXT("VigilMix"),FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Checks")));
    AAshMage* Mage = Game->Mage;
    if (At(19.f)) { FPlatformMisc::RequestExit(false,TEXT("MVZ visual pass finished")); return; }
    if (!Mage || !Mage->GetController()) return;
    auto* PC = CastChecked<APlayerController>(Mage->GetController());
    auto Key = [PC](const FKey& Button, bool bDown)
    {
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Button,
            bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f,false,FPlatformTime::Cycles64()));
    };
    if (At(2.6f)) Frame(TEXT("Title"));
    if (At(3.2f))
    {
        Key(EKeys::Enter,true);
        Mage->GetController()->SetControlRotation(FRotator(-6,0,0));
    }
    if (At(3.3f)) Key(EKeys::Enter,false);
    if (At(3.45f)) Mage->GetController()->SetControlRotation(FRotator(-5,0,0));
    if (At(5.5f)) Frame(TEXT("Nave"));
    if (Time>5.6f && Time<7.8f && !Game->Enemies.IsEmpty())
    {
        const FVector ToEnemy = Game->Enemies[0]->GetActorLocation() - Mage->Camera->GetComponentLocation();
        Mage->GetController()->SetControlRotation(ToEnemy.Rotation());
    }
    if (At(6.65f)) Key(EKeys::RightMouseButton,true);
    if (At(6.74f)) Key(EKeys::RightMouseButton,false);
    if (At(7.5f)) Frame(TEXT("Frost"));
    if (At(8.15f)) Key(EKeys::LeftMouseButton,true);
    if (At(8.22f)) Key(EKeys::LeftMouseButton,false);
    if (At(8.61f)) Frame(TEXT("Fireball"));
    if (At(8.94f)) Frame(TEXT("Impact"));
    if (At(9.85f))
    {
        UE_LOG(LogTemp, Display, TEXT("MVZ_INPUT wave=%d kills=%d points=%d iceCD=%.2f"),Game->Wave,Game->Kills,Game->Score,Mage->IceCD);
        const auto Survivors = Game->Enemies;
        for (AGraveWalker* Zombie : Survivors) Zombie->Scorch(100,true);
    }
    if (At(11.25f)) Frame(TEXT("Blessing"));
    const FKey Gift = FParse::Param(FCommandLine::Get(),TEXT("MVZStarGift")) ? EKeys::Four : EKeys::Two;
    if (At(11.5f)) Key(Gift,true);
    if (At(11.6f)) Key(Gift,false);
    if (At(11.7f)) { Key(EKeys::D,true); Key(EKeys::LeftShift,true); }
    if (At(12.5f))
    {
        UE_LOG(LogTemp, Display, TEXT("MVZ_INPUT wave=%d speed=%.1f flame=%d"),Game->Wave,Mage->GetVelocity().Size2D(),Mage->FlameLevel);
        UE_LOG(LogTemp, Display, TEXT("MVZ_INPUT stars=%d cost=%d charge=%d"),Mage->StarLevel,Mage->StarCost(),Mage->StarCharge);
        Key(EKeys::D,false); Key(EKeys::LeftShift,false); Key(EKeys::SpaceBar,true);
    }
    if (At(12.75f))
    {
        UE_LOG(LogTemp,Display,TEXT("MVZ_INPUT jumpZ=%.1f"),Mage->GetActorLocation().Z);
        Key(EKeys::SpaceBar,false);
    }
    if (At(13.9f)) Mage->ReceiveClaw(200,Mage->GetActorLocation()+FVector(100,0,0));
    if (At(15.15f)) Frame(TEXT("Fall"));
    if (At(16.9f)) Frame(TEXT("Defeat"));
    if (At(17.2f)) Key(EKeys::R,true);
    if (At(18.5f))
    {
        UE_LOG(LogTemp,Display,TEXT("MVZ_INPUT restart=%d"),Game->Phase==ERound::Title && Mage->IsAlive() && !Game->Wave);
        if (Game->GetWorld()->WorldType != EWorldType::Game || !FParse::Param(FCommandLine::Get(),TEXT("MVZCheckPause"))) return;
        Key(EKeys::Enter,true);
        Key(EKeys::Enter,false);
        Key(EKeys::Escape,true);
        Key(EKeys::Escape,false);
        // The game clock stops on pause. Probe the actual input bindings on the engine clock.
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
            [Key, Player=TWeakObjectPtr<APlayerController>(PC), Step=0](float) mutable
            {
                if (!Player.IsValid() || Step >= 4)
                {
                    UE_LOG(LogTemp,Error,TEXT("MVZ_INPUT pause check timed out"));
                    FPlatformMisc::RequestExit(false,TEXT("MVZ pause test timeout"));
                    return false;
                }
                const bool Paused = UGameplayStatics::IsGamePaused(Player.Get());
                UE_LOG(LogTemp,Display,TEXT("MVZ_INPUT pauseStep=%d paused=%d"),Step,Paused);
                if (Step == 0) Frame(TEXT("Pause"));
                if (Step == 1) { Key(EKeys::P,true); Key(EKeys::P,false); }
                if (Step == 2) { Key(EKeys::Escape,true); Key(EKeys::Escape,false); }
                if (Step == 3 && Paused) Key(EKeys::Q,true);
                ++Step;
                return true;
            }),.2f);
    }
}
#endif
