#include "Spells/MagicLight.h"
#include "Spells/RuneBrush.h"
#include "Spells/StarHorizon.h"
#include "Game/AshGame.h"
#include "Game/AshMage.h"
#include "Undead/GraveWalker.h"
#include "Audio/MVZAudio.h"
#include "Components/SphereComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

namespace VigilFX
{
    constexpr float HalfCone = 43;
    constexpr int32 Rays = 32;
    const FVector Z(0,0,1);
    const FLinearColor Coal(1,.078,.008), Sun(1,.54,.11), Snow(.13,.74,1), Ice(.045,.31,1), Gold(.95,.65,.24);
}

AMagicLight::AMagicLight()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    Sphere = CreateDefaultSubobject<USphereComponent>(TEXT("Spell contact"));
    RootComponent = Sphere;
    Sphere->InitSphereRadius(20);
    Sphere->SetCanEverAffectNavigation(false);
    Sphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sphere->SetCollisionResponseToAllChannels(ECR_Ignore);
    Sphere->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
    Sphere->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
    Sphere->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
    Sphere->SetCollisionObjectType(ECC_GameTraceChannel1);
    Sphere->SetGenerateOverlapEvents(false);
    Runes = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Filaments"));
    Runes->SetupAttachment(Sphere);
    Runes->SetCanEverAffectNavigation(false);
    Runes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Runes->SetCastShadow(false);
    Runes->bUseAsOccluder = false;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Game/MVZ/Magic/M_RuneLight.M_RuneLight"));
    Runes->SetMaterial(0, Mat.Object);
    Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Magic glow"));
    Light->SetupAttachment(Sphere);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetCastShadows(false);
    Light->SetIntensityUnits(ELightUnits::Lumens);
    Light->SetAttenuationRadius(375);
    Light->SetIntensity(0);
}

AMagicLight* AMagicLight::Create(AActor* Source, EMagic Mode, FVector Origin, FVector Aim,
    float Duration, float Size, bool bFollow)
{
    FActorSpawnParameters Args;
    Args.Owner = Source;
    Args.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* FX = Source->GetWorld()->SpawnActor<AMagicLight>(AMagicLight::StaticClass(),Origin,FRotator::ZeroRotator,Args);
    if (!FX) return nullptr;
    FX->Mode = Mode;
    FX->Origin = Origin;
    FX->Direction = Aim.GetSafeNormal();
    FX->Duration = Duration;
    FX->Size = Size;
    FX->bFollow = bFollow;
    FX->Material = FX->Runes->CreateDynamicMaterialInstance(0);
    const bool bCold = Mode == EMagic::Rime || Mode == EMagic::Cone || Mode == EMagic::Frozen || Mode == EMagic::Thaw;
    FX->Light->SetLightColor(bCold ? VigilFX::Snow : VigilFX::Coal);
    if (Mode == EMagic::Fireball)
    {
        FX->Sphere->SetSphereRadius(Size);
        FX->Sphere->IgnoreActorWhenMoving(Source,true);
        FX->Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        // The casting hand can extend through a thin wall or a nearby target.
        // Check the part of the cast between the chest and the palm as well.
        const FVector Chest = Source->GetActorLocation()+FVector(0,0,28);
        FHitResult Contact;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(SpellRelease),false,Source);
        Params.AddIgnoredActor(FX);
        if (Source->GetWorld()->SweepSingleByChannel(Contact,Chest,Origin,FQuat::Identity,
            ECC_GameTraceChannel1,FX->Sphere->GetCollisionShape(),Params))
        {
            FX->SetActorLocation(Contact.Location);
            FX->Explode(Contact.GetActor());
            return nullptr;
        }
        FMVZAudio::Play(FX,TEXT("FireFly"),Origin+Aim*190);
        FX->Trail.Add(Origin);
    }
    else if (Mode == EMagic::Detonation || Mode == EMagic::Cone)
    {
        FX->Light->SetAttenuationRadius(670);
    }
    return FX;
}

// Walls block both area effects, pawns cannot shield one another from splash.
static bool Unobstructed(UWorld* World, FVector A, FVector B)
{
    return !World->LineTraceTestByChannel(A,B,ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(BlastWall),false));
}

void AMagicLight::FrostCone(AAshMage* Mage,FVector Origin,FVector Aim)
{
    using namespace VigilFX;
    AAshGame* Game = AshGame(Mage);
    const float Radius = Game->Rules->FrostReach * (Mage->IceLevel >= 3 ? 1.25f : 1.f);
    AMagicLight* Cone = Create(Mage,EMagic::Cone,Origin,Aim,.89f,Radius);
    if (!Cone) return;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(Freeze),false,Mage);
    for (int J=0; J<=Rays; ++J)
    {
        FVector Ray = Aim.RotateAngleAxis(-HalfCone+2*HalfCone*J/Rays,Z);
        FHitResult Hit;
        bool bWall = Mage->GetWorld()->LineTraceSingleByChannel(Hit,Origin,Origin+Ray*Radius,ECC_Visibility,Params);
        Cone->ConeEdges.Add(bWall ? Hit.Distance : Radius);
    }
    TArray<FOverlapResult> Targets;
    Mage->GetWorld()->OverlapMultiByObjectType(Targets,Origin,FQuat::Identity,FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeSphere(Radius),Params);
    TSet<AGraveWalker*> Affected;
    for (const auto& Hit : Targets)
    {
        auto* Zombie = Cast<AGraveWalker>(Hit.GetActor());
        if (!Zombie || Affected.Contains(Zombie)) continue;
        const FVector Delta = Zombie->GetActorLocation()-Origin;
        if (FVector::DotProduct(Aim,Delta.GetSafeNormal2D()) < FMath::Cos(FMath::DegreesToRadians(HalfCone))) continue;
        if (!Unobstructed(Mage->GetWorld(),Origin,Zombie->GetActorLocation())) continue;
        Affected.Add(Zombie);
        Zombie->Freeze(Game->Rules->FreezeSeconds+Mage->IceLevel*.18f);
    }
}

void AMagicLight::Explode(AActor* Direct)
{
    auto* Game = AshGame(this);
    Sphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    const FVector Position = GetActorLocation();
    const float Radius = Game->Rules->BlastRadius*Game->Mage->PowerScale;
    FMVZAudio::Play(this,TEXT("FireImpact"),Position);
    Create(GetOwner(),EMagic::Detonation,Position,Direction,.78f,Radius);
    if (auto* Victim = Cast<AGraveWalker>(Direct)) Victim->Scorch(100,true);
    TArray<FOverlapResult> Targets;
    GetWorld()->OverlapMultiByObjectType(Targets,Position,FQuat::Identity,FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeSphere(Radius));
    TSet<AGraveWalker*> Affected;
    for (const auto& Hit : Targets)
    {
        auto* Z = Cast<AGraveWalker>(Hit.GetActor());
        if (!Z || Z == Direct || Affected.Contains(Z)) continue;
        const float Falloff = 1.f-FVector::Distance(Z->GetActorLocation(),Position)/Radius;
        if (Falloff <= 0 || !Unobstructed(GetWorld(),Position,Z->GetActorLocation())) continue;
        Affected.Add(Z);
        Z->Scorch(Falloff*83,false);
    }
    Destroy();
}

void AMagicLight::Tick(float DT)
{
    Super::Tick(DT);
    if (Mode == EMagic::Fireball && AshGame(this)->Horizon->InShot()) return;
    Age += DT;
    if (Mode == EMagic::Vigil && AshGame(this)->Phase != ERound::Title) { Destroy(); return; }
    if (Age >= Duration)
    {
        if (Mode == EMagic::Fireball) Explode(nullptr);
        else Destroy();
        return;
    }
    if (bFollow)
    {
        if (!IsValid(GetOwner())) { Destroy(); return; }
        if (auto* Mage = Cast<AAshMage>(GetOwner())) SetActorLocation(Mage->Palm());
        if (auto* Zombie = Cast<AGraveWalker>(GetOwner()))
        {
            if (Zombie->IsDead() || !Zombie->bChilled || Zombie->Stun <= 0) { Destroy(); return; }
            SetActorLocation(Zombie->GetActorLocation());
        }
    }
    if (Mode == EMagic::Fireball)
    {
        FHitResult Hit;
        AddActorWorldOffset(Direction*DT*3050,true,&Hit);
        if (Hit.bBlockingHit) { Explode(Hit.GetActor()); return; }
        Trail.Insert(GetActorLocation(),0);
        if (Trail.Num() > 15) Trail.Pop();
    }
    if (FApp::CanEverRender()) Paint();
}

void AMagicLight::Paint()
{
    using namespace VigilFX;
    APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this,0);
    if (!Cam || !Material) return;
    const FVector Here = GetActorLocation();
    const FVector View = (Here-Cam->GetCameraLocation()).GetSafeNormal();
    FBrush Mesh(View);
    FRandomStream Dice(719);
    const float T = FMath::Clamp(Age/Duration,0.f,1.f);
    const float Fade = 1-T;
    const float Travel = 1-FMath::Pow(Fade,3);
    const FVector O = FVector::ZeroVector, X = FVector::ForwardVector, Y = FVector::RightVector;
    const bool bCold = Mode == EMagic::Cone || Mode == EMagic::Rime || Mode == EMagic::Frozen || Mode == EMagic::Thaw;
    const FLinearColor Tint = bCold ? Ice : Coal, Hot = bCold ? Snow : Sun;
    float Gain = 6, Lumens = 0;
    if (Mode == EMagic::Vigil)
    {
        const float Pulse = .92f+.12f*FMath::Sin(Age*5)+.1f*FMath::Sin(Age*12);
        Mesh.Glow(O,49,Coal*.33*Pulse,18);
        for (int J=0; J<42; ++J)
        {
            const float K = FMath::Fmod(Age*Dice.FRandRange(.48f,1.42f)+Dice.FRand(),1.f);
            FVector P = Dice.VRand()*Size*(.85f+.85f*K)+Z*(K*K*Dice.FRandRange(38.f,86.f));
            P.Y += FMath::Sin(Age*2+J)*K*9;
            Mesh.Glow(P,FMath::Lerp(6.f,.8f,K),Coal*Pulse*(1-K),6);
            Mesh.Thread(P,P+Z*(7*K),.45f,Sun*(1-K),Clear);
        }
        Lumens = 35*Pulse;
        Light->SetRelativeLocation(Z*12);
    }
    else if (Mode == EMagic::Fireball || Mode == EMagic::Rime || Mode == EMagic::Ember)
    {
        const bool bMoving = Mode == EMagic::Fireball;
        const float Radius = bMoving ? Size : Size*(.13f+T*.62f);
        Mesh.Glow(O,Radius*3.1,Tint*.54f,24);
        Mesh.Glow(O,Radius*1.35,Hot,24);
        Mesh.Glow(O,Radius*.77,FLinearColor::White,20);
        for (int J=0;J<3;J++)
        {
            FVector Axis = Z.RotateAngleAxis(Age*265+J*60,X);
            Mesh.Arc(O,Axis,X,Radius*(1.07+.12*J),1,Hot,J*2+Age*14,4.7f,25);
        }
        for (int J=0; J<28; J++)
        {
            const float K = FMath::Fmod(Age*1.9f+Dice.FRand(),1.f);
            const FVector Bias = Dice.VRand()*Radius*(1+2*K);
            FVector Loc = Bias + Z*K*30;
            if (bMoving) Loc -= Direction*213*K;
            Mesh.Thread(Loc,Loc-Bias*.22,1.35f,Hot*(1-K),Clear);
        }
        for (int J=1; J<Trail.Num(); ++J)
        {
            const float W = FMath::Clamp(1.f-float((Trail[J]-Here).Size())/370,0.f,1.f);
            Mesh.Thread(Trail[J-1]-Here,Trail[J]-Here,W*16,Tint*W,Tint*(W*.84f));
            Mesh.Thread(Trail[J-1]-Here,Trail[J]-Here,W*4,Hot*W,Hot*(W*.86f));
        }
        Lumens = bMoving ? 525 : 185*T;
    }
    else if (Mode == EMagic::Cone)
    {
        const float Wave = FMath::Min(1.f,T*2.6f);
        for (int J=0; J<=Rays; ++J)
        {
            const FVector Ray = Direction.RotateAngleAxis(-HalfCone+2*HalfCone*J/Rays,Z);
            const float Reach = ConeEdges[J]*Wave;
            const FVector Foot = Ray*Reach-Z*(Here.Z-8);
            if (J>0)
            {
                const FVector Prev = Direction.RotateAngleAxis(-HalfCone+2*HalfCone*(J-1)/Rays,Z);
                FVector B = Prev*ConeEdges[J-1]*Wave-Z*(Here.Z-8);
                Mesh.Quad(Foot,B,B-Prev*Reach*.38,Foot-Ray*Reach*.38,Ice*.49f*Fade,Clear);
                Mesh.Thread(Foot,B,2.1,Hot*Fade,Hot*Fade);
            }
            const FVector Pin = Foot+Z*Dice.FRandRange(25,145);
            const FVector Tail = Pin*.61 + Z*18;
            Mesh.Thread(Tail,Pin,1.35f,Clear,Ice*Fade);
            Mesh.Thread(Pin,Pin+Ray*17,.95f,Snow*Fade,Clear);
            Mesh.Glow(Pin,8,Snow*Fade,6);
            FVector Spike = Foot-Ray*Reach*Dice.FRandRange(.05,.4);
            Mesh.Crystal(Spike,Spike+(Z+Ray*.6)*Dice.FRandRange(35,145)*FMath::Sin(PI*T),14,Hot*Fade);
            for (int K=0;K<3;K++)
                Mesh.Glow(Ray*Dice.FRand()*Reach+Z*Dice.FRandRange(-70,68),Dice.FRandRange(3,14),Snow*Fade,5);
        }
        Light->SetRelativeLocation(Direction*Wave*Size*.6);
        Lumens = 1450*Fade;
    }
    else if (Mode == EMagic::Frozen)
    {
        const FVector Ground = -Z*(Here.Z-4);
        const float Height = FMath::Min(1.f,Age*5)*FMath::Min(1.f,Fade*9);
        Mesh.Arc(Ground,X,Y,64,1.4,Snow*.8f);
        for (int J=0;J<13;J++)
        {
            const FVector Side = X.RotateAngleAxis(360.f*J/13,Z);
            Mesh.Crystal(Ground+Side*37, Ground+Side*58+Z*Dice.FRandRange(54,128)*Height,14,Snow*Height);
        }
        for (int J=0;J<12;J++)
        {
            float H = FMath::Fmod(Age*.73f+Dice.FRand(),1.f);
            Mesh.Glow(Ground+X.RotateAngleAxis(Age*80+J*30,Z)*50+Z*H*210,6,Snow*(1-H),5);
        }
        Lumens = 85*Height;
    }
    else if (Mode == EMagic::Arrival || Mode == EMagic::Heal)
    {
        const FLinearColor LightColor = Mode == EMagic::Heal ? Gold : FLinearColor(.19,.62,.48);
        Mesh.Arc(O,X,Y,Size*Travel,1.9f,LightColor*Fade);
        Mesh.Arc(O,X,Y,Size*Travel*.86f,1.f,LightColor*Fade);
        for (int J=0;J<42;J++)
        {
            FVector A = X.RotateAngleAxis(J*137.5f,Z)*Dice.FRandRange(30,Size)+Z*T*Dice.FRandRange(90,240);
            Mesh.Thread(A,A+Z*19,1.05f,LightColor*Fade,Clear);
        }
    }
    else
    {
        const bool Blast = Mode == EMagic::Detonation;
        const FLinearColor Core = Mode == EMagic::Blood ? FLinearColor(1,.006,.003) : Hot;
        if (Blast)
        {
            Mesh.Glow(O,263*Fade,Sun*Fade,32);
            Mesh.Glow(O,417*Fade,Coal*.38*Fade,32);
            Mesh.Arc(-Z*(Here.Z-7),X,Y,Size*Travel,5*Fade,Coal*Fade);
            Mesh.Arc(O,X,Y,Size*Travel*.73f,2*Fade,Sun*Fade);
            Lumens = 1750*Fade*Fade;
        }
        for (int J=0;J<(Blast ? 106 : 26);J++)
        {
            const FVector Ray = Dice.VRand();
            const FVector Speed = Ray*Size*Dice.FRandRange(.16,.96);
            FVector A = Speed*Travel - Z*Size*T*T*.68;
            if (A.Z < -Here.Z) A.Z = -Here.Z+3;
            Mesh.Thread(A,A-Speed*Fade*.19+Z*T*14,Dice.FRandRange(.8,3.8)*Fade,Core*Fade,Clear);
            if (Blast && J<25) Mesh.Glow(A,Dice.FRandRange(35,115)*Fade,Coal*Fade,11);
            if (Mode == EMagic::Thaw) Mesh.Crystal(A,A+Ray*23,6,Snow*Fade);
        }
    }
    Light->SetIntensity(Lumens);
    Material->SetScalarParameterValue(TEXT("Gain"),Gain);
    auto* Section = Runes->GetProcMeshSection(0);
    if (Section && Section->ProcVertexBuffer.Num() == Mesh.P.Num())
        Runes->UpdateMeshSection_LinearColor(0,Mesh.P,{},{},Mesh.C,{},false);
    else
        Runes->CreateMeshSection_LinearColor(0,Mesh.P,Mesh.I,{},{},Mesh.C,{},false,false);
}
