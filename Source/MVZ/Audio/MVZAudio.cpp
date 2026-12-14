#include "Audio/MVZAudio.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "MVZ.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "Spells/StarHorizon.h"

namespace MVZSound
{
    enum ERange { Near, Voice, Magic, Distant };

    struct FEvent
    {
        FName Name;
        int32 Takes;
        ERange Range;
        float Gain;
        float PitchSpread;
        float Cooldown;
    };

    // Cooldowns prevent a cluster of simultaneous hits from clipping the mix.
    const FEvent Events[] = {
        { TEXT("HeroStep"),    6, Near,    .27f, .039f, .085f },
        { TEXT("ZombieStep"),  5, Near,    .19f, .075f, .065f },
        { TEXT("Roar"),        4, Distant, .56f, .07f,  .35f },
        { TEXT("Growl"),       4, Voice,   .33f, .09f,  .32f },
        { TEXT("Attack"),      4, Voice,   .45f, .06f,  .085f },
        { TEXT("Hit"),         4, Voice,   .61f, .08f,  .07f },
        { TEXT("HeroHurt"),    3, Voice,   .54f, .04f,  .15f },
        { TEXT("ZombieHurt"),  4, Voice,   .42f, .08f,  .11f },
        { TEXT("HeroDeath"),   2, Voice,   .72f, .025f, .52f },
        { TEXT("ZombieDeath"), 3, Voice,   .46f, .09f,  .14f },
        { TEXT("FireCharge"),  3, Magic,   .40f, .04f,  .08f },
        { TEXT("FireCast"),    3, Magic,   .62f, .05f,  .08f },
        { TEXT("FireFly"),     2, Magic,   .29f, .05f,  .08f },
        { TEXT("FireImpact"),  4, Distant, .66f, .08f,  .10f },
        { TEXT("IceCharge"),   3, Magic,   .37f, .015f, .08f },
        { TEXT("IceCast"),     3, Magic,   .60f, .025f, .10f },
        { TEXT("IceImpact"),   4, Magic,   .43f, .05f,  .10f },
        { TEXT("IceThaw"),     3, Voice,   .29f, .06f,  .16f },
        { TEXT("Jump"),        2, Near,    .30f, .06f,  .10f },
        { TEXT("Land"),        3, Near,    .34f, .05f,  .10f },
        { TEXT("Wave"),        1, Distant, .47f, 0.f,   .35f },
        { TEXT("Defeat"),      1, Distant, .57f, 0.f,   .50f },
        { TEXT("Menu"),        1, Near,    .32f, 0.f,   .05f },
        { TEXT("Ready"),       1, Near,    .20f, 0.f,   .10f },
        { TEXT("Denied"),      1, Near,    .25f, .03f,  .22f },
        { TEXT("Vigil"),       1, Distant, .37f, 0.f,   0.f },
        { TEXT("Procession"),  1, Distant, .29f, 0.f,   0.f },
        { TEXT("NightWind"),   1, Distant, .18f, 0.f,   0.f },
        { TEXT("Dissolve"),    1, Magic,   .23f, .09f,  .09f },
        { TEXT("HorizonSequence"), 1, Voice, .79f, 0.f, .25f },
    };
}

UMVZSoundBank* UMVZSoundBank::Resolve(const UObject* Context)
{
    UWorld* World = Context ? Context->GetWorld() : nullptr;
    if (!World || !World->AllowAudioPlayback() || World->GetNetMode() == NM_DedicatedServer)
    {
        return nullptr;
    }
    UMVZSoundBank* Bank = World->GetSubsystem<UMVZSoundBank>();
    if (Bank && Bank->Samples.IsEmpty())
    {
        Bank->Preload();
    }
    return Bank;
}

void UMVZSoundBank::Preload()
{
    Random.GenerateNewSeed();
    for (const float Distance : { 1350.f, 2450.f, 3000.f, 4200.f })
    {
        USoundAttenuation* Profile = NewObject<USoundAttenuation>(this);
        FSoundAttenuationSettings& Settings = Profile->Attenuation;
        Settings.bAttenuate = true;
        Settings.bSpatialize = true;
        // Avoid abrupt left/right flips as a sound crosses the camera.
        Settings.NonSpatializedRadiusStart = 175.f;
        Settings.NonSpatializedRadiusEnd = 38.f;
        Settings.bEnableOcclusion = true;
        Settings.OcclusionTraceChannel = ECC_Visibility;
        Settings.OcclusionLowPassFilterFrequency = 2400.f;
        Settings.OcclusionVolumeAttenuation = .62f;
        Settings.OcclusionInterpolationTime = .12f;
        Settings.AttenuationShapeExtents = FVector(400.f, 0, 0);
        Settings.FalloffDistance = Distance - 400.f;
        Settings.bAttenuateWithLPF = true;
        Settings.LPFRadiusMin = 540.f;
        Settings.LPFRadiusMax = Distance;
        Settings.LPFFrequencyAtMin = 20000.f;
        Settings.LPFFrequencyAtMax = 2300.f;
        Ranges.Add(Profile);
    }

    int32 Found = 0;
    for (const auto& Event : MVZSound::Events)
    {
        Offsets.Add(Event.Name, Samples.Num());
        for (int32 Take = 1; Take <= Event.Takes; ++Take)
        {
            const FString Name = FString::Printf(TEXT("SW_%s_%02d"), *Event.Name.ToString(), Take);
            const FString Path = FString::Printf(TEXT("/Game/MVZ/Audio/%s.%s"), *Name, *Name);
            USoundWave* Sample = LoadObject<USoundWave>(nullptr, *Path);
            Samples.Add(Sample);
            Found += Sample != nullptr;
        }
    }
    UE_LOG(LogMVZ, Display, TEXT("Loaded %d/%d MVZ sound waves"), Found, Samples.Num());
}

void FMVZAudio::StartScore(const UObject* WorldContext)
{
    UMVZSoundBank* Bank = UMVZSoundBank::Resolve(WorldContext);
    if (!Bank) return;
    Bank->bDefeated = false;
    Bank->bInHorizon = false;
    Bank->Intensity = 0.f;

    for (const auto& Event : MVZSound::Events)
    {
        const bool bMusic = Event.Name == TEXT("Vigil");
        const bool bBattle = Event.Name == TEXT("Procession");
        if (!bMusic && !bBattle && Event.Name != TEXT("NightWind")) continue;
        auto& Component = bMusic ? Bank->Music : bBattle ? Bank->Battle : Bank->Ambience;
        USoundWave* Sample = Bank->Samples[Bank->Offsets.FindChecked(Event.Name)];
        if (!Sample) continue;
        if (!IsValid(Component.Get()))
        {
            Component = UGameplayStatics::CreateSound2D(WorldContext, Sample, Event.Gain);
        }
        if (Component)
        {
            // Both stems run continuously on the same downbeat, even in quiet menus.
            const float StartGain = bBattle ? .002f : 1.f;
            if (Component->IsPlaying()) Component->AdjustVolume(.7f, StartGain);
            else Component->FadeIn(.75f, StartGain);
        }
    }
}

void UMVZSoundBank::MixScore(float Seconds)
{
    // Keep both stems running so changes in wave intensity during the spell
    // are reflected on return without restarting either musical phrase.
    const float Theme = bDefeated ? .18f : (1.f - Intensity * .19f) * (bInHorizon ? .11f : 1.f);
    const float Pulse = bDefeated ? 0.f : Intensity * (bInHorizon ? .055f : 1.f);
    if (IsValid(Music.Get())) Music->AdjustVolume(Seconds, Theme);
    if (IsValid(Battle.Get())) Battle->AdjustVolume(Seconds, FMath::Max(Pulse, .002f));
    if (IsValid(Ambience.Get())) Ambience->AdjustVolume(Seconds, bInHorizon ? .21f : 1.f);
}

void FMVZAudio::SetIntensity(const UObject* WorldContext, float Intensity)
{
    UMVZSoundBank* Bank = UMVZSoundBank::Resolve(WorldContext);
    if (!Bank) return;
    Bank->Intensity = FMath::Clamp(Intensity, 0.f, 1.f);
    Bank->MixScore(1.35f);
}

void FMVZAudio::EndHorizon(const UObject* WorldContext)
{
    if (UMVZSoundBank* Bank = UMVZSoundBank::Resolve(WorldContext))
    {
        // A single enemy can be gone before the second impact. Let the recording
        // finish over the return to gameplay rather than cutting it mid-phrase.
        Bank->bInHorizon = false;
        Bank->MixScore(1.45f);
    }
}

void FMVZAudio::Play(const UObject* WorldContext, FName Event, FVector Location, float Volume)
{
    Emit(WorldContext, Event, &Location, Volume);
}

void FMVZAudio::UI(const UObject* WorldContext, FName Event, float Volume)
{
    Emit(WorldContext, Event, nullptr, Volume);
}

void FMVZAudio::Emit(const UObject* Context, FName Event, const FVector* Position, float Volume)
{
    UMVZSoundBank* Bank = UMVZSoundBank::Resolve(Context);
    if (!Bank || Volume <= 0.f) return;
    const double Now = Bank->GetWorld()->GetTimeSeconds();
    if (Now < Bank->NextPlayTimes.FindRef(Event)) return;

    for (const MVZSound::FEvent& Spec : MVZSound::Events)
    {
        if (Spec.Name != Event) continue;
        int32 Take = 0;
        if (Spec.Takes > 1)
        {
            // Uniform selection excluding the immediately preceding take.
            const int32* Last = Bank->LastTakes.Find(Event);
            Take = Bank->Random.RandRange(0, Spec.Takes - (Last ? 2 : 1));
            if (Last && Take >= *Last) ++Take;
            Bank->LastTakes.Add(Event, Take);
        }

        USoundWave* Sound = Bank->Samples[Bank->Offsets.FindChecked(Event) + Take];
        if (!Sound) return;
        Bank->NextPlayTimes.Add(Event, Now + Spec.Cooldown);
        float Pitch = 1.f + Bank->Random.FRandRange(-Spec.PitchSpread, Spec.PitchSpread);
        float Gain = Spec.Gain * Volume;
        const bool bCast = Event == TEXT("HorizonSequence");
        if (bCast || Event == TEXT("Defeat"))
        {
            if (IsValid(Bank->Horizon.Get())) Bank->Horizon->FadeOut(.09f, 0.f);
            Bank->bInHorizon = bCast;
            if (!bCast) Bank->bDefeated = true;
            Bank->MixScore(.43f);
            if (bCast)
            {
                Bank->HorizonStart = Now;
                // Both lines, the swell and both impacts are one continuous take.
                // Launch only once, without random pitch, and follow game pause.
                Bank->Horizon = UGameplayStatics::CreateSound2D(Context, Sound, Gain, 1.f);
                if (Bank->Horizon)
                {
                    Bank->Horizon->bIsUISound = false;
                    Bank->Horizon->Play();
                }
                return;
            }
        }
        if (Position)
        {
            const AActor* Source = Cast<AActor>(Context);
            if (Source && (Event == TEXT("HeroStep") || Event == TEXT("ZombieStep")))
            {
                const float Run = FMath::Clamp((float(Source->GetVelocity().Size2D()) - 130.f) / 300.f, 0.f, 1.f);
                Pitch *= FMath::Lerp(.93f, 1.055f, Run);
                Gain *= FMath::Lerp(.78f, 1.15f, Run) * Bank->Random.FRandRange(.93f, 1.04f);
            }
            if (Bank->bInHorizon) Gain *= (Now - Bank->HorizonStart < AStarHorizon::ReturnTime) ? .34f : .92f;
            UGameplayStatics::PlaySoundAtLocation(Context, Sound, *Position, FRotator::ZeroRotator,
                Gain, Pitch, 0.f, Bank->Ranges[Spec.Range], nullptr, Source);
        }
        else
        {
            UGameplayStatics::PlaySound2D(Context, Sound, Gain, Pitch);
        }
        return;
    }
    UE_LOG(LogMVZ, Warning, TEXT("Unregistered sound event %s"), *Event.ToString());
}
