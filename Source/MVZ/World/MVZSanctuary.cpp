#include "World/MVZSanctuary.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace Sanctuary
{
    // One instanced draw group per mesh/material pair. Only collision hulls affect Recast.
    struct FPart
    {
        const TCHAR* Name;
        const TCHAR* Shape;
        const TCHAR* Finish;
        bool bShadow = true;
    };

    static const FPart Parts[] =
    {
        {TEXT("Firmament"),TEXT("/Engine/BasicShapes/Sphere.Sphere"),TEXT("Midnight"),false},
        {TEXT("Flagstones"),TEXT("Pavement"),TEXT("Pavement"),false},
        {TEXT("SolarDial"),TEXT("Astrolabe"),TEXT("Bronze"),false},
        {TEXT("EastWindow"),TEXT("Gable"),TEXT("Masonry")},
        {TEXT("WindowBays"),TEXT("Cloister"),TEXT("Masonry")},
        {TEXT("Ribs"),TEXT("Lancet"),TEXT("Granite")},
        {TEXT("Spandrels"),TEXT("Spandrel"),TEXT("Masonry")},
        {TEXT("Columns"),TEXT("Pier"),TEXT("Granite")},
        {TEXT("Buttresses"),TEXT("Block"),TEXT("Masonry")},
        {TEXT("Ashlar"),TEXT("Block"),TEXT("Granite")},
        {TEXT("Plinths"),TEXT("Slab"),TEXT("Basalt")},
        {TEXT("Caps"),TEXT("Moulding"),TEXT("Chalk")},
        {TEXT("Tombs"),TEXT("Bier"),TEXT("Granite")},
        {TEXT("Graves"),TEXT("Stela"),TEXT("Granite")},
        {TEXT("Irons"),TEXT("Pale"),TEXT("Iron")},
        {TEXT("Braziers"),TEXT("Brazier"),TEXT("Iron")},
        {TEXT("Coals"),TEXT("/Engine/BasicShapes/Sphere.Sphere"),TEXT("Coal"),false},
        {TEXT("Fire"),TEXT("Fire"),TEXT("Embers"),false},
        {TEXT("Sparks"),TEXT("/Engine/BasicShapes/Cube.Cube"),TEXT("Amber"),false},
        {TEXT("Trees"),TEXT("Yew"),TEXT("Bark")},
        {TEXT("WildGrass"),TEXT("Sedge"),TEXT("Sedge"),false},
        {TEXT("LeafLitter"),TEXT("Leaves"),TEXT("Autumn"),false},
        {TEXT("Debris"),TEXT("Scree"),TEXT("Granite")},
    };

    static const FVector Fireplaces[] = {
        {0,-1755,0}, {0,1755,0}, {1920,-1735,0}, {1920,1735,0},
        {-1920,-1755,0}, {-1920,1755,0}, {2640,-1010,0}, {2640,1010,0}
    };
}

AMVZSanctuary::AMVZSanctuary()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = .045f;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("ArenaOrigin"));
    RootComponent->SetMobility(EComponentMobility::Static);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> UnitCube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    // Keep the entire walkable surface in one uninstanced body. This also
    // gives Recast a solid source when it gathers a tile in the empty nave.
    auto* Floor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ContinuousFloor"));
    Floor->SetupAttachment(RootComponent);
    Floor->SetMobility(EComponentMobility::Static);
    Floor->SetStaticMesh(UnitCube.Object);
    Floor->SetRelativeLocation(FVector(0,0,-45));
    Floor->SetRelativeScale3D(FVector(2.*HalfLength,2.*HalfWidth,90.)/100.);
    Floor->SetCollisionProfileName(TEXT("BlockAll"));
    Floor->SetGenerateOverlapEvents(false);
    Floor->SetCanEverAffectNavigation(true);
    Floor->SetRenderInMainPass(false);
    Floor->SetRenderInDepthPass(false);
    Floor->SetCastShadow(false);
    Floor->SetAffectDistanceFieldLighting(false);

    Collision = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("WalkableFloorAndObstacles"));
    Collision->SetupAttachment(RootComponent);
    Collision->SetMobility(EComponentMobility::Static);
    Collision->SetStaticMesh(UnitCube.Object);
    Collision->SetCollisionProfileName(TEXT("BlockAll"));
    Collision->SetGenerateOverlapEvents(false);
    Collision->SetCanEverAffectNavigation(true);
    Collision->SetVisibility(true);
    Collision->SetRenderInMainPass(false);
    Collision->SetRenderInDepthPass(false);
    Collision->SetCastShadow(false);
    Collision->SetAffectDistanceFieldLighting(false);

    for (const auto& Part : Sanctuary::Parts)
    {
        const FName Key(Part.Name);
        auto* Group = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Key);
        Sculptures.Add(Key, Group);
        Group->SetupAttachment(RootComponent);
        Group->SetMobility(EComponentMobility::Static);
        Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Group->SetCanEverAffectNavigation(false);
        Group->SetGenerateOverlapEvents(false);
        Group->SetCastShadow(Part.bShadow);
        Group->SetAffectDistanceFieldLighting(Part.bShadow);
        Group->SetAffectDynamicIndirectLighting(Part.bShadow);
        Group->bDisallowNanite = !Part.bShadow;
    }

    auto* Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moonlight"));
    Moon->SetupAttachment(RootComponent);
    Moon->SetMobility(EComponentMobility::Movable);
    Moon->SetRelativeRotation(FRotator(-36,165,0));
    Moon->SetLightColor(FLinearColor(.52f,.69f,1.f));
    Moon->SetLightSourceAngle(3.2f);
    Moon->SetForwardShadingPriority(1);
    Moon->SetIntensity(2.7f);
    Moon->SetAtmosphereSunLight(false);
    Moon->SetDynamicShadowDistanceMovableLight(8400.f);

    auto* Fill = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("CloudBounce"));
    Fill->SetupAttachment(RootComponent);
    Fill->SetMobility(EComponentMobility::Movable);
    Fill->SetRelativeRotation(FRotator(-47,30,0));
    Fill->SetLightColor(FLinearColor(.68f,.78f,1.f));
    Fill->SetIntensity(.76f);
    Fill->SetCastShadows(false);
    Fill->SetAtmosphereSunLight(false);

    auto* Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("NightSky"));
    Sky->SetupAttachment(RootComponent);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->SkyDistanceThreshold = 25000;
    Sky->SetIntensity(1.05f);
    Sky->SetLowerHemisphereColor(FLinearColor(.028f,.036f,.06f));

    auto* Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Mist"));
    Fog->SetupAttachment(RootComponent);
    Fog->SetRelativeLocation(FVector(0,0,350));
    Fog->SetFogDensity(.069f);
    Fog->SetFogHeightFalloff(.29f);
    Fog->SetStartDistance(1640.f);
    Fog->SetFogMaxOpacity(.89f);
    Fog->SetFogCutoffDistance(37000.f);
    Fog->SetFogInscatteringColor(FLinearColor(.13f,.209f,.329f));
    Fog->SetSecondFogDensity(.025f);
    Fog->SetSecondFogHeightOffset(-310);
    Fog->SetSecondFogHeightFalloff(1.9f);
    Fog->SetVolumetricFog(false);

    auto* Grade = CreateDefaultSubobject<UPostProcessComponent>(TEXT("BlueHour"));
    Grade->SetupAttachment(RootComponent);
    Grade->bUnbound = true;
    auto& Look = Grade->Settings;
    Look.bOverride_AutoExposureMethod = true;
    Look.AutoExposureMethod = AEM_Manual;
    Look.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Look.AutoExposureApplyPhysicalCameraExposure = false;
    Look.bOverride_AutoExposureBias = true;
    Look.AutoExposureBias = -.38f;
    Look.bOverride_MotionBlurAmount = true;
    Look.MotionBlurAmount = 0;
    Look.bOverride_BloomIntensity = true;
    Look.BloomIntensity = .42f;
    Look.bOverride_LensFlareIntensity = true;
    Look.LensFlareIntensity = 0;
    Look.bOverride_VignetteIntensity = true;
    Look.VignetteIntensity = .34f;

    for (const FVector& Spot : Sanctuary::Fireplaces)
    {
        auto* Fire = CreateDefaultSubobject<UPointLightComponent>(
            FName(*FString::Printf(TEXT("Firelight_%02d"),Flames.Num())));
        Flames.Add(Fire);
        Fire->SetupAttachment(RootComponent);
        Fire->SetMobility(EComponentMobility::Movable);
        Fire->SetRelativeLocation(Spot+FVector(0,0,192));
        Fire->SetLightColor(FLinearColor(1.f,.35f,.078f));
        Fire->SetIntensityUnits(ELightUnits::Lumens);
        Fire->SetIntensity(FireLightFlux);
        Fire->SetSourceRadius(42.f);
        Fire->SetAttenuationRadius(730.f);
        Fire->SetCastShadows(false);
    }
}

// Keep editable assets out of the class default object. The level stores
// the references, and a freshly placed or older actor can rebuild them.
void AMVZSanctuary::ResolveSculptures()
{
    for (const auto& Part : Sanctuary::Parts)
    {
        UInstancedStaticMeshComponent* Group = Sculptures.FindRef(FName(Part.Name));
        if (!Group) continue;
        const FString MeshPath = Part.Shape[0]=='/' ? FString(Part.Shape) :
            FString::Printf(TEXT("/Game/MVZ/World/Meshes/SM_%s.SM_%s"), Part.Shape,Part.Shape);
        const FString MatPath = FString::Printf(TEXT("/Game/MVZ/World/Materials/M_%s.M_%s"), Part.Finish,Part.Finish);
        if (!Group->GetStaticMesh())
            Group->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*MeshPath));
        Group->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,*MatPath));
        Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Group->SetCanEverAffectNavigation(false);
    }
}

void AMVZSanctuary::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    ResolveSculptures();
}

void AMVZSanctuary::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    FireTime += DeltaSeconds;
    for (int32 I=0; I<Flames.Num(); ++I)
    {
        const float Pulse = .08f*FMath::Sin(FireTime*11.91f+I*3.1f)
                          + .065f*FMath::Sin(FireTime*21.2f-I*1.29f)
                          + .14f*FMath::PerlinNoise1D(FireTime*3.31f+I*7.7f);
        Flames[I]->SetIntensity(FireLightFlux*(1.f+Pulse));
    }
}

void AMVZSanctuary::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ResolveSculptures();

    FRandomStream Random(RuinSeed);
    auto R = [&Random](float A, float B) { return double(Random.FRandRange(A,B)); };
    TMap<FName,TArray<FTransform>> Draw;
    auto Put = [&Draw](const TCHAR* Name, FVector Centre, FVector Scale, double Yaw=0., double Tilt=0., double Roll=0.)
    {
        Draw.FindOrAdd(FName(Name)).Emplace(FRotator(Tilt,Yaw,Roll),Centre,Scale);
    };
    TArray<FTransform> Hulls;
    auto Box = [&Hulls](FVector Centre, FVector Size, double Yaw=0.)
    {
        Hulls.Emplace(FRotator(0,Yaw,0),Centre,Size/100.);
    };
    auto Scatter = [&](FVector Centre,double Extent,int32 Count)
    {
        for (int32 I=0; I<Count; ++I)
        {
            const FVector Offset = Centre+FVector(R(-Extent,Extent),R(-Extent,Extent),0);
            Put(TEXT("LeafLitter"),Offset+FVector(0,0,1.1),FVector(R(.55,1.1)),R(0,360));
            if (I % 3 == 0) Put(TEXT("WildGrass"),Offset,FVector(R(.4,1.32)),R(0,360));
            if (I % 4 == 0) Put(TEXT("Debris"),Offset,FVector(R(.35,.91)),R(0,360));
        }
    };
    Put(TEXT("Firmament"),FVector::ZeroVector,FVector(1500));
    Put(TEXT("Flagstones"),FVector::ZeroVector,FVector::OneVector);
    Put(TEXT("SolarDial"),{420,0,1.1},FVector(1.04));

    // The eastern choir. Keep the trefoil windows open to the silhouette of the forest.
    Put(TEXT("EastWindow"),{3250,0,74},{1.17,1.1,1.03},90);
    for (int32 I=0; I<5; ++I)
    {
        const double X=3030.+I*51, Z=7.+I*14;
        Put(TEXT("Caps"),{X,0,Z},{.58,18.3,.14});
        Box({X,0,Z-5},{53,1830,24});
    }
    for (const double Side : {-1.,1.})
    {
        Box({Side*(HalfLength+40),0,140},{80,HalfWidth*2+160,280});
        Box({0,Side*(HalfWidth+40),140},{HalfLength*2,80,280});
        Put(TEXT("WindowBays"),{3260,Side*717,70},{1.04,.98,1.07},90);
        for (const double Offset : {441.,950.})
        {
            const double Height = Offset<500 ? 1310. : 1080.;
            Put(TEXT("Buttresses"),{3240,Side*Offset,Height*.5},{1.6,1.38,Height/100});
            Put(TEXT("Columns"),{3158,Side*Offset,62},{.65,.65,(Height-72)/550});
            Box({3160,Side*Offset,360},{120,116,720});
            for (double Z=Height; Z<Height+R(40,170); Z+=38)
                Put(TEXT("Ashlar"),{3230,Side*Offset,Z},{1.39,1.11,.36},R(-5,5));
        }
        // Two ruined open arcades. The outer paths beyond them stay navigable.
        for (int32 I=-4; I<=4; ++I)
        {
            const double X=I*755., Y=Side*2010.;
            const bool bBroken = I == (Side>0 ? -3 : 2);
            const double Height = bBroken ? 238. : 421.;
            Put(TEXT("Columns"),{X,Y,0},{.85,.85,Height/550});
            Box({X,Y,Height*.5},{130,130,Height});
            Scatter({X,Y,0},161,14);
            if (!bBroken)
            {
                const double Top = R(870,1150);
                Put(TEXT("Buttresses"),{X,Y,(Height+Top)*.5},{1.41,1.8,(Top-Height)/100});
                Put(TEXT("Caps"),{X,Y,Height},{1.87,1.95,.32});
                for (int32 J=0; J<4; ++J)
                    Put(TEXT("Ashlar"),{X+R(-37,37),Y+R(-42,42),Top+R(4,51)},
                        {R(.55,.79),R(.68,1.1),R(.4,.83)},R(-4,4));
                // Dried creepers cascade below some of the corbels.
                for (int32 J=0; J<(I%2 ? 2 : 5); ++J)
                {
                    const double U=X+R(-56,56);
                    const int32 Count=Random.RandRange(4,13);
                    for (int32 N=0; N<Count; ++N)
                        Put(TEXT("LeafLitter"),{U+14*FMath::Sin(N*.61),Y-Side*94,815.-N*37},
                            FVector(.92),Side*R(-10,10),0,88);
                }
            }
            if (I==4 || bBroken || I+1==(Side>0 ? -3 : 2)) continue;
            const double Mid = X+377.5;
            Put(TEXT("Ribs"),{Mid,Y,421},{.944,.81,.56});
            Put(TEXT("Spandrels"),{Mid,Y,421},{.944,.91,.56});
            for (int32 K=-4; K<=4; ++K)
            {
                for (int32 L=0; L<Random.RandRange(1,4); ++L)
                    Put(TEXT("Ashlar"),{Mid+K*81,Y,845.+L*38},{.81,.95,.38},R(-2,2));
            }
        }

        // Low parapet, ironwork and ruined walls around the elevated cemetery.
        for (int32 Axis=0; Axis<2; ++Axis)
        {
            for (int32 I=-13; I<=13; ++I)
            {
                if (Axis==1 && (FMath::Abs(I)>11 || (Side>0 && FMath::Abs(I)<5))) continue;
                const double U=I*236.;
                const double Yaw=90.*Axis;
                FVector Base=Axis==0 ? FVector(U,Side*2740,0) : FVector(Side*3240,U,0);
                const double H=I%4==0 ? R(380,700) : R(80,115);
                Put(TEXT("Buttresses"),Base+FVector(0,0,H*.5),{2.38,1.1,H/100},Yaw);
                Put(TEXT("Caps"),Base+FVector(0,0,H),{2.43,1.24,.15},Yaw);
                if (H<150) Put(TEXT("Irons"),Base+FVector(0,0,H),FVector(1),Yaw);
                else Scatter(Base,140,9);
            }
        }

        for (double X : {-2380.,-525.,845.,2240.})
        {
            const double Y=Side*(X>500 && X<1300 ? 1160. : 1480.);
            const double Angle=R(-11,11);
            Put(TEXT("Tombs"),{X,Y,0},FVector(1.18),Angle);
            Box({X,Y,65},{285,133,130},Angle);
            Scatter({X,Y,0},158,13);
        }
        for (int32 I=0; I<18; ++I)
        {
            const double X=-2910.+I*334, Y=Side*R(2555,2630), S=R(.71,1.24);
            Put(TEXT("Graves"),{X,Y,-3},FVector(S),R(-15,15),R(-11,11),R(-8,8));
            Box({X,Y,60*S},{66*S,42*S,120*S});
            Scatter({X,Y,0},72,4);
        }
        // Distant leafless yews, placed in two staggered rows to pick up aerial perspective.
        for (int32 I=0; I<21; ++I)
        {
            const double X=R(-8500,8500), Y=Side*R(4800,8900);
            Put(TEXT("Trees"),{X,Y,-95},FVector(R(1.04,1.89)),R(0,360),R(-9,9));
            if (FMath::Abs(X)>2420 || Side<0)
                Put(TEXT("Trees"),{Y+Side*630,X,-125},FVector(R(1.11,1.98)),R(0,360),R(-5,5));
        }
        Put(TEXT("Trees"),{4760,Side*2450,-32},FVector(1.67),R(0,180));
    }

    for (const FVector& Spot : Sanctuary::Fireplaces)
    {
        Box(Spot+FVector(0,0,77),{107,107,154});
        Put(TEXT("Plinths"),Spot+FVector(0,0,10),{1.27,1.27,.20});
        Put(TEXT("Ashlar"),Spot+FVector(0,0,62),{.98,.98,.91});
        Put(TEXT("Caps"),Spot+FVector(0,0,111),{1.19,1.19,.13});
        Put(TEXT("Braziers"),Spot+FVector(0,0,117),FVector(.85));
        Put(TEXT("Coals"),Spot+FVector(0,0,142),{.69,.69,.19});
        Put(TEXT("Fire"),Spot+FVector(0,0,140),{.91,.91,.87},R(0,360));
        for (int32 I=0; I<31; ++I)
        {
            const double H=R(167,300);
            Put(TEXT("Sparks"),Spot+FVector(R(-42,42)+(H-190)*.17,R(-39,39),H),
                {.011,.011,R(.014,.049)},R(0,180),R(0,20));
        }
        Scatter(Spot,121,15);
    }
    for (int32 I=0; I<174; ++I)
    {
        const double X=R(-2800,2800),Y=R(-1880,1880);
        if (FVector2D(X-420,Y).SizeSquared()>745.*745.)
            Put(TEXT("LeafLitter"),{X,Y,.7},FVector(R(.5,.91)),R(0,360));
    }

    for (auto& Pair : Sculptures)
    {
        Pair.Value->ClearInstances();
        if (auto* Poses = Draw.Find(Pair.Key))
            Pair.Value->AddInstances(*Poses,false,false,false);
    }
    Collision->ClearInstances();
    Collision->AddInstances(Hulls,false,false,true);
    for (UPointLightComponent* Flame : Flames)
        Flame->SetIntensity(FireLightFlux);
}
