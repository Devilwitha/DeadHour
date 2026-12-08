#include "DHPlayerController.h"

#include "DHCharacter.h"
#include "DHHUD.h"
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
