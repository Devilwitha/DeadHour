#include "DHPlayerController.h"

#include "DHCharacter.h"
#include "DHHUD.h"
#include "DHInventoryComponent.h"
#include "DHWorkbench.h"
#include "DHZombie.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "DHAssetSettings.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void ADHPlayerController::BeginPlay()
{
	Super::BeginPlay();
#if PLATFORM_ANDROID || PLATFORM_IOS
	bShowTouch = true;
#else
	bShowTouch = FParse::Param(FCommandLine::Get(), TEXT("touch"));
#endif
	if (IsLocalController())
	{
		FInputModeGameOnly Mode;
		SetInputMode(Mode);
		bShowMouseCursor = false;
#if !UE_BUILD_SHIPPING
		// "-DHBench" on the command line: jump straight into the weapon editor (testing)
		if (FParse::Param(FCommandLine::Get(), TEXT("DHBench")))
		{
			GetWorldTimerManager().SetTimer(CheatTimer, this, &ADHPlayerController::DHBench, 3.f, false);
		}
#endif
	}
}

void ADHPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindTouch(IE_Pressed, this, &ADHPlayerController::OnTouchPressed);
	InputComponent->BindTouch(IE_Released, this, &ADHPlayerController::OnTouchReleased);
}

void ADHPlayerController::OnTouchPressed(ETouchIndex::Type FingerIndex, FVector Location)
{
	ADHHUD* DHHUD = Cast<ADHHUD>(GetHUD());
	if (!DHHUD || !bShowTouch)
	{
		return;
	}
	const FName Action = DHHUD->HitTestTouchButton(FVector2D(Location.X, Location.Y));
	if (!Action.IsNone())
	{
		ActiveTouches.Add((int32)FingerIndex, Action);
		DispatchTouchAction(Action, true);
	}
}

void ADHPlayerController::OnTouchReleased(ETouchIndex::Type FingerIndex, FVector Location)
{
	FName Action;
	if (ActiveTouches.RemoveAndCopyValue((int32)FingerIndex, Action))
	{
		DispatchTouchAction(Action, false);
	}
}

void ADHPlayerController::DispatchTouchAction(FName Action, bool bPressed)
{
	ADHCharacter* Char = Cast<ADHCharacter>(GetPawn());
	if (!Char)
	{
		return;
	}
	if (Action.ToString().StartsWith(TEXT("Ed")))
	{
		if (bPressed) Char->HandleEditorButton(Action); // weapon editor panel
		return;
	}
	if (Action == TEXT("Fire"))        { bPressed ? Char->FirePressed() : Char->FireReleased(); return; }
	if (Action == TEXT("Sprint"))      { bPressed ? Char->SprintPressed() : Char->SprintReleased(); return; }
	if (Action == TEXT("Jump"))        { bPressed ? Char->JumpPressed() : Char->JumpReleased(); return; }
	if (!bPressed) return;
	if (Action == TEXT("Aim"))         Char->ToggleAim();
	else if (Action == TEXT("Reload"))   Char->ReloadPressed();
	else if (Action == TEXT("Interact")) Char->InteractPressed();
	else if (Action == TEXT("Crouch"))   Char->CrouchPressed();
	else if (Action == TEXT("Swap"))     Char->SwapWeapon();
	else if (Action == TEXT("Build"))    Char->ToggleBuildMode();
	else if (Action == TEXT("Piece"))    Char->NextBuildPiece();
	else if (Action == TEXT("Rotate"))   Char->RotateBuildPiece();
	else if (Action == TEXT("Heal"))     Char->UseBestHeal();
	else if (Action == TEXT("Melee"))    Char->MeleePressed();
	else if (Action == TEXT("Light"))    Char->ToggleFlashlight();
}

void ADHPlayerController::ClientNotify_Implementation(const FString& Text, FLinearColor Color)
{
	PushMessage(Text, Color);
}

void ADHPlayerController::PushMessage(const FString& Text, const FLinearColor& Color)
{
	FDHMessage Msg;
	Msg.Text = Text;
	Msg.Color = Color;
	Msg.Time = GetWorld()->GetTimeSeconds();
	Messages.Add(Msg);
	if (Messages.Num() > 8)
	{
		Messages.RemoveAt(0);
	}
}

void ADHPlayerController::ClientHitMarker_Implementation(bool bKill, bool bHead)
{
	HitMarkerTime = GetWorld()->GetTimeSeconds();
	bHitKill = bKill;
	bHitHead = bHead;
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	if (USoundBase* Sound = DHAssets::Load(bKill && !Art->KillConfirmSound.IsNull() ? Art->KillConfirmSound : Art->HitMarkerSound))
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
}

void ADHPlayerController::ClientDamaged_Implementation(float Amount)
{
	DamageFlashTime = GetWorld()->GetTimeSeconds();
	DamageFlashAmount = FMath::Clamp(Amount / 40.f, 0.2f, 1.f);
}

void ADHPlayerController::Host()
{
	ConsoleCommand(TEXT("open /Engine/Maps/Entry?listen"));
}

void ADHPlayerController::Join(const FString& Address)
{
	ClientTravel(Address, TRAVEL_Absolute);
}

void ADHPlayerController::DHBench()
{
#if !UE_BUILD_SHIPPING
	CheatRetries = 0;
	ServerCheatBench();
#endif
}

void ADHPlayerController::ServerCheatBench_Implementation()
{
#if !UE_BUILD_SHIPPING
	ADHCharacter* Char = Cast<ADHCharacter>(GetPawn());
	ADHWorkbench* Best = nullptr;
	if (Char)
	{
		float BestDist = TNumericLimits<float>::Max();
		for (TActorIterator<ADHWorkbench> It(GetWorld()); It; ++It)
		{
			const float D = FVector::Dist(It->GetActorLocation(), Char->GetActorLocation());
			if (D < BestDist) { BestDist = D; Best = *It; }
		}
	}
	if (!Char || !Best)
	{
		// still spawning (e.g. when run from -ExecCmds at startup): try again shortly
		if (++CheatRetries < 20)
		{
			GetWorldTimerManager().SetTimer(CheatTimer, this, &ADHPlayerController::ServerCheatBench_Implementation, 1.f, false);
		}
		return;
	}
	Char->Inventory->Add(EDHItem::Scrap, 40);
	Char->Inventory->Add(EDHItem::Wood, 10);
	Char->Inventory->Add(EDHItem::AmmoRifle, 60);
	Char->ReceiveWeapon(EDHWeaponId::Rifle);
	// stand in front of the bench (its tool board is on the -Y side), facing it
	const FVector Front = Best->GetActorRightVector();
	const FVector Loc = Best->GetActorLocation() + Front * 140.f + FVector(0.f, 0.f, 50.f);
	const FRotator Face = (-Front).Rotation() + FRotator(-25.f, 0.f, 0.f);
	Char->TeleportTo(Loc, FRotator(0.f, Face.Yaw, 0.f));
	// clear infected around the bench so testing the editor isn't interrupted
	for (TActorIterator<ADHZombie> It(GetWorld()); It; ++It)
	{
		if (FVector::Dist(It->GetActorLocation(), Loc) < 6000.f)
		{
			It->Destroy();
		}
	}
	ClientSetRotation(Face);
	ClientOpenWeaponEditor();
#endif
}

void ADHPlayerController::ClientOpenWeaponEditor_Implementation()
{
#if !UE_BUILD_SHIPPING
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, [this]()
	{
		if (ADHCharacter* Char = Cast<ADHCharacter>(GetPawn()))
		{
			if (Char->Slots[1] != EDHWeaponId::None)
			{
				Char->SelectSlot1();
			}
			Char->OpenWeaponEditor();
		}
	}, 0.4f, false);
#endif
}
