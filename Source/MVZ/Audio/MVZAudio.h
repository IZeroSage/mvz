#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MVZAudio.generated.h"

class UAudioComponent;
class USoundWave;
class USoundAttenuation;

/** Short-lived sounds are managed by the audio device. The world owns the score and loaded samples. */
struct MVZ_API FMVZAudio
{
    static void StartScore(const UObject* WorldContext);
    /** Fade the additional combat arrangement in or out without restarting the music. */
    static void SetIntensity(const UObject* WorldContext, float Intensity);
    static void EndHorizon(const UObject* WorldContext);
    static void Play(const UObject* WorldContext, FName Event, FVector Location, float Volume = 1.f);
    static void UI(const UObject* WorldContext, FName Event, float Volume = 1.f);

private:
    static void Emit(const UObject* Context, FName Event, const FVector* Position, float Volume);
};

/** One independent sound bank per world, including each PIE session. */
UCLASS()
class MVZ_API UMVZSoundBank : public UWorldSubsystem
{
    GENERATED_BODY()

    friend struct FMVZAudio;

    static UMVZSoundBank* Resolve(const UObject* Context);
    void Preload();

    UPROPERTY(Transient)
    TArray<TObjectPtr<USoundWave>> Samples;
    UPROPERTY(Transient)
    TArray<TObjectPtr<USoundAttenuation>> Ranges;
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> Music;
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> Battle;
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> Ambience;
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> Horizon;

    void MixScore(float Seconds);
    float Intensity = 0.f;
    bool bInHorizon = false;
    bool bDefeated = false;
    double HorizonStart = 0.;

    TMap<FName, int32> Offsets;
    TMap<FName, int32> LastTakes;
    TMap<FName, double> NextPlayTimes;
    FRandomStream Random;
};
