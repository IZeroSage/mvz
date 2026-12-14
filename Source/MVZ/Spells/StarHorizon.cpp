#include "Spells/StarHorizon.h"
#include "Spells/RuneBrush.h"
#include "Game/AshGame.h"
#include "Game/AshMage.h"
#include "Animation/MVZAnimation.h"
#include "Audio/MVZAudio.h"
#include "Undead/GraveWalker.h"
#include "World/MVZSanctuary.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace HorizonFX
{
    static const FVector Z(0,0,1);
    static const FLinearColor Aqua(.10,.78,1), Iris(.52,.20,1), Silver(.72,.93,1);
    static float Ease(float From,float To,float T) { return FMath::SmoothStep(From,To,T); }
}

AStarHorizon::AStarHorizon()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Centre"));
    Sky = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mirrored firmament"));
    Sky->SetupAttachment(RootComponent);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Canopy(TEXT("/Game/MVZ/Magic/M_StarHorizon.M_StarHorizon"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(TEXT("/Game/MVZ/Magic/M_RuneLight.M_RuneLight"));
    Sky->SetStaticMesh(Sphere.Object);
    Sky->SetRelativeScale3D(FVector(290));
    Sky->SetMaterial(0,Canopy.Object);
    Sky->SetAffectDistanceFieldLighting(false);
    Sky->SetAffectDynamicIndirectLighting(false);
    Sky->bDisallowNanite = true;
    Stream = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Star trails"));
    Stream->SetupAttachment(RootComponent);
    Stream->SetMaterial(0,Glow.Object);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Cinder(TEXT("/Game/MVZ/Magic/M_VoidAsh.M_VoidAsh"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Word(TEXT("/Game/MVZ/Magic/M_Word.M_Word"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> BurnSkin(TEXT("/Game/MVZ/Magic/M_VoidConsume.M_VoidConsume"));
    WordTemplate = Word.Object;
    BurnTemplate = BurnSkin.Object;
    Ash = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Black matter"));
    Ash->SetupAttachment(RootComponent);
    Ash->SetMaterial(0,Cinder.Object);
    for (UPrimitiveComponent* Mesh : {static_cast<UPrimitiveComponent*>(Sky),static_cast<UPrimitiveComponent*>(Stream),static_cast<UPrimitiveComponent*>(Ash)})
    {
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
        Mesh->bUseAsOccluder = false;
    }
    KeyLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("Polar light"));
    RimLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("Violet edge"));
    for (UPointLightComponent* Light : {KeyLight.Get(),RimLight.Get()})
    {
        Light->SetupAttachment(RootComponent);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetCastShadows(false);
        Light->SetIntensityUnits(ELightUnits::Lumens);
        Light->SetAttenuationRadius(560);
        Light->SetSourceRadius(12.f);
        Light->SetIntensity(0);
    }
    KeyLight->SetLightColor(HorizonFX::Aqua);
    RimLight->SetLightColor(HorizonFX::Iris);
    SetActorHiddenInGame(true);
}

void AStarHorizon::BeginPlay()
{
    Super::BeginPlay();
    // Prepare the sky before the first cast so the opening cut only changes parameters.
    Night = Sky->CreateDynamicMaterialInstance(0);
}

void AStarHorizon::Open(AAshMage* Caster)
{
    if (IsOpen()) return;
    Age = Afterglow = 0;
    Mage = Caster;
    F = Caster->GetActorForwardVector();
    R = Caster->GetActorRightVector();
    SetActorLocation(Caster->GetActorLocation());
    if (Night)
    {
        Night->SetVectorParameterValue(TEXT("Heading"),FLinearColor(F.X,F.Y,F.Z,0));
        Night->SetScalarParameterValue(TEXT("Phase"),0);
    }
    // Never touch collision, pathfinding or persistent level data. Re-show solid cover
    // before gameplay resumes, even when the player was standing beside a pillar.
    for (TActorIterator<AMVZSanctuary> It(GetWorld()); It; ++It)
    {
        TInlineComponentArray<USceneComponent*> Parts(*It);
        for (auto* C : Parts)
        {
            if (C->bHiddenInGame) continue;
            const FName Id = C->GetFName();
            if (Id == TEXT("Firmament"))
            {
                // Keep the larger dome behind the new one for the first render frame.
                AbbeySky = C;
                Backdrop.Add(C);
                continue;
            }
            if (C->IsA<UExponentialHeightFogComponent>() || C->IsA<UPointLightComponent>() ||
                Id == TEXT("Flagstones") || Id == TEXT("SolarDial") ||
                Id == TEXT("Fire") || Id == TEXT("Sparks") || Id == TEXT("Coals") ||
                Id == TEXT("WildGrass") || Id == TEXT("LeafLitter") || Id == TEXT("Trees") || Id == TEXT("Debris"))
                Backdrop.Add(C);
            else if (C->IsA<UInstancedStaticMeshComponent>() && Id != TEXT("WalkableFloorAndObstacles"))
                Stage.Add(C);
            else continue;
            C->SetHiddenInGame(true);
        }
    }
    Captured.Reset();
    for (TActorIterator<AGraveWalker> It(GetWorld()); It; ++It)
    {
        if (!It->IsDead())
        {
            It->SuspendInHorizon(true);
            Captured.Add(*It);
        }
        if (!It->IsHidden())
        {
            It->SetActorHiddenInGame(true);
            Cutaways.Add(*It);
        }
    }
    Captured.Sort([this](const auto& Left,const auto& Right)
    {
        return FVector::DotProduct(F,(Left->GetActorLocation()-GetActorLocation()).GetSafeNormal2D()) >
               FVector::DotProduct(F,(Right->GetActorLocation()-GetActorLocation()).GetSafeNormal2D());
    });
    Witness = Captured.IsEmpty() ? GetActorLocation()+F*620 : Captured[0]->GetActorLocation();
    Face = Mage->GetMesh()->GetMaterial(0);
    if (WordTemplate) Voice = Mage->GetMesh()->CreateDynamicMaterialInstance(0,WordTemplate);
    Mage->FireCD = Mage->IceCD = 0;
    SetActorHiddenInGame(false);
    SetActorTickEnabled(true);
    MVZAnimation::PlayHorizon(Mage->GetMesh(),this);
    FMVZAudio::UI(this,TEXT("HorizonSequence"));
    if (auto* Cam = UGameplayStatics::GetPlayerCameraManager(this,0)) Cam->SetGameCameraCutThisFrame();
}

void AStarHorizon::UnveilRuins()
{
    Mage->GetMesh()->SetHiddenInGame(false);
    for (auto& Part : Stage) if (Part.IsValid()) Part->SetHiddenInGame(false);
    Stage.Reset();
    for (auto& Hidden : Cutaways) if (Hidden.IsValid()) Hidden->SetActorHiddenInGame(false);
    Cutaways.Reset();
}

void AStarHorizon::ReleaseFace()
{
    if (Face && Voice) Mage->GetMesh()->SetMaterial(0,Face);
    Voice = nullptr;
    Face = nullptr;
}

void AStarHorizon::Burn(float Clock)
{
    // Work on a snapshot. AshGame removes a victim from the active list on the final ember.
    for (int32 I=0;I<Captured.Num();++I)
    {
        auto* Target = Captured[I].Get();
        if (!Target || Target->IsDead()) continue;
        const float Order = (I-1.f)/FMath::Max(1,Captured.Num()-2);
        const float Start = I==0 ? WitnessTime : UnveilTime-.14f+1.12f*Order;
        const float Finish = I==0 ? UnveilTime-.06f : 11.07f+1.82f*Order;
        if (Clock>=Start) Target->Consume((Clock-Start)/(Finish-Start),Clock+I*.71f,BurnTemplate);
    }
}

void AStarHorizon::Close()
{
    if (!IsOpen()) return;
    Age = -1;
    Afterglow = .38f;
    ReleaseFace();
    UnveilRuins();
    Captured.Reset();
    for (auto& Part : Backdrop) if (Part.IsValid()) Part->SetHiddenInGame(false);
    Backdrop.Reset();
    AbbeySky.Reset();
    for (AGraveWalker* Zed : AshGame(this)->Enemies) if (IsValid(Zed)) Zed->SuspendInHorizon(false);
    FMVZAudio::EndHorizon(this);
    KeyLight->SetIntensity(0);
    RimLight->SetIntensity(0);
    Stream->ClearAllMeshSections();
    Ash->ClearAllMeshSections();
    SetActorHiddenInGame(true);
    SetActorTickEnabled(false);
    if (auto* Cam = UGameplayStatics::GetPlayerCameraManager(this,0)) Cam->SetGameCameraCutThisFrame();
}

void AStarHorizon::Advance(float Delta)
{
    Afterglow = FMath::Max(0.f,Afterglow-Delta);
    if (!IsOpen()) return;
    const float Previous = Age;
    Age += Delta;
    if (Previous > 0 && AbbeySky.IsValid())
    {
        AbbeySky->SetHiddenInGame(true);
        AbbeySky.Reset();
    }
    if (Voice)
    {
        auto Vowel = [this](float Begin,float Peak,float Hold,float End)
        {
            return HorizonFX::Ease(Begin,Peak,Age)*(1-HorizonFX::Ease(Hold,End,Age));
        };
        // Original syllables, without slowing the speech down with the hand sign.
        const float Mouth = .79f*Vowel(1.43,1.54,1.68,1.79)+.32f*Vowel(1.69,1.80,1.83,1.87)
            +.40f*Vowel(1.87,1.91,1.95,2.0)+.70f*Vowel(2.0,2.08,2.14,2.22)
            +.97f*Vowel(2.23,2.31,2.34,2.40)+.35f*Vowel(2.33,2.40,2.43,2.50)
            +.45f*Vowel(6.26,6.34,6.43,6.53)+.80f*Vowel(6.49,6.61,6.74,6.91)
            +.37f*Vowel(6.97,7.05,7.11,7.17)+.76f*Vowel(7.10,7.22,7.41,7.54);
        Voice->SetScalarParameterValue(TEXT("Mouth"),FMath::Min(1.f,Mouth));
    }
    if ((Previous < StrikeTime && Age >= StrikeTime) || (Previous < RepriseTime && Age >= RepriseTime))
    {
        if (auto* Cam = UGameplayStatics::GetPlayerCameraManager(this,0)) Cam->SetGameCameraCutThisFrame();
    }
    if (Previous < WitnessTime && Age >= WitnessTime)
    {
        ReleaseFace();
        Mage->GetMesh()->SetHiddenInGame(true);
        if (Captured.Num() && Captured[0].IsValid()) Captured[0]->SetActorHiddenInGame(false);
        if (auto* Cam = UGameplayStatics::GetPlayerCameraManager(this,0)) Cam->SetGameCameraCutThisFrame();
    }
    if (Previous < UnveilTime && Age>=UnveilTime)
    {
        UnveilRuins();
        if (auto* Cam = UGameplayStatics::GetPlayerCameraManager(this,0)) Cam->SetGameCameraCutThisFrame();
    }
    if (Age>=WitnessTime) Burn(Age);
    if (Night)
    {
        // Phase 1.65 in M_StarHorizon marks the onset of outward star motion.
        // Delay the reveal but preserve the speed of the moving sky afterwards.
        const float Phase = Age < StrikeTime ? Age * (1.65f/StrikeTime) : 1.65f + Age - StrikeTime;
        Night->SetScalarParameterValue(TEXT("Phase"),Phase);
    }
    if (Age >= EndTime) Close();
}

FVector AStarHorizon::Focus() const
{
    const auto* Mesh = Mage->GetMesh();
    return (Mesh->GetSocketLocation(TEXT("RightHandIndex4"))+
        Mesh->GetSocketLocation(TEXT("RightHandMiddle4")))*.5 + HorizonFX::Z*3;
}

void AStarHorizon::Direct(FMinimalViewInfo& Out) const
{
    using namespace HorizonFX;
    const FVector Origin = GetActorLocation();
    const float T = Age;
    FVector Eye, Look;
    if (T < StrikeTime)
    {
        const float Pull = Ease(-.19f,1.81f,T);
        const float Angle = FMath::Lerp(-.46f,-.09f,Pull) + .105f*Ease(1.75,3.30,T);
        const FVector Head = Mage->GetMesh()->GetSocketLocation(TEXT("Head"));
        Look = FMath::Lerp(Head-Z*11,Head+F*8+R*4+Z*7,Pull);
        Eye = Look+(F*FMath::Cos(Angle)+R*FMath::Sin(Angle))*FMath::Lerp(181.f,135.f,Pull)
            + Z*FMath::Lerp(-17.f,1.f,Pull);
        Out.FOV = FMath::Lerp(48.f,39.5f,Pull)-2.8f*Ease(2.35,StrikeTime,T);
        Out.Rotation = (Look-Eye).Rotation();
        Out.Rotation.Roll = -5.f*(1-Pull);
        Out.Location = Eye;
    }
    else if (T<RepriseTime)
    {
        // Ride the rising sound into the star field, then orbit above the water.
        const float Pull = 1.f-FMath::Pow(1-Ease(StrikeTime,5.25,T),2.f);
        const float Sweep = Ease(3.88f,RepriseTime,T);
        Eye = Origin-F*(255+570*Pull)+R*(-56+135*Pull+175*Sweep)+Z*(-52+102*Pull+60*Sweep);
        Look = Origin+Z*(52+95*Pull+24*Sweep);
        auto Shot = (Look-Eye).Rotation();
        Shot.Roll = 2.0f*(1-Pull)-2.5f*Sweep;
        Out.Location = Eye;
        Out.Rotation = Shot;
        Out.FOV = 70.f+9.f*Pull-6.f*Sweep;
    }
    else if (T<WitnessTime)
    {
        // Reverse angle on the caster for the quiet second line.
        const float Push = Ease(RepriseTime,WitnessTime,T);
        const FVector Head = Mage->GetMesh()->GetSocketLocation(TEXT("Head"));
        Look = Head+F*7+Z*(4+4*Push);
        Eye = Look+F*(164-39*Push)+R*(48-57*Push)+Z*(-14+18*Push);
        Out.Location = Eye;
        Out.Rotation = (Look-Eye).Rotation();
        Out.FOV = 42-9*Push;
    }
    else if (T<UnveilTime)
    {
        const float Q = Ease(WitnessTime,UnveilTime,T);
        const float Orbit = FMath::Lerp(-.39f,.245f,Q);
        Look = Witness+Z*(7+47*Q+65*Ease(ImpactTime-.08f,UnveilTime-.11f,T));
        Eye = Look-F*(FMath::Cos(Orbit)*(389-105*Q))+R*(FMath::Sin(Orbit)*(389-105*Q))-Z*(29+21*Q);
        Out.Location = Eye;
        Out.Rotation = (Look-Eye).Rotation();
        Out.Rotation.Roll = -2.f+Q*4;
        Out.FOV = FMath::Lerp(61.f,53.f,Q);
    }
}

void AStarHorizon::Tick(float DT)
{
    Super::Tick(DT);
    if (IsOpen() && FApp::CanEverRender()) Draw();
}
void AStarHorizon::Draw()
{
    using namespace HorizonFX;
    using VigilFX::Clear;
    const auto* Camera = UGameplayStatics::GetPlayerCameraManager(this,0);
    if (!Camera) return;
    const FVector Origin = GetActorLocation();
    const float T = Age;
    const FVector View = -Camera->GetCameraRotation().Vector();
    const FVector X = Camera->GetCameraRotation().RotateVector(FVector::RightVector);
    const FVector Y = Camera->GetCameraRotation().RotateVector(Z);
    VigilFX::FBrush Brush(View);
    Brush.Right = X;
    Brush.Up = Y;
    FRandomStream Random(831);
    const FVector Foot = Z*(2.5-Origin.Z);
    auto Radial = [&](float A){ return F*FMath::Cos(A)+R*FMath::Sin(A); };
    if (T < StrikeTime)
    {
        const float Rise = Ease(1.04f,2.49f,T);
        const float Surge = Ease(3.04f,StrikeTime,T);
        const FVector Star = Focus()-Origin;
        KeyLight->SetRelativeLocation(Mage->GetMesh()->GetSocketLocation(TEXT("Head"))-Origin+F*48+R*22+Z*9);
        KeyLight->SetIntensity(55+Rise*42+Surge*275);
        RimLight->SetRelativeLocation(-F*72-R*50+Z*78);
        RimLight->SetIntensity(480);
        const float Size = .1f+Rise*.95f+Surge*6;
        Brush.Glow(Star,Size*6.5f,Aqua*(.20f*Rise+.18f*Surge),24);
        Brush.Glow(Star,Size*1.6f,Aqua*Rise,20);
        Brush.Glow(Star,Size,Silver*Rise,16);
        for (int I=0;I<8;++I)
        {
            const float A = I*PI/4+T*.08f;
            const FVector Dir = X*FMath::Cos(A)+Y*FMath::Sin(A);
            Brush.Thread(Star,Star+Dir*Size*(I%2 ? 2.3 : 6.),.12f+Surge*.55f,Silver*Rise,Clear);
        }
        // Three inclined ellipses precess around the focus between the palms.
        for (int I=0;I<3;++I)
        {
            const float A = I*PI/3+T*.82f;
            const FVector U = X*FMath::Cos(A)+Y*FMath::Sin(A);
            const FVector V = (View*.88 + (Y*FMath::Cos(A)-X*FMath::Sin(A))*.49).GetSafeNormal();
            const float Start = (2+I)*T;
            const float Radius = (9-5*Rise+I)*(1+Surge);
            Brush.Arc(Star,U,V,Radius,.037,(I==1 ? Iris : Aqua)*Rise*.68f,Start,4.96f);
            Brush.Glow(Star+(U*FMath::Cos(Start)+V*FMath::Sin(Start))*Radius,.34,Silver*Rise);
        }
        for (int I=0;I<125;++I)
        {
            const float A = Random.FRand()*2*PI;
            const float D = FMath::Frac(Random.FRand()+T*.69f);
            const float V = (1-D)*(1-D);
            const FVector Ray = Radial(A+T*1.4f+D*1.1f)+Z*Random.FRandRange(-1,1);
            const FVector P = Star+Ray*(V*139+3);
            FLinearColor Hue = (I%3 ? Aqua : Iris)*FMath::Sin(PI*D)*(.18f+.75f*Rise);
            Brush.Thread(P,P+Ray*(6*V+.5),.09f,Hue,Clear);
            Brush.Glow(P,Random.FRandRange(.09,.38),Hue);
        }
    }
    else
    {
        const float D = T-StrikeTime;
        const float Flash = FMath::Exp(-D*5);
        const float Release = Ease(EchoTime-.06f,EndTime,T);
        const float Rush = 1-Ease(.15,1.42,D);
        if (T>=RepriseTime && T<WitnessTime)
        {
            KeyLight->SetRelativeLocation(Mage->GetMesh()->GetSocketLocation(TEXT("Head"))-Origin+F*54-R*34+Z*14);
            KeyLight->SetIntensity(88+33*Ease(6.95f,7.58f,T));
            RimLight->SetRelativeLocation(-F*61+R*45+Z*93);
            RimLight->SetIntensity(475);
        }
        else
        {
            KeyLight->SetRelativeLocation(Mage->GetActorLocation()-Origin+R*165+Z*140);
            KeyLight->SetIntensity(1430+Flash*4800);
            RimLight->SetRelativeLocation(Mage->GetActorLocation()-Origin-R*158+F*86+Z*137);
            RimLight->SetIntensity(1750+Flash*5200);
        }
        // The low impact hits the first victim, the final echo crosses the arena.
        auto Shock = [&](float Start, const FVector& Center, float Speed)
        {
            const float Life = (T-Start)/.53f;
            if (Life<0 || Life>1) return;
            const float Radius = 9+Speed*(1-FMath::Square(1-Life));
            for (int I=0;I<3;++I)
            {
                Brush.Arc(Center,F,R,Radius*(1-I*.06f),(4-I)*(1-Life)+.2f,
                    (I==0 ? Silver : Iris)*(1-Life),0,2*PI,128);
            }
        };
        Shock(ImpactTime,Witness-Origin-Z*45,640);
        Shock(EchoTime,Foot+Z*9,2600);
        for (int I=0;I<4;++I)
        {
            const float Radius = 48+I*18+Ease(0,1.6,D)*(I*I*130+38)+4*FMath::Sin(I+D);
            Brush.Arc(Foot,F,R,Radius,.7f+I*.21f,(I%2?Iris:Aqua)*(.49f+.4f*Rush),D*.14,2*PI,148);
        }
        for (int I=0;I<58;++I)
        {
            const float A = 2*PI*I/58+.14f*D;
            const FVector Unit = Radial(A);
            const float Radius = 73.f+Rush*23.f;
            Brush.Thread(Foot+Unit*Radius,Foot+Unit*(Radius+(I%3?16:37)),.68f,Silver*.59f,Clear);
        }
        // Volumetric points continue behind and in front of the silhouettes.
        for (int I=0; I<480; ++I)
        {
            const float Angle = Random.FRandRange(0,2*PI)+.105f*D;
            const FVector Dir = Radial(Angle);
            const float Far = Random.FRandRange(140,2680);
            const float H = FMath::Fmod(Random.FRandRange(0,930)+D*Random.FRandRange(8,50),930.f);
            const FVector P = Foot+Dir*Far+Z*H;
            const float Pulse = .47+.26*FMath::Sin(D*2+I);
            FLinearColor Tint = (I%2 ? Iris : Aqua)*Pulse;
            Brush.Glow(P,Random.FRandRange(.65,4.2),Tint,6);
            Brush.Thread(P,P-Z*(4+128*Release)-Dir*Rush*Far*.26,.56f,Tint,Clear);
        }
        if (Rush > 0)
        {
            for (int I=0; I<210; ++I)
            {
                const FVector Ray = Radial(Random.FRandRange(0,2*PI))+Z*Random.FRandRange(-.4,1.5);
                const FVector At = Z*28+Ray*(D*Random.FRandRange(530,2500));
                Brush.Thread(At,At-Ray*(120*Rush),1.2f,(I%3 ? Silver : Iris)*Rush,Clear);
            }
        }
        if (T>=UnveilTime)
        {
            for (const AGraveWalker* Zombie : AshGame(this)->Enemies)
            {
                if (!IsValid(Zombie)) continue;
                FVector P = Zombie->GetActorLocation()-Origin;
                const float Pulse = .64f+.2f*FMath::Sin(T*3+float(P.X));
                for (int I=0;I<2;++I)
                {
                    FVector Axis = Radial(D*.4+I*1.65);
                    FVector Axis2 = (.8*Radial(D*.4+I*1.65+HALF_PI)+Z*.6).GetSafeNormal();
                    Brush.Arc(P,Axis,Axis2,56+I*3,.85,(I ? Aqua : Iris)*Pulse,T*1.6+I,4.8,45);
                }
                Brush.Arc(P-Z*(P.Z+Origin.Z-2),F,R,46,1.4,Iris*Pulse);
            }
        }
    }
    // Each suspended body sheds opaque, irregular flakes at its travelling burn line.
    // Two batches keep the black silhouette separate from the additive purple fringe.
    if (T>=WitnessTime)
    {
        VigilFX::FBrush Debris(View);
        const FLinearColor Black(.003f,.001f,.009f), Violet(.10f,.008f,.24f);
        const FLinearColor Fire(.57f,.045f,1);
        for (int32 Index=0;Index<Captured.Num();++Index)
        {
            const auto* Target = Captured[Index].Get();
            if (!Target || Target->IsHidden() || Target->Consumed<=0) continue;
            const float Burned = Target->Consumed;
            const FVector Pivot = Target->GetActorLocation()-Origin;
            const float Height = FMath::Clamp((1.78f*Burned-.86f)*200.f,-90.f,93.f);
            const float Weight = Ease(.03,.24,Burned)*(1-Ease(.81,1,Burned));
            if (Weight < .001f) continue;
            const FVector Beam = Pivot+Z*Height;
            const int Count = T<UnveilTime ? 340 : 125;
            FRandomStream Seed(370+Index*260);
            for (int J=0;J<Count;++J)
            {
                const float Pulse = FMath::Frac(T*Seed.FRandRange(.82,1.48)+Seed.FRand());
                const float A = Seed.FRandRange(0,2*PI)+Pulse*2.35f;
                const FVector Drift = Radial(A);
                const FVector Spin = Radial(A+HALF_PI);
                const float Radius = Seed.FRandRange(8,32)+Pulse*Pulse*Seed.FRandRange(26,151);
                const float Alt = Seed.FRandRange(-24,17)+Pulse*Seed.FRandRange(18,164);
                const FVector P = Beam+Drift*Radius+Z*Alt+F*FMath::Square(Pulse)*93;
                const float S = Seed.FRandRange(.66,4.7)*Weight*FMath::Sin(PI*Pulse);
                const FVector Across = (X*FMath::Cos(A*2.)+Y*FMath::Sin(A*2.))*S;
                const FVector Tail = (Z+Spin*.67+Pulse*F*.85)*S*Seed.FRandRange(1.05,4.2);
                if (P.Z+Origin.Z < 1) continue;
                Debris.Quad(P-Across,P+Across*.69,P+Tail+Across*.21,P+Tail*1.25-Across*.55,Black,J%6 ? Black : Violet);
                if (J%3==0)
                {
                    Brush.Thread(P+Across*.78,P+Tail+Across*.2,.36*Weight,Fire*.97,Clear);
                    Brush.Glow(P+Tail,1.7*Weight,Iris*.55f,6);
                }
                if (J%9==0) Brush.Glow(P,13,Fire*(.135f*Weight),7);
            }
            // Wavering ink tendrils rise from the fracture, thinner toward their tips.
            for (int J=0;J<22;++J)
            {
                const float A = J*2*PI/22+T*.86f;
                const float H = 42+28*FMath::Sin(T*6+J*2);
                FVector Last = Beam+Radial(A)*17;
                for (int K=1;K<=8;K++)
                {
                    float Q = K/8.f;
                    FVector At = Beam+Z*H*Q+Radial(A+Q*1.6f)*(19+Q*18+6*FMath::Sin(T*13+Q*6+J));
                    if (Last.Z+Origin.Z>0)
                    {
                        Debris.Thread(Last,At,(1.05f-Q)*6*Weight,Black,Black);
                        Brush.Thread(Last+X*3,At+X*3,(1-Q)*.57f*Weight,Fire*.92f,Iris*.45f);
                    }
                    Last=At;
                }
            }
        }
        if (Debris.P.Num())
            Ash->CreateMeshSection_LinearColor(0,Debris.P,Debris.I,{},{},Debris.C,{},false,false);
        else if (Ash->GetNumSections()>0) Ash->ClearAllMeshSections();
    }
    const auto* Section = Stream->GetProcMeshSection(0);
    if (Section && Section->ProcVertexBuffer.Num()==Brush.P.Num() && Section->ProcIndexBuffer.Num()==Brush.I.Num())
        Stream->UpdateMeshSection_LinearColor(0,Brush.P,{},{},Brush.C,{},false);
    else Stream->CreateMeshSection_LinearColor(0,Brush.P,Brush.I,{},{},Brush.C,{},false,false);
}
