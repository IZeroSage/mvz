#include "Checks/VerifyVigil.h"

#if !UE_BUILD_SHIPPING

#include "MVZ.h"
#include "Engine/World.h"
#include "Game/AshGame.h"
#include "Game/AshMage.h"
#include "Undead/GraveWalker.h"
#include "Animation/MVZAnimation.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "NavMesh/RecastNavMesh.h"
#include "World/MVZSanctuary.h"
#include "EngineUtils.h"
#include "Components/InstancedStaticMeshComponent.h"

namespace VigilChecks
{
    enum class EStage : uint8
    {
        Title, Look, Spawn, Detect, Howl, Charge, Frost, Recover, Aim, Fire, Blast,
        Reward, NextWave, Melee, Defeat, Done
    };

    // The test runs once in its own process. It leaves movement, perception, spells,
    // timers and actual collisions to the game, only controlling the encounter layout.
    struct FRun
    {
        EStage Stage = EStage::Title;
        const TCHAR* WaitingFor = TEXT("title and navigable player start");
        double Started = FPlatformTime::Seconds();
        float Elapsed = 0.f;
        float Total = 0.f;
        float InitialHealth = 0.f;
        FRotator LookStart = FRotator::ZeroRotator;
        FRotator CameraStart = FRotator::ZeroRotator;
        int32 ScoreBeforeReward = 0;
        bool bWalked = false;
        bool bOpened = false;
        bool bHit = false;
        bool bClosed = false;
        TWeakObjectPtr<AGraveWalker> Lead, NearWitness, FarWitness, Wounded, Rear, Attacker;

        void Next(EStage Step, const TCHAR* Description)
        {
            UE_LOG(LogMVZ, Display, TEXT("MVZ_VERIFY ok %.2f s | %s"), Total, WaitingFor);
            WaitingFor = Description;
            Stage = Step;
            Elapsed = 0.f;
        }

        void Fail(AAshGame* Game, const TCHAR* Problem)
        {
            UE_LOG(LogMVZ, Error, TEXT("MVZ_VERIFY FAIL %.2f s | %s | %s | wave=%d alive=%d hp=%.1f score=%d"),
                Total, WaitingFor, Problem, Game->Wave, Game->Enemies.Num(),
                Game->Mage ? Game->Mage->Health : -1.f, Game->Score);
            for (const AGraveWalker* Z : Game->Enemies)
            {
                if (!IsValid(Z)) continue;
                UE_LOG(LogMVZ, Display, TEXT("MVZ_VERIFY %s %s speed=%.0f action=%d hp=%.1f stun=%.2f strike=%.2f claw=%s"),
                    *Z->GetName(), *Z->GetActorLocation().ToString(), Z->GetVelocity().Size2D(), int32(Z->Current),
                    Z->Health, Z->Stun, Z->StrikeTime, *Z->Claw->GetComponentLocation().ToString());
            }
            Stage = EStage::Done;
            FPlatformMisc::RequestExitWithStatus(false, 1, TEXT("MVZ verification failure"));
        }

        static void Place(AGraveWalker* Z, const AAshMage* Mage, double X, double Y)
        {
            const FVector Origin = Mage->GetActorLocation();
            const FVector Spot(Origin.X+X, Origin.Y+Y, Z->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.1);
            Z->Halt();
            Z->SetActorLocationAndRotation(Spot, FRotator(0, (Origin-Spot).Rotation().Yaw, 0), false,
                nullptr, ETeleportType::TeleportPhysics);
        }

        static void AimAt(AAshMage* Mage, const AGraveWalker* Target)
        {
            const FVector Eye = Mage->Camera->GetComponentLocation();
            Mage->GetController()->SetControlRotation((Target->GetActorLocation()-Eye).Rotation());
        }

        void Tick(AAshGame* Game, float DT)
        {
            if (Stage == EStage::Done) return;
            Elapsed += DT;
            Total += DT;
            if (Elapsed > 14.f || Total > 55.f || FPlatformTime::Seconds()-Started > 100.)
                return Fail(Game, TEXT("timeout"));
            AAshMage* Mage = Game->Mage;
            ARitualRules* Rules = Game->Rules;
            if (!IsValid(Mage) || !IsValid(Rules) || !Mage->GetController())
            {
                if (Stage == EStage::Title) return;
                return Fail(Game, TEXT("missing mage, controller or rules"));
            }
            if (Stage >= EStage::Detect && Stage <= EStage::Blast &&
                (!Lead.IsValid() || !NearWitness.IsValid() || !FarWitness.IsValid() || !Wounded.IsValid() || !Rear.IsValid()))
                return Fail(Game, TEXT("lost a test actor"));
            if (Stage < EStage::Melee && !Mage->IsAlive()) return Fail(Game, TEXT("premature player death"));

            switch (Stage)
            {
            case EStage::Title:
            {
                if (Elapsed < .3f) break;
                if (Game->Phase != ERound::Title || !Game->Enemies.IsEmpty() || Game->Score != 0)
                    return Fail(Game, TEXT("unexpected initial game state"));
                FNavLocation Start;
                auto* Nav = UNavigationSystemV1::GetCurrent(Game->GetWorld());
                if (Elapsed >= 2 && Elapsed-DT<2)
                {
                    auto* Data = Nav ? Cast<ARecastNavMesh>(Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate)) : nullptr;
                    UE_LOG(LogMVZ, Display, TEXT("MVZ_NAV player=%s, nav=%s, generation=%d, tiles=%d, bounds=%s"),
                        *Mage->GetActorLocation().ToString(),*GetNameSafe(Data),Data ? (int)Data->GetRuntimeGenerationMode() : -1,
                        Data ? Data->GetNavMeshTilesCount() : -1,Data ? *Data->GetNavMeshBounds().ToString() : TEXT("none"));
                    for (TActorIterator<AMVZSanctuary> It(Game->GetWorld());It;++It)
                    {
                        TInlineComponentArray<UInstancedStaticMeshComponent*> Meshes(*It);
                        for (auto* C : Meshes) if (C->IsCollisionEnabled() || C->CanEverAffectNavigation())
                            UE_LOG(LogMVZ,Display,TEXT("MVZ_NAV %s instances %d navigable=%d bounds=%s"),
                                *C->GetName(), C->GetInstanceCount(),C->CanEverAffectNavigation(),*C->Bounds.GetBox().ToString());
                    }
                }
                if (!Nav || !Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate) ||
                    !Nav->ProjectPointToNavigation(Mage->GetActorLocation(), Start, FVector(80,80,170))) break;
                // A tomb centred at (845,1160) must force a bend, but leave a path on either side.
                const FVector West(475,1160,44), East(1215,1160,44);
                if (!Game->GetWorld()->LineTraceTestByChannel(West,East,ECC_Visibility))
                    return Fail(Game,TEXT("missing collision on east tomb"));
                const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(Game,West,East);
                if (!Path || !Path->IsValid() || Path->IsPartial() || Path->PathPoints.Num()<3)
                {
                    WaitingFor = TEXT("navigable route around east tomb");
                    break;
                }
                if (!Cast<UMVZAnimInstance>(Mage->GetMesh()->GetAnimInstance()))
                    return Fail(Game, TEXT("missing hero animation blueprint"));
                Rules->DetectionRadius = 0;
                Rules->RoarRadius = 710;
                Rules->FirstWaveSize = 5;
                Rules->FreezeSeconds = 1.55f;
                Game->StartRun();
                if (Game->Wave != 1 || !Game->IsLive()) return Fail(Game, TEXT("run did not start"));
                Next(EStage::Look, TEXT("relative mouse input rotates both the controller and shoulder camera"));
                break;
            }
            case EStage::Look:
            {
                auto* PC = Cast<APlayerController>(Mage->GetController());
                if (!PC || PC->bShowMouseCursor || PC->IsLookInputIgnored())
                    return Fail(Game, TEXT("look unavailable at start of play"));
                if (Elapsed >= .1f && Elapsed-DT < .1f)
                {
#if PLATFORM_MAC
                    const IConsoleVariable* Mode = IConsoleManager::Get().FindConsoleVariable(TEXT("Slate.MacUseNewMouseControllerMovement"));
                    if (Mode && Mode->GetInt() != 0) return Fail(Game, TEXT("AppKit mouse setting missing"));
#endif
                    LookStart = PC->GetControlRotation();
                    CameraStart = Mage->Camera->GetComponentRotation();
                    // Send the relative samples the viewport normally forwards, with no mouse button held.
                    const auto Device = FInputDeviceId::CreateFromInternalId(0);
                    PC->InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::MouseX, 36.f, DT, 1, FPlatformTime::Cycles64()));
                    PC->InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::MouseY, 20.f, DT, 1, FPlatformTime::Cycles64()));
                }
                if (Elapsed < .24f) break;
                const FRotator Turn = (PC->GetControlRotation()-LookStart).GetNormalized();
                const FRotator View = (Mage->Camera->GetComponentRotation()-CameraStart).GetNormalized();
                UE_LOG(LogMVZ, Display, TEXT("MVZ_LOOK wave=%d yaw=%.2f pitch=%.2f camera yaw=%.2f pitch=%.2f"),
                    Game->Wave, Turn.Yaw, Turn.Pitch, View.Yaw, View.Pitch);
                if (Turn.Yaw < .5 || Turn.Pitch < .5 || View.Yaw < .5 || View.Pitch < .5)
                    return Fail(Game, TEXT("relative mouse movement failed to turn the view"));
                if (Game->Wave == 1) Next(EStage::Spawn, TEXT("five idle enemies on navmesh with live behavior trees and ABPs"));
                else Next(EStage::NextWave, TEXT("second wave and isolated attacker"));
                break;
            }
            case EStage::Spawn:
            {
                if (Game->Enemies.Num() != 5) break;
                for (AGraveWalker* Z : Game->Enemies)
                {
                    if (!IsValid(Z) || Z->bEngaged || Z->Current != EGraveAction::Idle || Z->GetVelocity().Size2D() > 5)
                        return Fail(Game, TEXT("enemy did not stay idle at zero detection radius"));
                    if (!Cast<UMVZAnimInstance>(Z->GetMesh()->GetAnimInstance()))
                        return Fail(Game, TEXT("missing zombie animation blueprint"));
                    auto* Brain = Z->GetController() ? Z->GetController()->FindComponentByClass<UBehaviorTreeComponent>() : nullptr;
                    if (!Brain || !Brain->IsRunning()) return Fail(Game, TEXT("missing or inactive behavior tree"));
                }
                Lead = Game->Enemies[0].Get();
                NearWitness = Game->Enemies[1].Get();
                FarWitness = Game->Enemies[2].Get();
                Wounded = Game->Enemies[3].Get();
                Rear = Game->Enemies[4].Get();
                // Only the lead starts within detection. The other four are moved into
                // position after first contact so the test is independent of spawn RNG.
                Place(Lead.Get(), Mage, 1010, 0);
                Place(NearWitness.Get(), Mage, 1480, -180);
                Place(FarWitness.Get(), Mage, 1480, 430);
                Place(Wounded.Get(), Mage, 1480, 180);
                Place(Rear.Get(), Mage, 1480, -430);
                Rules->DetectionRadius = 1080;
                Next(EStage::Detect, TEXT("custom detection radius, navigation and walking"));
                break;
            }
            case EStage::Detect:
                if (Lead->bEngaged && Lead->Current == EGraveAction::Stalk && Lead->GetVelocity().Size2D() > 40)
                {
                    bWalked = true;
                    Rules->DetectionRadius = 0;
                    Place(Rear.Get(), Mage, -240, 230);
                    Place(FarWitness.Get(), Mage, 130, 490);
                    Next(EStage::Howl, TEXT("pre-sprint roar stops movement"));
                }
                break;
            case EStage::Howl:
                if (Lead->bRoared && Lead->RoarTime > 0)
                {
                    if (!bWalked || Lead->bEnraged || Lead->GetVelocity().Size2D() > 8)
                        return Fail(Game, TEXT("invalid roar transition"));
                    Next(EStage::Charge, TEXT("sprint after roar and frost wind-up"));
                }
                break;
            case EStage::Charge:
                AimAt(Mage, Lead.Get());
                if (Lead->RoarTime <= 0 && Lead->bEnraged && Lead->Current == EGraveAction::Sprint &&
                    Lead->GetVelocity().Size2D() > Rules->WalkSpeed + 30.f)
                {
                    Mage->Cast(true);
                    if (Mage->bReleased || !Mage->bFrostCast || Lead->Stun > 0)
                        return Fail(Game, TEXT("frost missing wind-up or applied on input"));
                    Next(EStage::Frost, TEXT("frontal frost release, rear and side exclusion, sprint cancelled"));
                }
                break;
            case EStage::Frost:
                if (Lead->Stun > 0)
                {
                    if (!Mage->bReleased || !Lead->bChilled || Lead->bEnraged || Rear->bChilled ||
                        FarWitness->bChilled || Lead->GetVelocity().Size2D() > 8 || Game->Score <= 0)
                        return Fail(Game, TEXT("bad frost hit, exclusions or score"));
                    Next(EStage::Recover, TEXT("frozen interval followed by slow pursuit"));
                }
                else if (Elapsed > 2.f) return Fail(Game, TEXT("frost missed the charging target"));
                break;
            case EStage::Recover:
                if (Lead->Stun > 0 && Lead->GetVelocity().Size2D() > 8)
                    return Fail(Game, TEXT("frozen enemy moved"));
                if (Lead->Stun <= 0 && Lead->GetVelocity().Size2D() > 25)
                {
                    if (Elapsed < Rules->FreezeSeconds - .2f || !Lead->bChilled || Lead->bEnraged ||
                        Lead->GetCharacterMovement()->MaxWalkSpeed >= Rules->WalkSpeed)
                        return Fail(Game, TEXT("incorrect thaw time or speed"));
                    Place(Lead.Get(), Mage, 635, 0);
                    Place(NearWitness.Get(), Mage, 575, -145);
                    Place(FarWitness.Get(), Mage, 575, 320);
                    Place(Wounded.Get(), Mage, 575, 150);
                    Wounded->Health = 1.f;
                    Next(EStage::Aim, TEXT("fire wind-up without premature hit"));
                }
                break;
            case EStage::Aim:
                AimAt(Mage, Lead.Get());
                if (Elapsed > .28f)
                {
                    Mage->Cast(false);
                    if (Mage->bReleased || Mage->bFrostCast || Lead->IsDead() || Game->Kills != 0)
                        return Fail(Game, TEXT("fire missing wind-up or applied on input"));
                    Next(EStage::Fire, TEXT("projectile, direct death and nonlethal splash with falloff"));
                }
                break;
            case EStage::Fire:
                if (!Lead->IsDead()) AimAt(Mage, Lead.Get());
                if (Game->Kills > 0)
                {
                    if (!Mage->bReleased || Game->Kills != 1 || !Lead->IsDead() || Game->Enemies.Num() != 4 ||
                        Lead->GetCapsuleComponent()->IsCollisionEnabled() || Lead->GetCharacterMovement()->MovementMode != MOVE_None)
                        return Fail(Game, TEXT("invalid lethal direct hit or corpse"));
                    if (NearWitness->Health >= FarWitness->Health || FarWitness->Health >= 100 ||
                        Wounded->Health != 1.f || !Wounded->bEnraged || Rear->Health != 100.f ||
                        NearWitness->Stun <= 0 || !NearWitness->bEnraged || Game->Score < 100)
                        return Fail(Game, TEXT("blast falloff, survivor, unaffected witness or scoring failed"));
                    Next(EStage::Blast, TEXT("post-blast rush outside detection range"));
                }
                else if (Elapsed > 2.8f) return Fail(Game, TEXT("fire projectile missed target"));
                break;
            case EStage::Blast:
                if (NearWitness->Current == EGraveAction::Sprint && NearWitness->GetVelocity().Size2D() > Rules->WalkSpeed)
                {
                    if (Elapsed < .6f || Lead->GetVelocity().Size2D() > 1 || Rules->DetectionRadius != 0)
                        return Fail(Game, TEXT("early rush, corpse moved or test range changed"));
                    // Only the first kill is aimed by the player. Resolve the remaining
                    // wave through its normal damage path to test the reward transition.
                    const auto Survivors = Game->Enemies;
                    for (AGraveWalker* Z : Survivors) Z->Scorch(100.f, true);
                    if (!Game->Enemies.IsEmpty() || Game->Kills != 5)
                        return Fail(Game, TEXT("wave did not clear"));
                    ScoreBeforeReward = Game->Score;
                    Next(EStage::Reward, TEXT("wave reward, blessing and next wave"));
                }
                break;
            case EStage::Reward:
                if (Game->Phase == ERound::Intermission && Game->PhaseTime > .5f)
                {
                    if (Game->Score <= ScoreBeforeReward || Game->Survival <= 0)
                        return Fail(Game, TEXT("missing wave reward or survival time"));
                    Rules->FirstWaveSize = 1;
                    Game->ChooseBlessing(1);
                    if (!Game->IsLive() || Game->Wave != 2 || Mage->FlameLevel + Mage->HeartLevel + Mage->IceLevel != 1)
                        return Fail(Game, TEXT("blessing not applied"));
                    // Exercise the milestones in this test world before the final two claw hits.
                    Mage->StarCharge = 0;
                    for (int32 Rank=1; Rank<=3; ++Rank)
                    {
                        if (Rank>1) Mage->ApplyBlessing(1);
                        Mage->ApplyBlessing(2);
                        Mage->ApplyBlessing(3);
                        Mage->ApplyBlessing(4);
                        if (Mage->StarCost()!=8-Rank || Mage->StarCharge!=(Rank==3 ? 5 : 0))
                            return Fail(Game,TEXT("invalid star charge cost or level-three recharge"));
                    }
                    if (Mage->HeartLevel!=3 || Mage->FlameLevel!=3 || Mage->IceLevel!=3 ||
                        !FMath::IsNearlyEqual(Mage->FirePeriod,.64f) || !FMath::IsNearlyEqual(Mage->IcePeriod,4.15f,.01f))
                        return Fail(Game,TEXT("invalid blessing milestones"));
                    UE_LOG(LogMVZ,Display,TEXT("MVZ_VERIFY ok all four blessing paths reached level 3"));
                    Next(EStage::Look, TEXT("relative mouse input restored after choosing a blessing"));
                }
                break;
            case EStage::NextWave:
                if (!Game->Enemies.IsEmpty())
                {
                    Attacker = Game->Enemies[0].Get();
                    Place(Attacker.Get(), Mage, 100, 0);
                    Rules->DetectionRadius = 129.f;
                    Rules->ClawDamage = 16.f;
                    Mage->Health = InitialHealth = 24.f;
                    if (Attacker->Claw->IsCollisionEnabled())
                        return Fail(Game, TEXT("claw active before attack"));
                    Next(EStage::Melee, TEXT("timed physical claw sweep, one hit, closed collider, second hit"));
                }
                break;
            case EStage::Melee:
                if (!Attacker.IsValid()) return Fail(Game, TEXT("missing melee attacker"));
                if (Attacker->Claw->IsCollisionEnabled())
                {
                    if (Attacker->StrikeTime <= 0) return Fail(Game, TEXT("claw open outside strike"));
                    bOpened = true;
                }
                if (!bHit && Mage->Health < InitialHealth)
                {
                    if (!bOpened || !FMath::IsNearlyEqual(Mage->Health, InitialHealth-Rules->ClawDamage, .01f))
                        return Fail(Game, TEXT("hit did not occur in the claw collision window"));
                    bHit = true;
                }
                if (bHit && Attacker->StrikeTime <= 0 && !Attacker->Claw->IsCollisionEnabled()) bClosed = true;
                if (!Mage->IsAlive())
                {
                    if (!bHit || !bClosed || Game->Phase != ERound::Defeat)
                        return Fail(Game, TEXT("multiple hits in one swing or missing defeat"));
                    Next(EStage::Defeat, TEXT("death stops player movement and attacks"));
                }
                break;
            case EStage::Defeat:
                if (Elapsed > 1.25f)
                {
                    if (Mage->GetVelocity().Size() > 1 || Attacker->Claw->IsCollisionEnabled() ||
                        Game->Phase != ERound::Defeat || Mage->IsAlive())
                        return Fail(Game, TEXT("gameplay still active on defeat"));
                    UE_LOG(LogMVZ, Display, TEXT("MVZ_VERIFY PASS %.2f s | wave=%d kills=%d points=%d survival=%.2f"),
                        Total, Game->Wave, Game->Kills, Game->Score, Game->Survival);
                    Stage = EStage::Done;
                    FPlatformMisc::RequestExit(false, TEXT("MVZ verification complete"));
                }
                break;
            case EStage::Done: break;
            }
        }
    };
}

void VerifyVigil(AAshGame* Game, float DeltaTime)
{
    static VigilChecks::FRun Run;
    Run.Tick(Game, DeltaTime);
}
#endif
