#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/SaveGame.h"
#include "AshGame.generated.h"

class AGraveWalker;
class AAshMage;
class AStarHorizon;

// Placed in the level so the examiner can tune the encounter before pressing Play.
UCLASS()
class MVZ_API ARitualRules : public AActor
{
    GENERATED_BODY()
public:
    ARitualRules();
    UPROPERTY(EditAnywhere, Category="Undead", meta=(ClampMin="0", Units="cm"))
    float DetectionRadius = 2350;
    UPROPERTY(EditAnywhere, Category="Undead", meta=(ClampMin="0", Units="cm"))
    float RoarRadius = 825;
    UPROPERTY(EditAnywhere, Category="Undead", meta=(ClampMin="1", Units="cm/s"))
    float WalkSpeed = 125;
    UPROPERTY(EditAnywhere, Category="Undead", meta=(ClampMin="1", Units="cm/s"))
    float RunSpeed = 345;
    UPROPERTY(EditAnywhere, Category="Undead", meta=(ClampMin="1", ClampMax="100"))
    float ClawDamage = 16;
    UPROPERTY(EditAnywhere, Category="Undead", meta=(ClampMin="1", ClampMax="32"))
    int32 FirstWaveSize = 5;
    UPROPERTY(EditAnywhere, Category="Magic", meta=(ClampMin="100", Units="cm"))
    float BlastRadius = 435;
    UPROPERTY(EditAnywhere, Category="Magic", meta=(ClampMin="100", Units="cm"))
    float FrostReach = 880;
    UPROPERTY(EditAnywhere, Category="Magic", meta=(ClampMin="0.1", Units="s"))
    float FreezeSeconds = 3.2;
};

UCLASS()
class MVZ_API UArenaRecord : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) int32 BestScore = 0;
};

enum class ERound : uint8 { Title, Playing, Intermission, Defeat };

UCLASS()
class MVZ_API AAshGame : public AGameModeBase
{
    GENERATED_BODY()
public:
    AAshGame();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    void StartRun();
    void EndRun();
    void CaptureGameplayMouse();
    void ChooseBlessing(int32 Number);
    void Killed(AGraveWalker* Victim, bool bConsumed = false);
    void AwardHit(int32 Amount);
    void NextWave();
    bool IsLive() const { return Phase == ERound::Playing; }
    UPROPERTY(Transient) TObjectPtr<ARitualRules> Rules;
    UPROPERTY(Transient) TObjectPtr<AAshMage> Mage;
    UPROPERTY(Transient) TObjectPtr<AStarHorizon> Horizon;
    UPROPERTY(Transient) TArray<TObjectPtr<AGraveWalker>> Enemies;
    ERound Phase = ERound::Title;
    int32 Score = 0, BestScore = 0, Kills = 0, Wave = 0, Combo = 0, LastAward = 0;
    float Survival = 0, PhaseTime = 0, ComboTime = 0, AwardTime = 0, BannerTime = 0;
    bool bNewRecord = false;
private:
    int32 Remaining = 0;
    float SpawnDelay = 0;
    void SpawnWaveMember();
    FRandomStream Random;
};

inline AAshGame* AshGame(const UObject* Object)
{
    return Object->GetWorld()->GetAuthGameMode<AAshGame>();
}
