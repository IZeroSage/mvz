#include "Checks/HorizonDemo.h"

#if !UE_BUILD_SHIPPING
#include "Game/AshGame.h"
#include "Game/AshMage.h"
#include "Spells/StarHorizon.h"
#include "Undead/GraveWalker.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

namespace HorizonReview
{
    static AGraveWalker* Nearest(AAshGame* Game, const AGraveWalker* Exclude)
    {
        const FVector Origin = Game->Mage->GetActorLocation();
        double Best = TNumericLimits<double>::Max();
        AGraveWalker* Result = nullptr;
        for (AGraveWalker* Z : Game->Enemies)
        {
            if (!IsValid(Z) || Z->IsDead() || Z == Exclude || !Z->HasSight(Game->Mage)) continue;
            const double Distance = FVector::DistSquared2D(Origin, Z->GetActorLocation());
            if (Distance < Best)
            {
                Result = Z;
                Best = Distance;
            }
        }
        return Result;
    }

    static void Frame(const FString& Name)
    {
        const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots") / Name);
        FScreenshotRequest::RequestScreenshot(Path, true, false, false, FIntRect(), true);
    }
}

// Real inputs and camera steering only. No teleports, artificial kills or changes to timers.
void CaptureHorizon(AAshGame* Game, float DT)
{
    static const bool Movie = FParse::Param(FCommandLine::Get(), TEXT("MVZMovie"));
    static const bool Mix = FParse::Param(FCommandLine::Get(), TEXT("MVZCheckMix"));
    static double Clock = 0;
    static int32 Frames = 0, Errors = 0, EnemiesAtCast = 0;
    static float FrozenTime = 0;
    static TArray<TWeakObjectPtr<AGraveWalker>> Victims;
    static TWeakObjectPtr<AGraveWalker> Target;
    static const bool Intervene = FParse::Param(FCommandLine::Get(),TEXT("MVZManualStar"));
    constexpr double Start = 4.65;
    const double Before = Clock;
    Clock += DT;
    auto At = [Before](double T) { return Before + .00001 < T && Clock + .00001 >= T; };
    auto Test = [](bool bPass, const TCHAR* Label)
    {
        if (!bPass) ++Errors;
        UE_LOG(LogTemp, Display, TEXT("MVZ_HORIZON %s t=%.3f %s"), bPass ? TEXT("OK") : TEXT("FAIL"), Clock, Label);
    };

    if (At(1.0))
    {
        if (Movie) IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir() / TEXT("Screenshots/Horizon")), true);
        if (Mix) UAudioMixerBlueprintLibrary::StartRecordingOutput(Game, 20.f);
    }
    if (Mix && At(19.99))
    {
        UAudioMixerBlueprintLibrary::StopRecordingOutput(Game, EAudioRecordingExportType::WavFile,
            TEXT("HorizonMix"), FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Checks")));
    }
    if (At(20.3))
    {
        UE_LOG(LogTemp, Display, TEXT("MVZ_HORIZON %s errors=%d kills=%d points=%d frames=%d"),
            Errors == 0 ? TEXT("PASS") : TEXT("FAIL"), Errors, Game->Kills, Game->Score, Frames);
        FPlatformMisc::RequestExit(false, TEXT("MVZ Horizon demonstration complete"));
        return;
    }
    if (Movie && Clock + .00001 >= 1. && Clock < 20.3)
    {
        HorizonReview::Frame(FString::Printf(TEXT("Horizon/Shot%05d.png"), Frames++));
    }
    else if (!Movie && !Mix)
    {
        for (int32 Mark : {40, 118, 167, 229, 265, 300, 322, 376, 444, 548, 619, 665, 733, 793, 829, 849, 882, 954, 1060, 1150, 1253, 1345})
        {
            if (!At(Start + Mark*.01)) continue;
            const FString File = FString::Printf(TEXT("Horizon_%03d.png"), Mark);
            HorizonReview::Frame(File);
            UE_LOG(LogTemp, Display, TEXT("MVZ_HORIZON frame %s"), *File);
            ++Frames;
        }
    }

    AAshMage* Mage = Game->Mage;
    AStarHorizon* Scope = Game->Horizon;
    APlayerController* PC = Mage ? Cast<APlayerController>(Mage->GetController()) : nullptr;
    if (!PC || !Scope)
    {
        if (At(.25) || At(Start)) Test(false, TEXT("missing controller or horizon actor"));
        return;
    }
    auto Key = [PC](const FKey& Button, bool bDown)
    {
        PC->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), Button,
            bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
    };
    if (At(.25)) Key(EKeys::Enter, true);
    if (At(.35)) Key(EKeys::Enter, false);
    if (Clock >= .25 && Clock < .6) PC->SetControlRotation(FRotator(-5, 0, 0));
    if (At(Start))
    {
        // A live audio capture can start the shot before the final spawn, especially
        // on the first launch. The fixed 30 fps movie still requires all five.
        EnemiesAtCast = Game->Enemies.Num();
        const bool FullWave = EnemiesAtCast == 5;
        const bool LiveCapture = !FApp::UseFixedTimeStep() && !Movie && EnemiesAtCast == 4;
        UE_LOG(LogTemp, Display, TEXT("MVZ_HORIZON start enemies=%d charge=%d"), EnemiesAtCast, Mage->StarCharge);
        Test(Game->IsLive() && Game->Wave == 1 && (FullWave || LiveCapture) && Mage->StarCharge == 8,
             TEXT("wave and initial charge"));
        Key(EKeys::E, true);
    }
    if (At(Start+.10)) Key(EKeys::E, false);
    auto Stopped = [Game]()
    {
        if (Game->Enemies.IsEmpty()) return false;
        for (const AGraveWalker* Z : Game->Enemies)
            if (!IsValid(Z) || !Z->bSuspended || Z->GetVelocity().SizeSquared() > 1.) return false;
        return true;
    };
    if (At(Start+.42))
    {
        Test(Scope->IsOpen() && Scope->InShot() && Mage->StarCharge == 0 && Stopped(), TEXT("activation suspends enemies"));
        // The controller processes E on its next input tick. In real time the
        // fifth zombie can spawn between the key press and the actual cast.
        // Snapshot the frozen set before any enemy can be consumed.
        const int32 Count = Game->Enemies.Num();
        Test(Count == EnemiesAtCast || (EnemiesAtCast == 4 && Count == 5),
            TEXT("the complete wave at activation is suspended"));
        EnemiesAtCast = Count;
        for (AGraveWalker* Z : Game->Enemies) Victims.Add(Z);
        FrozenTime = Game->Survival;
        Key(EKeys::RightMouseButton, true);
    }
    if (At(Start+.54)) Key(EKeys::RightMouseButton, false);
    if (At(Start+2.9))
    {
        Test(Scope->InShot() && Scope->Age > 2.5f && Scope->Age < AStarHorizon::ReturnTime && Stopped(), TEXT("cinematic duration"));
        Test(Mage->IceCD <= 0 && Mage->FireCD <= 0 && Mage->CastLength <= 0, TEXT("cast blocked during cinematic"));
        Test(FMath::IsNearlyEqual(FrozenTime, Game->Survival, .03f), TEXT("survival clock suspended"));
    }
    if (At(Start+6.62))
    {
        Test(Scope->InShot() && Stopped() && FMath::IsNearlyEqual(FrozenTime, Game->Survival, .03f),
             TEXT("second incantation still freezes enemies and clock"));
    }
    if (At(Start+8.41))
    {
        bool Burning = false;
        for (AGraveWalker* Z : Game->Enemies)
            Burning |= Z->Consumed > .1f && Z->Consumed < .9f;
        Test(Burning && Scope->InShot() && Stopped(), TEXT("erosion advances on the frozen witness"));
    }
    // Inject real axis events before the scripted aim starts. Do not rely on
    // SetControlRotation to prove that the mouse regained control.
    static FRotator AfterCut;
    if (Intervene && At(Start+9.39))
    {
        AfterCut = Mage->Camera->GetComponentRotation();
        const auto Device = FInputDeviceId::CreateFromInternalId(0);
        PC->InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::MouseX, 30.f, DT, 1, FPlatformTime::Cycles64()));
        PC->InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::MouseY, 20.f, DT, 1, FPlatformTime::Cycles64()));
    }
    if (At(Start+9.58))
    {
        Test(Scope->IsOpen() && !Scope->InShot() && Stopped() && Game->Survival > FrozenTime,
             TEXT("control and survival clock restored while enemies stay suspended"));
        Test(Game->Kills==1 && Mage->StarCharge==0,TEXT("witness consumed once without self-recharging"));
        if (Intervene)
        {
            FRotator Change = (Mage->Camera->GetComponentRotation()-AfterCut).GetNormalized();
            Test(Change.Yaw > .5 && Change.Pitch > .5, TEXT("mouse turns the shoulder camera after the cinematic"));
            Target = HorizonReview::Nearest(Game, nullptr);
        }
    }
    if (Intervene && Target.IsValid() && !Target->IsDead())
    {
        FVector Heading = Target->GetActorLocation()+FVector(0,0,13)-Mage->Camera->GetComponentLocation();
        PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(),Heading.Rotation(),DT,12.f));
    }
    if (Intervene && At(Start+10.06)) Key(EKeys::LeftMouseButton,true);
    if (Intervene && At(Start+10.16)) Key(EKeys::LeftMouseButton,false);
    if (!Intervene && Clock > Start+9.35 && Clock < Start+12.9)
    {
        float Pan = FMath::SmoothStep(9.35f,11.02f,float(Clock-Start));
        PC->SetControlRotation(FRotator(-5.f,9.f*Pan,0.f));
    }
    if (At(Start+10.98))
    {
        Test(Stopped() && Scope->IsOpen(),TEXT("no motion or claw attacks while burning"));
        if (Intervene) Test(Mage->StarCharge==1 && Game->Kills==2,TEXT("manual fire earns a charge during erosion"));
    }
    if (At(Start+13.55))
    {
        bool Cleared = true;
        for (auto& V : Victims) Cleared &= !V.IsValid() || V->IsDead();
        Test(Cleared && Game->Kills == EnemiesAtCast && Game->Score >= 100*EnemiesAtCast,
             TEXT("all captured enemies consumed exactly once, with points"));
        Test(!Scope->IsOpen() && !Scope->InShot() && Mage->StarCharge == (Intervene ? 1 : 0),
             TEXT("dome cleared and charge accounting correct"));
        Test(Mage->Health == Mage->MaxHealth && !Mage->GetMesh()->bHiddenInGame,TEXT("mage restored without taking damage"));
        if (Game->Phase == ERound::Intermission) { Key(EKeys::Four,true); Key(EKeys::Four,false); }
    }
    if (At(Start+14.76) && EnemiesAtCast==5)
        Test(Game->IsLive() && Game->Wave==2 && Mage->StarCost()==7 && !Game->Enemies.IsEmpty() &&
             !Game->Enemies[0]->bSuspended, TEXT("new unmarked wave and functional reward choice"));
}
#endif
