#include "DHEnvironment.h"

#include "DHAssetSettings.h"
#include "DHGameState.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Scalability.h"
#include "Sound/SoundBase.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/World.h"

static TAutoConsoleVariable<int32> CVarRainMask(TEXT("dh.RainMask"), 1, TEXT("1: rain stays out from under roofs (top-down depth capture), 0: rain everywhere"));

namespace
{
	/** The rain mask: 40 m around the camera, from 25 m above it. */
	constexpr float MaskWidth = 4096.f;
	constexpr float MaskHeight = 2500.f;
	constexpr float MaskDepthRange = 10000.f;
}

ADHEnvironment::ADHEnvironment()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetAtmosphereSunLight(true);
	Sun->SetIntensity(6.f);
	Sun->SetDynamicShadowDistanceMovableLight(9000.f);

	Sky = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	SkyLight->SetIntensity(1.f);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(RootComponent);
	Fog->SetFogDensity(0.02f);
	// no haze inside rooms: the fog starts a street's width away
	Fog->SetStartDistance(1200.f);

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(RootComponent);
	PostProcess->bUnbound = true;
	// Clamp auto exposure so nights actually get dark (flashlights matter)
	PostProcess->Settings.bOverride_AutoExposureMinBrightness = true;
	PostProcess->Settings.AutoExposureMinBrightness = 0.8f;
	PostProcess->Settings.bOverride_AutoExposureMaxBrightness = true;
	PostProcess->Settings.AutoExposureMaxBrightness = 3.f;
	PostProcess->Settings.bOverride_AutoExposureBias = true;
	PostProcess->Settings.AutoExposureBias = 0.f;
	PostProcess->Settings.bOverride_VignetteIntensity = true;
	PostProcess->Settings.VignetteIntensity = 0.5f;
	PostProcess->Settings.bOverride_ColorSaturation = true;
	PostProcess->Settings.ColorSaturation = FVector4(0.85f, 0.85f, 0.85f, 1.f); // washed-out post-apocalyptic grade

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(RootComponent);
	Clouds->SetVisibility(false); // switched on in SetupWeather where the hardware can afford it

	RainDepth = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("RainDepth"));
	RainDepth->SetupAttachment(RootComponent);
	RainDepth->SetUsingAbsoluteLocation(true);
	RainDepth->SetUsingAbsoluteRotation(true);
	// straight down, image right = +X and image down = +Y, as the rain materials read it
	RainDepth->SetWorldRotation(FRotator(-90.f, -90.f, 0.f));
	RainDepth->ProjectionType = ECameraProjectionMode::Orthographic;
	RainDepth->OrthoWidth = MaskWidth;
	RainDepth->CaptureSource = ESceneCaptureSource::SCS_SceneDepth;
	RainDepth->bCaptureEveryFrame = false;
	RainDepth->bCaptureOnMovement = false;
	RainDepth->ShowFlags.SetParticles(false);
	RainDepth->ShowFlags.SetSkeletalMeshes(false);
	RainDepth->ShowFlags.SetFog(false);
	RainDepth->ShowFlags.SetAtmosphere(false);
	RainDepth->ShowFlags.SetTranslucency(false);
	RainDepth->ShowFlags.SetDynamicShadows(false);
	RainDepth->ShowFlags.SetPostProcessing(false);
}

void ADHEnvironment::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() != NM_DedicatedServer)
	{
		SetupWeather();
	}
}

void ADHEnvironment::SetupWeather()
{
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	const bool bMobile = GetWorld()->GetFeatureLevel() < ERHIFeatureLevel::SM5;

	RainParams = DHAssets::Load(Art->RainParameters);
	// phones skip the depth capture: the mask is switched off and rain fades out under roofs instead
	if (bMobile)
	{
		if (UMaterialParameterCollectionInstance* Params = RainParams ? GetWorld()->GetParameterCollectionInstance(RainParams) : nullptr)
		{
			Params->SetVectorParameterValue(TEXT("CaptureLocation"), FLinearColor(1e7f, 1e7f, 0.f, 0.f));
		}
	}
	else if (UTextureRenderTarget2D* Target = DHAssets::Load(Art->RainDepthTarget))
	{
		const int32 Res = 512;
		Target->RenderTargetFormat = RTF_R16f;
		Target->ClearColor = FLinearColor(60000.f, 0.f, 0.f, 0.f); // nothing above anywhere until the first capture
		Target->ResizeTarget(Res, Res);
		RainDepth->TextureTarget = Target;
	}

	auto MakeRain = [this](UParticleSystem* Template) -> UParticleSystemComponent*
	{
		if (!Template)
		{
			return nullptr;
		}
		UParticleSystemComponent* FX = NewObject<UParticleSystemComponent>(this);
		FX->bAutoActivate = false;
		FX->bAutoDestroy = false;
		FX->SetUsingAbsoluteLocation(true);
		FX->SetUsingAbsoluteRotation(true);
		FX->SetTemplate(Template);
		FX->RegisterComponent();
		return FX;
	};
	RainFX = MakeRain(DHAssets::Load(Art->RainFX));
	HeavyFX = MakeRain(DHAssets::Load(Art->HeavyRainFX));
	MistFX = MakeRain(DHAssets::Load(Art->StormRainFX));
	bMobileWeather = bMobile;

	auto MakeLoop = [this](USoundBase* Sound) -> UAudioComponent*
	{
		UAudioComponent* Audio = Sound ? UGameplayStatics::CreateSound2D(this, Sound, 1.f, 1.f, 0.f, nullptr, false, false) : nullptr;
		if (Audio)
		{
			Audio->bAutoDestroy = false;
		}
		return Audio;
	};
	RainSound = MakeLoop(DHAssets::Load(Art->RainSound));
	WindSound = MakeLoop(DHAssets::Load(Art->WindSound));
	BirdSound = MakeLoop(DHAssets::Load(Art->DayAmbience));
	BreezeSound = MakeLoop(DHAssets::Load(Art->BreezeAmbience));
	NightSound = MakeLoop(DHAssets::Load(Art->NightAmbience));

	// volumetric clouds cost too much on phones and on low settings
	UMaterialInterface* CloudMat = DHAssets::Load(Art->CloudMaterial);
	if (CloudMat && !bMobile && Scalability::GetQualityLevels().EffectsQuality >= 2)
	{
		CloudMID = UMaterialInstanceDynamic::Create(CloudMat, this);
		Clouds->SetMaterial(CloudMID);
		Clouds->SetVisibility(true);
	}
	// stars and the moon on a dome around the camera
	UStaticMesh* DomeMesh = DHAssets::Load(Art->SkyDome);
	UMaterialInterface* DomeMat = DHAssets::Load(Art->SkyDomeMaterial);
	if (DomeMesh && DomeMat)
	{
		Dome = NewObject<UStaticMeshComponent>(this);
		Dome->SetUsingAbsoluteLocation(true);
		Dome->SetUsingAbsoluteRotation(true);
		Dome->SetUsingAbsoluteScale(true);
		Dome->SetStaticMesh(DomeMesh);
		Dome->SetWorldScale3D(FVector(40.f)); // 50 km: past everything in the city
		Dome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Dome->SetCastShadow(false);
		Dome->bAffectDistanceFieldLighting = false;
		Dome->bVisibleInReflectionCaptures = true;
		DomeMID = UMaterialInstanceDynamic::Create(DomeMat, this);
		Dome->SetMaterial(0, DomeMID);
		Dome->RegisterComponent();
	}
	bWeatherReady = true;
}

void ADHEnvironment::UpdateRainMask(const FVector& CameraLocation, bool bForce)
{
	UTextureRenderTarget2D* Target = Cast<UTextureRenderTarget2D>(RainDepth->TextureTarget);
	if (!Target)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (!bForce && FVector::DistSquared(CameraLocation, LastMaskCapture) < FMath::Square(150.f) && Now < MaskCaptureTimer)
	{
		return;
	}
	LastMaskCapture = CameraLocation;
	if (CVarRainMask.GetValueOnGameThread() == 0)
	{
		if (UMaterialParameterCollectionInstance* Params = RainParams ? GetWorld()->GetParameterCollectionInstance(RainParams) : nullptr)
		{
			Params->SetVectorParameterValue(TEXT("CaptureLocation"), FLinearColor(1e7f, 1e7f, 0.f, 0.f)); // the mask covers nothing
		}
		return;
	}
	MaskCaptureTimer = Now + 1.5f; // also now and then for doors, walls and roofs that were built or broken
	// snapped to whole texels so roof edges do not crawl as you walk
	const float Texel = MaskWidth / FMath::Max(1, Target->SizeX);
	const FVector At(FMath::GridSnap(CameraLocation.X, Texel), FMath::GridSnap(CameraLocation.Y, Texel), CameraLocation.Z + MaskHeight);
	RainDepth->SetWorldLocation(At);
	RainDepth->CaptureScene();
	if (UMaterialParameterCollectionInstance* Params = RainParams ? GetWorld()->GetParameterCollectionInstance(RainParams) : nullptr)
	{
		Params->SetVectorParameterValue(TEXT("CaptureLocation"), FLinearColor(At.X, At.Y, At.Z, 0.f));
		Params->SetScalarParameterValue(TEXT("OrthoScale"), MaskWidth);
		Params->SetScalarParameterValue(TEXT("DepthRange"), MaskDepthRange);
		Params->SetScalarParameterValue(TEXT("DepthMaskResolution"), (float)Target->SizeX);
		Params->SetScalarParameterValue(TEXT("PuddleBlurDistance"), 1.5f);
		Params->SetScalarParameterValue(TEXT("UseCollisionFloorLevel"), 0.f);
	}
}

void ADHEnvironment::TickWeather(float DeltaSeconds, const ADHGameState* GS, const FVector& CameraLocation)
{
	if (!bWeatherReady || !GS)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const float Rain = GS->Rain;

	// under a roof? (rain and wind sound muffled)
	IndoorCheckTimer -= DeltaSeconds;
	if (IndoorCheckTimer <= 0.f)
	{
		IndoorCheckTimer = 0.25f;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DHRoofCheck), false);
		if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			Params.AddIgnoredActor(PC->GetPawn());
		}
		// straight up and four ways slanted: a skylight or a window does not make a room outdoors
		static const FVector Rays[] = { FVector(0.f, 0.f, 1.f), FVector(0.57f, 0.f, 0.82f), FVector(-0.57f, 0.f, 0.82f), FVector(0.f, 0.57f, 0.82f), FVector(0.f, -0.57f, 0.82f) };
		int32 Covered = 0;
		for (const FVector& Ray : Rays)
		{
			FHitResult Hit;
			Covered += GetWorld()->LineTraceSingleByChannel(Hit, CameraLocation, CameraLocation + Ray * 3000.f, ECC_Visibility, Params) ? 1 : 0;
		}
		IndoorTarget = FMath::Clamp((Covered - 1) / 3.f, 0.f, 1.f);
	}
	Indoor = FMath::FInterpConstantTo(Indoor, IndoorTarget, DeltaSeconds, 2.f);

	// rain around the camera: amount, slant with the wind, brightness with the light
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	const bool bRaining = Rain > 0.05f;
	// without the roof mask (phones) the rain stops around you under a roof, and spawns less on the way in
	const float Shelter = bMobileWeather ? 1.f - Indoor : 1.f;
	const bool bShowRain = bRaining && Shelter > 0.4f;
	const FVector WindDir = FVector(0.8f, 0.6f, 0.f);
	const float Light = FMath::Clamp(SkyLight->Intensity, 0.05f, 0.8f);
	auto Run = [&CameraLocation](UParticleSystemComponent* FX, bool bOn)
	{
		if (!FX)
		{
			return false;
		}
		FX->SetWorldLocation(CameraLocation);
		if (bOn && !FX->IsActive())
		{
			FX->Activate(true);
		}
		else if (!bOn && FX->IsActive())
		{
			FX->Deactivate();
		}
		return bOn;
	};
	if (Run(HeavyFX, bShowRain))
	{
		HeavyFX->SetFloatParameter(TEXT("RainDensity"), Rain * Shelter * (bMobileWeather ? 3500.f : 20000.f));
		HeavyFX->SetVectorParameter(TEXT("RainVelocity"), WindDir * GS->Wind * 1400.f + FVector(0.f, 0.f, -4000.f));
		HeavyFX->SetColorParameter(TEXT("RainColor"), FLinearColor(Light, Light * 1.03f, Light * 1.08f));
	}
	if (Run(RainFX, bShowRain))
	{
		RainFX->SetFloatParameter(TEXT("SplashDensity"), Rain * Shelter * (bMobileWeather ? 40.f : 120.f));
		RainFX->SetColorParameter(TEXT("RainColor"), FLinearColor(Light, Light * 1.03f, Light * 1.08f));
	}
	const float MistAmount = FMath::Max(GS->Mist, GS->Weather == EDHWeather::Storm ? Rain : 0.f);
	if (Run(MistFX, MistAmount > 0.25f && Shelter > 0.4f))
	{
		MistFX->SetFloatParameter(TEXT("MistDensity"), MistAmount * Shelter * (bMobileWeather ? 2.f : 5.f));
		MistFX->SetVectorParameter(TEXT("MistVelocity"), WindDir * (80.f + GS->Wind * 600.f));
	}
	if (bRaining && !bMobileWeather)
	{
		UpdateRainMask(CameraLocation, false);
	}

	// rain and wind loops
	auto Loop = [](UAudioComponent* Audio, float Volume)
	{
		if (!Audio)
		{
			return;
		}
		if (Volume > 0.01f)
		{
			if (!Audio->IsPlaying())
			{
				Audio->Play();
			}
			Audio->SetVolumeMultiplier(Volume);
		}
		else if (Audio->IsPlaying())
		{
			Audio->Stop();
		}
	};
	const float Muffle = FMath::Lerp(1.f, 0.35f, Indoor);
	Loop(RainSound, Rain * Muffle);
	const float WindLoop = FMath::Clamp((GS->Wind - 0.3f) / 0.7f, 0.f, 1.f);
	Loop(WindSound, WindLoop * 0.7f * Muffle);

	// the city's own sound: birds by day (not in the rain, not while the horde is out), a calm breeze when the
	// weather's wind is low, a hollow wind at night, and now and then something far off
	{
		const float T = GS->TimeOfDay;
		const float Dark = T >= 19.5f || T < 4.5f ? 1.f : T >= 18.f ? (T - 18.f) / 1.5f : T < 6.f ? (6.f - T) / 1.5f : 0.f;
		const bool bHorde = GS->Phase == EDHPhase::Horde;
		const float Dry = 1.f - FMath::Clamp(Rain * 1.5f, 0.f, 1.f);
		BirdsFade = FMath::FInterpConstantTo(BirdsFade, bHorde ? 0.f : 1.f, DeltaSeconds, bHorde ? 0.5f : 0.02f);
		Loop(BirdSound, (1.f - Dark) * Dry * BirdsFade * 0.3f * Muffle);
		Loop(BreezeSound, (1.f - WindLoop) * 0.2f * Muffle);
		Loop(NightSound, Dark * (1.f - 0.5f * WindLoop) * 0.35f * Muffle);

		if (NextAmbientShot <= 0.f)
		{
			NextAmbientShot = Now + FMath::FRandRange(10.f, 20.f);
		}
		else if (Now >= NextAmbientShot)
		{
			NextAmbientShot = Now + (Dark > 0.5f ? FMath::FRandRange(9.f, 20.f) : FMath::FRandRange(20.f, 45.f));
			// at night a moan from far away, never while the real horde is out
			const bool bMoan = !bHorde && Dark > 0.5f && Art->ZombieGrowls.Num() > 0 && FMath::FRand() < 0.6f;
			const TArray<TSoftObjectPtr<USoundBase>>& Pool = bMoan ? Art->ZombieGrowls : Art->AmbientOneShots;
			if (Pool.Num() > 0)
			{
				const float Dist = bMoan ? FMath::FRandRange(4500.f, 7000.f) : FMath::FRandRange(1800.f, 4000.f);
				const FVector At = CameraLocation + FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() * Dist;
				DHAssets::PlaySound3D(this, DHAssets::Load(Pool[FMath::RandHelper(Pool.Num())]), At, bMoan ? 9000.f : 5000.f, (bMoan ? 0.55f : 0.5f) * Muffle,
					bMoan ? FMath::FRandRange(0.8f, 1.1f) : 1.f);
			}
		}
	}

	// thunder: close strikes flash first, the clap follows (sound is slower than light); far ones only rumble
	if (GS->Weather == EDHWeather::Storm && Rain > 0.6f)
	{
		if (NextThunder <= 0.f)
		{
			NextThunder = Now + FMath::FRandRange(3.f, 8.f);
		}
		else if (Now >= NextThunder)
		{
			NextThunder = Now + FMath::FRandRange(8.f, 22.f);
			const float Delay = FMath::FRandRange(0.2f, 4.f);
			bThunderFar = Delay > 2.5f;
			FlashStart = bThunderFar ? -10.f : Now;
			ThunderAt = Now + Delay;
			ThunderVolume = FMath::Lerp(1.f, 0.5f, Delay / 4.f);
			UE_LOG(LogTemp, Log, TEXT("DHTest thunder in %.1f s%s"), Delay, bThunderFar ? TEXT(" (far)") : TEXT(""));
		}
	}
	else
	{
		NextThunder = 0.f;
	}
	if (ThunderAt > 0.f && Now >= ThunderAt)
	{
		ThunderAt = -1.f;
		USoundBase* Clap = nullptr;
		if (bThunderFar && !Art->DistantThunderSound.IsNull())
		{
			Clap = DHAssets::Load(Art->DistantThunderSound);
		}
		else if (Art->ThunderSounds.Num() > 0)
		{
			Clap = DHAssets::Load(Art->ThunderSounds[FMath::RandHelper(Art->ThunderSounds.Num())]);
		}
		if (Clap)
		{
			UGameplayStatics::PlaySound2D(this, Clap, ThunderVolume * FMath::Lerp(1.f, 0.6f, Indoor));
		}
	}

	// stars come out when the sun is gone and the sky is clear; the moon sits where the moon light comes from
	if (Dome)
	{
		Dome->SetWorldLocation(CameraLocation);
		const float T = GS->TimeOfDay;
		const float NightAmount = T >= 19.5f || T < 4.5f ? 1.f : T >= 18.f ? (T - 18.f) / 1.5f : T < 6.f ? (6.f - T) / 1.5f : 0.f;
		const float Clear = 1.f - FMath::Clamp(GS->Cloud * 1.2f, 0.f, 1.f);
		DomeMID->SetScalarParameterValue(TEXT("StarsMult"), NightAmount * Clear);
		const FVector MoonDir = -Sun->GetForwardVector();
		DomeMID->SetVectorParameterValue(TEXT("MoonVector"), FLinearColor(MoonDir.X, MoonDir.Y, MoonDir.Z, 0.f));
		DomeMID->SetScalarParameterValue(TEXT("MoonOpacity"), MoonFade * FMath::Clamp(1.f - GS->Cloud * 1.1f, 0.f, 1.f));
		DomeMID->SetScalarParameterValue(TEXT("DirectionalLightIntensity"), Sun->Intensity);
	}

	// cloud cover and colour
	if (CloudMID)
	{
		const float Overcast = GS->Cloud;
		// scattered clouds, then big masses, and only rain closes the sky completely
		CloudMID->SetScalarParameterValue(TEXT("CloudsFill"), FMath::Lerp(0.35f, 0.6f, FMath::Min(Overcast / 0.75f, 1.f)) + 0.35f * FMath::Max(0.f, (Overcast - 0.75f) / 0.25f));
		CloudMID->SetScalarParameterValue(TEXT("MaxCloudCover"), 0.9f);
		CloudMID->SetScalarParameterValue(TEXT("Cloud Density"), FMath::Lerp(0.2f, 0.45f, Overcast));
		CloudMID->SetVectorParameterValue(TEXT("CloudColor"), FMath::Lerp(FLinearColor::White, FLinearColor(0.32f, 0.34f, 0.37f), FMath::Max(Rain, Overcast * 0.5f)));
	}
}

void ADHEnvironment::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	const float T = GS ? GS->TimeOfDay : 12.f;
	FVector CameraLocation = FVector::ZeroVector;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			CameraLocation = PC->PlayerCameraManager->GetCameraLocation();
		}
	}
	// Twilight: after sunset the light lingers until 19:30, and it returns from 04:30, so day and night blend
	// into each other instead of switching at 18:00 and 06:00.
	const float Night = (T >= 6.f && T < 18.f) ? 0.f
		: (T >= 18.f && T < 19.5f) ? FMath::SmoothStep(18.f, 19.5f, T)
		: (T >= 4.5f && T < 6.f) ? 1.f - FMath::SmoothStep(4.5f, 6.f, T)
		: 1.f;
	const bool bDay = Night < 0.5f;
	// the directional light is the sun from 04:30 to 19:30 (resting at the horizon while it is down), else the moon
	const bool bSunLight = T >= 4.5f && T < 19.5f;

	// Day: sun from horizon (6h) over zenith (12h) to horizon (18h). Night: a dim blue moon on the same arc.
	const float Arc = bSunLight ? FMath::Clamp((T - 6.f) / 12.f, 0.f, 1.f) : FMath::Fmod(T + 6.f, 24.f) / 12.f;
	const float Pitch = -FMath::Sin(Arc * PI) * 75.f - 2.f;
	const float Yaw = FMath::Lerp(-90.f, 90.f, Arc);
	Sun->SetWorldRotation(FRotator(Pitch, Yaw, 0.f));

	// Smooth intensity around dusk/dawn
	const float SunUp = bSunLight ? FMath::Clamp(FMath::Sin(Arc * PI) * 3.f, 0.f, 1.f) : 0.f;
	if (bSunLight)
	{
		// the sun's warm glow fades out with the twilight
		Sun->SetIntensity(FMath::Lerp(0.6f, 6.f, SunUp) * (1.f - Night));
		Sun->SetLightColor(FLinearColor::LerpUsingHSV(FLinearColor(1.f, 0.55f, 0.3f), FLinearColor(1.f, 0.96f, 0.9f), SunUp));
	}
	else
	{
		// the moon rises out of nothing an hour after the twilight and sets an hour before it
		MoonFade = T >= 12.f ? FMath::Clamp(T - 19.5f, 0.f, 1.f) : FMath::Clamp(4.5f - T, 0.f, 1.f);
		Sun->SetIntensity(0.4f * MoonFade);
		Sun->SetLightColor(FLinearColor(0.45f, 0.55f, 1.f));
	}
	if (bSunLight) MoonFade = 0.f;
	SkyLight->SetIntensity(FMath::Lerp(FMath::Lerp(0.3f, 1.f, SunUp), 0.08f, Night));
	// by day the eye adapts when you step into a building; nights stay dark
	PostProcess->Settings.AutoExposureMinBrightness = FMath::Lerp(FMath::Lerp(0.8f, 0.15f, SunUp), 0.8f, Night);
	Fog->SetFogDensity(FMath::Lerp(0.02f, 0.045f, Night));
	// the air goes from day blue over a dusky violet to night
	const FLinearColor DayAir(0.45f, 0.5f, 0.55f), DuskAir(0.22f, 0.16f, 0.18f), NightAir(0.02f, 0.03f, 0.05f);
	Fog->SetFogInscatteringColor(Night < 0.5f ? FMath::Lerp(DayAir, DuskAir, Night * 2.f) : FMath::Lerp(DuskAir, NightAir, Night * 2.f - 1.f));

	// weather: clouds dim the sun and grey the sky, rain and mist thicken the air
	if (GS)
	{
		const float Overcast = FMath::Clamp(GS->Cloud, 0.f, 1.f);
		const float Wet = FMath::Max(GS->Rain, GS->Mist);
		Sun->SetIntensity(Sun->Intensity * (1.f - (bDay ? 0.8f : 0.85f) * Overcast));
		// an overcast sky is a big soft lamp: less sun, but the sky light keeps rooms readable
		SkyLight->SetIntensity(SkyLight->Intensity * (1.f + 0.5f * Overcast));
		if (bDay)
		{
			Sun->SetLightColor(FMath::Lerp(Sun->GetLightColor(), FLinearColor(0.75f, 0.8f, 0.88f), Overcast * 0.6f));
			// rain clouds make a dark grey day, mist a pale one (fading into the twilight's air)
			FLinearColor Air = FMath::Lerp(FLinearColor(0.45f, 0.5f, 0.55f), FLinearColor(0.2f, 0.22f, 0.24f), Overcast);
			Air = FMath::Lerp(Air, FLinearColor(0.36f, 0.38f, 0.4f), GS->Mist);
			Fog->SetFogInscatteringColor(FMath::Lerp(Air, Fog->FogInscatteringLuminance, Night * 2.f));
			// outside, the eye does not brighten a dark sky all the way up again (inside it still adapts)
			PostProcess->Settings.AutoExposureMinBrightness = FMath::Max(PostProcess->Settings.AutoExposureMinBrightness, 0.55f * Overcast * (1.f - Indoor));
			PostProcess->Settings.AutoExposureMinBrightness *= 1.f - 0.6f * Overcast * Indoor;
		}
		Fog->SetFogDensity(Fog->FogDensity + 0.012f * Overcast + 0.02f * GS->Rain + 0.5f * GS->Mist);
		Fog->SetStartDistance(FMath::Lerp(1200.f, 150.f, GS->Mist));
		Sky->SetRayleighScatteringScale(0.0331f * (1.f - 0.5f * Overcast));
		Sky->SetMieScatteringScale(FMath::Lerp(0.003996f, 0.01f, Overcast));
		Sky->SetSkyLuminanceFactor(FMath::Lerp(FLinearColor::White, FLinearColor(0.5f, 0.52f, 0.55f), Overcast));
		PostProcess->Settings.AutoExposureBias = -0.7f * Overcast * (bDay ? 1.f : 0.3f) * (1.f - 0.6f * Indoor);
		const float Saturation = 0.85f - 0.18f * Wet;
		PostProcess->Settings.ColorSaturation = FVector4(Saturation, Saturation, Saturation, 1.f);

		// lightning: two quick flickers
		const float SinceFlash = GetWorld()->GetTimeSeconds() - FlashStart;
		if (SinceFlash >= 0.f && SinceFlash < 0.6f)
		{
			const float Flash = SinceFlash < 0.08f ? 1.f : SinceFlash < 0.16f ? 0.25f : SinceFlash < 0.26f ? 0.85f : (1.f - (SinceFlash - 0.26f) / 0.34f) * 0.5f;
			SkyLight->SetIntensity(SkyLight->Intensity + Flash * 2.5f);
			Fog->SetFogInscatteringColor(FMath::Lerp(Fog->FogInscatteringLuminance, FLinearColor(0.6f, 0.65f, 0.8f), Flash * 0.6f));
		}
	}
	TickWeather(DeltaSeconds, GS, CameraLocation);

	// Horde night gets a red tinted fog
	if (GS && GS->bWaves)
	{
		// Last Stand: the yards between the high walls lie in shadow most of the day; a brighter sky keeps them
		// readable, and the red haze stays light
		SkyLight->SetIntensity(SkyLight->Intensity * 2.2f);
		Fog->SetFogInscatteringColor(FLinearColor(0.24f, 0.09f, 0.07f));
	}
	else if (GS && GS->Phase == EDHPhase::Horde)
	{
		Fog->SetFogInscatteringColor(FLinearColor(0.08f, 0.015f, 0.01f));
	}

	// night events
	const bool bEventTime = GS && (GS->Phase == EDHPhase::Dusk || GS->Phase == EDHPhase::Horde);
	const EDHNightEvent Event = bEventTime ? GS->NightEvent : EDHNightEvent::None;
	EventBlend = FMath::FInterpConstantTo(EventBlend, Event != EDHNightEvent::None ? 1.f : 0.f, DeltaSeconds, 0.25f);
	if (Event != EDHNightEvent::None)
	{
		ShownEvent = Event;
	}
	if (EventBlend > 0.f)
	{
		switch (ShownEvent)
		{
		case EDHNightEvent::Fog:
			// a thick grey wall: they come out of it as black shapes
			Fog->SetFogDensity(FMath::Lerp(Fog->FogDensity, 0.3f, EventBlend));
			Fog->SetFogInscatteringColor(FMath::Lerp(Fog->FogInscatteringLuminance, FLinearColor(0.05f, 0.055f, 0.06f), EventBlend));
			break;
		case EDHNightEvent::BloodMoon:
			Sun->SetLightColor(FMath::Lerp(Sun->GetLightColor(), FLinearColor(0.95f, 0.2f, 0.1f), EventBlend));
			Sun->SetIntensity(FMath::Lerp(Sun->Intensity, 0.6f, EventBlend));
			Fog->SetFogInscatteringColor(FMath::Lerp(Fog->FogInscatteringLuminance, FLinearColor(0.08f, 0.01f, 0.006f), EventBlend));
			break;
		case EDHNightEvent::Toxic:
			Fog->SetFogDensity(FMath::Lerp(Fog->FogDensity, 0.08f, EventBlend));
			Fog->SetFogInscatteringColor(FMath::Lerp(Fog->FogInscatteringLuminance, FLinearColor(0.05f, 0.09f, 0.01f), EventBlend));
			break;
		case EDHNightEvent::Siege:
			// dust and smoke over the city, a dirty orange moon
			Fog->SetFogDensity(FMath::Lerp(Fog->FogDensity, 0.06f, EventBlend));
			Fog->SetFogInscatteringColor(FMath::Lerp(Fog->FogInscatteringLuminance, FLinearColor(0.07f, 0.045f, 0.02f), EventBlend));
			Sun->SetLightColor(FMath::Lerp(Sun->GetLightColor(), FLinearColor(1.f, 0.6f, 0.3f), EventBlend));
			break;
		default:
			break;
		}
	}
}
