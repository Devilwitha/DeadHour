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
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWeakWidget.h"
#include "GameFramework/GameModeBase.h"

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
		FDHUserSettings::Get().ApplyEngine();
		ApplyUserSettings();
		// Fresh start of the game: main menu over the city. Travel with ?nomenu (host / join / solo) skips it.
		const bool bTesting = FParse::Param(FCommandLine::Get(), TEXT("DHBench")) || FCommandLine::Get() && FCString::Stristr(FCommandLine::Get(), TEXT("DHTest=")) || FParse::Param(FCommandLine::Get(), TEXT("nomenu"));
		if (GetNetMode() == NM_Standalone && !GetWorld()->URL.HasOption(TEXT("nomenu")) && !bTesting)
		{
			OpenMenu(EDHMenuPage::Main);
		}
#if !UE_BUILD_SHIPPING
		// "-DHBench" on the command line: jump straight into the weapon editor (testing)
		if (FParse::Param(FCommandLine::Get(), TEXT("DHBench")))
		{
			GetWorldTimerManager().SetTimer(CheatTimer, this, &ADHPlayerController::DHBench, 3.f, false);
		}
		// "-DHTest=Rifle,reddot,ads,fire": weapon / attachment / aiming test without the bench
		if (FParse::Value(FCommandLine::Get(), TEXT("DHTest="), TestSpec, false))
		{
			GetWorldTimerManager().SetTimer(CheatTimer, [this]() { DHTest(TestSpec); }, 3.f, false);
		}
#endif
	}
}

void ADHPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindAction(TEXT("Pause"), IE_Pressed, this, &ADHPlayerController::PausePressed).bExecuteWhenPaused = true;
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

void ADHPlayerController::DHTest(const FString& Spec)
{
#if !UE_BUILD_SHIPPING
	TestSpec = Spec;
	CheatRetries = 0;
	ServerCheatTest(Spec);
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, this, &ADHPlayerController::RunClientTest, 1.5f, false);
#endif
}

void ADHPlayerController::ServerCheatTest_Implementation(const FString& Spec)
{
#if !UE_BUILD_SHIPPING
	ADHCharacter* Char = Cast<ADHCharacter>(GetPawn());
	if (!Char)
	{
		return;
	}
	TArray<FString> Parts;
	Spec.ToLower().ParseIntoArray(Parts, TEXT(","));
	EDHWeaponId Weapon = EDHWeaponId::Rifle;
	FDHWeaponMods Mods;
	for (const FString& P : Parts)
	{
		if (P == TEXT("pistol")) Weapon = EDHWeaponId::Pistol;
		else if (P == TEXT("smg")) Weapon = EDHWeaponId::SMG;
		else if (P == TEXT("shotgun")) Weapon = EDHWeaponId::Shotgun;
		else if (P == TEXT("sniper")) Weapon = EDHWeaponId::Sniper;
		else if (P == TEXT("reddot")) Mods.Optic = EDHMod::RedDot;
		else if (P == TEXT("prism")) Mods.Optic = EDHMod::PrismScope;
		else if (P == TEXT("scope")) Mods.Optic = EDHMod::SniperScope;
		else if (P == TEXT("supp")) Mods.Muzzle = EDHMod::Suppressor;
		else if (P == TEXT("laser")) Mods.Underbarrel = EDHMod::Laser;
	}
	Char->Inventory->Add(EDHItem::AmmoRifle, 120);
	Char->Inventory->Add(EDHItem::AmmoPistol, 120);
	Char->Inventory->Add(EDHItem::AmmoShotgun, 40);
	Char->Inventory->Add(EDHItem::AmmoSniper, 40);
	Char->Inventory->Add(EDHItem::AmmoSMG, 120);
	Char->ReceiveWeapon(Weapon);
	for (int32 i = 0; i < 2; ++i)
	{
		if (Char->Slots[i] == Weapon)
		{
			Char->Mods[i] = Mods;
			Char->MagAmmo[i] = DHData::ApplyMods(DHData::GetWeapon(Weapon), Mods).MagSize;
			Char->ActiveSlot = i;
		}
	}
	Char->ForceNetUpdate();
	// keep the infected away while testing
	FTimerHandle& Clear = CheatTimer;
	GetWorldTimerManager().SetTimer(Clear, [this]()
	{
		for (TActorIterator<ADHZombie> It(GetWorld()); It; ++It)
		{
			It->Destroy();
		}
	}, 0.5f, true, 0.f);
#endif
}

void ADHPlayerController::RunClientTest()
{
#if !UE_BUILD_SHIPPING
	ADHCharacter* Char = Cast<ADHCharacter>(GetPawn());
	if (!Char)
	{
		return;
	}
	Char->OnRep_Weapons_Public();
	const FString Spec = TestSpec.ToLower();
	if (Spec.Contains(TEXT("ads")))
	{
		Char->AimPressed();
	}
	if (Spec.Contains(TEXT("fire")))
	{
		// short bursts over and over, so a screenshot catches muzzle flash, shells and impacts
		FTimerHandle H1;
		GetWorldTimerManager().SetTimer(H1, [this, Char]()
		{
			if (!IsValid(Char)) return;
			Char->FirePressed();
			FTimerHandle H2;
			GetWorldTimerManager().SetTimer(H2, [Char]() { if (IsValid(Char)) Char->FireReleased(); }, 0.35f, false);
		}, 1.f, true, 1.f);
	}
#endif
}

// ============================================================================
// Menus
// ============================================================================

void ADHPlayerController::OpenMenu(EDHMenuPage Page)
{
	if (!IsLocalController() || !GEngine || !GEngine->GameViewport)
	{
		return;
	}
	if (ADHCharacter* Char = Cast<ADHCharacter>(GetPawn()))
	{
		if (Char->IsWeaponEditorOpen())
		{
			Char->CloseWeaponEditor();
		}
		Char->FireReleased();
		Char->AimReleased();
	}
	if (Menu.IsValid())
	{
		Menu->ShowPage(Page);
	}
	else
	{
		SAssignNew(Menu, SDHMenu).Owner(this).Page(Page);
		MenuContainer = SNew(SWeakWidget).PossiblyNullContent(Menu);
		GEngine->GameViewport->AddViewportWidgetContent(MenuContainer.ToSharedRef(), 100);
	}
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Menu);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	bShowMouseCursor = true;
	// single player: the world stops while a menu is open
	if (GetNetMode() == NM_Standalone)
	{
		// give lighting / exposure a moment to settle on a fresh start, then freeze
		const bool bFresh = GetWorld()->GetTimeSeconds() < 2.f;
		FTimerHandle PauseTimer;
		GetWorldTimerManager().SetTimer(PauseTimer, [this]() { if (Menu.IsValid()) SetPause(true); }, bFresh ? 2.5f : 0.01f, false);
	}
}

void ADHPlayerController::CloseMenu()
{
	if (Menu.IsValid())
	{
		if (Menu->GetPage() == EDHMenuPage::Settings)
		{
			FDHUserSettings::Get().Save();
		}
		if (GEngine && GEngine->GameViewport && MenuContainer.IsValid())
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(MenuContainer.ToSharedRef());
		}
		Menu.Reset();
		MenuContainer.Reset();
	}
	FInputModeGameOnly Mode;
	SetInputMode(Mode);
	bShowMouseCursor = false;
	SetPause(false);
	FSlateApplication::Get().SetAllUserFocusToGameViewport();
}

bool ADHPlayerController::IsMainMenuOpen() const
{
	return Menu.IsValid() && (Menu->GetPage() == EDHMenuPage::Main || Menu->GetPage() == EDHMenuPage::Join);
}

void ADHPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Menu.IsValid() && GEngine && GEngine->GameViewport && MenuContainer.IsValid())
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(MenuContainer.ToSharedRef());
	}
	Menu.Reset();
	MenuContainer.Reset();
	Super::EndPlay(Reason);
}

void ADHPlayerController::PausePressed()
{
	if (Menu.IsValid())
	{
		if (!IsMainMenuOpen())
		{
			CloseMenu();
		}
		return;
	}
	if (ADHCharacter* Char = Cast<ADHCharacter>(GetPawn()))
	{
		if (Char->IsWeaponEditorOpen())
		{
			Char->CloseWeaponEditor();
			return;
		}
	}
	OpenMenu(EDHMenuPage::Pause);
}

void ADHPlayerController::MenuSolo()
{
	// the city behind the menu is already a fresh single player game
	CloseMenu();
}

void ADHPlayerController::MenuHost()
{
	CloseMenu();
	ConsoleCommand(TEXT("open /Engine/Maps/Entry?listen?nomenu"));
}

void ADHPlayerController::MenuJoin(const FString& Address)
{
	FString Addr = Address.TrimStartAndEnd();
	if (Addr.IsEmpty())
	{
		return;
	}
	FDHUserSettings::Get().LastAddress = Addr;
	FDHUserSettings::Get().Save();
	CloseMenu();
	ClientTravel(Addr + TEXT("?nomenu"), TRAVEL_Absolute);
}

void ADHPlayerController::MenuMainMenu()
{
	CloseMenu();
	// leaving a server or restarting single player: back to a fresh city with the main menu
	ClientTravel(TEXT("/Engine/Maps/Entry"), TRAVEL_Absolute);
}

void ADHPlayerController::MenuQuit()
{
	ConsoleCommand(TEXT("quit"));
}

void ADHPlayerController::ApplyUserSettings()
{
	const FDHUserSettings& S = FDHUserSettings::Get();
	if (ADHCharacter* Char = Cast<ADHCharacter>(GetPawn()))
	{
		Char->MouseSensitivity = S.Sensitivity;
		Char->HipFov = S.Fov;
		Char->bInvertMouseY = S.bInvertY;
	}
}

void ADHPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (IsLocalController())
	{
		ApplyUserSettings();
	}
}

void ADHPlayerController::AcknowledgePossession(APawn* P)
{
	Super::AcknowledgePossession(P);
	ApplyUserSettings();
}
