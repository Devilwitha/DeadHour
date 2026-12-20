#include "DHPlayerController.h"
#include "DHStats.h"
#include "DHInputDevice.h"

#include "DHCharacter.h"
#include "DHNPC.h"
#include "DHHUD.h"
#include "DHInventoryComponent.h"
#include "DHWorkbench.h"
#include "DHZombie.h"
#include "DHPlayerState.h"
#include "DHGameState.h"
#include "DHGameMode.h"
#include "DHTrader.h"
#include "DHSurvivalComponent.h"
#include "DHHordeDirector.h"
#include "DHBuildable.h"
#include "DHBarrel.h"
#include "DHCityGenerator.h"
#include "DHLootContainer.h"
#include "DHDamageTypes.h"
#include "DHExplosion.h"
#include "DHArena.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"
#include "DHAssetSettings.h"
#include "Sound/SoundBase.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/CoreDelegates.h"
#include "Containers/Ticker.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWeakWidget.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/TouchInterface.h"
#include "Engine/Texture2D.h"
#include "UnrealClient.h"
#include "HAL/PlatformMisc.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"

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
		RunStartKits = FDHStats::Get().KitBits();
		DHInput::Init();
		bTouchShown = ShouldShowTouchControls();
		FInputModeGameOnly Mode;
		SetInputMode(Mode);
		bShowMouseCursor = false;
		FDHUserSettings::Get().ApplyEngine();
		FDHUserSettings::Get().ApplyGraphics();
		ApplyUserSettings();
		if (bTouchShown)
		{
			UpdateTouchInterface();
		}
		// Fresh start of the game: main menu over the city. Travel with ?nomenu (host / join / solo) skips it.
		const bool bTesting = FParse::Param(FCommandLine::Get(), TEXT("DHBench")) || FCommandLine::Get() && (FCString::Stristr(FCommandLine::Get(), TEXT("DHTest=")) || FCString::Stristr(FCommandLine::Get(), TEXT("DHSeq="))) || FParse::Param(FCommandLine::Get(), TEXT("nomenu"));
		if (GetNetMode() == NM_Standalone && !GetWorld()->URL.HasOption(TEXT("nomenu")) && !bTesting)
		{
			OpenMenu(EDHMenuPage::Main);
		}
		if (FDHUserSettings::IsMobile())
		{
			DeactivateHandle = FCoreDelegates::ApplicationWillDeactivateDelegate.AddUObject(this, &ADHPlayerController::OnAppDeactivate);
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
		// "-DHSeq=stairs20>w_a;roof20,tilt30>w_b": each test spec in turn, then a screenshot of it in
		// Saved/Screenshots/<name>.png, then quit (with -RenderOffScreen no window takes the focus)
		FString Seq;
		if (FParse::Value(FCommandLine::Get(), TEXT("DHSeq="), Seq, false))
		{
			Seq.ParseIntoArray(SeqSteps, TEXT(";"));
			GetWorldTimerManager().SetTimer(SeqTimer, this, &ADHPlayerController::RunSeqStep, 6.f, false);
		}
#endif
	}
}

void ADHPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindAction(TEXT("Pause"), IE_Pressed, this, &ADHPlayerController::PausePressed).bExecuteWhenPaused = true;
	// touches also come while the solo game is paused: the layout editor works behind the settings menu
	InputComponent->BindTouch(IE_Pressed, this, &ADHPlayerController::OnTouchPressed).bExecuteWhenPaused = true;
	InputComponent->BindTouch(IE_Released, this, &ADHPlayerController::OnTouchReleased).bExecuteWhenPaused = true;
	InputComponent->BindTouch(IE_Repeat, this, &ADHPlayerController::OnTouchMoved).bExecuteWhenPaused = true;
	// Android back button = Esc
	InputComponent->BindKey(EKeys::Android_Back, IE_Pressed, this, &ADHPlayerController::PausePressed).bExecuteWhenPaused = true;
}

void ADHPlayerController::OnTouchPressed(ETouchIndex::Type FingerIndex, FVector Location)
{
	ADHHUD* DHHUD = Cast<ADHHUD>(GetHUD());
	if (bLayoutEditing)
	{
		if (DHHUD && DHHUD->LayoutTouch((int32)FingerIndex, ETouchType::Began, FVector2D(Location.X, Location.Y)))
		{
			EndTouchLayoutEdit();
		}
		return;
	}
	if (!DHHUD || !bShowTouch || IsPaused())
	{
		return;
	}
	const FVector2D Pos(Location.X, Location.Y);
	const FName Action = DHHUD->HitTestTouchButton(Pos);
	if (!Action.IsNone())
	{
		ActiveTouches.Add((int32)FingerIndex, Action);
		TouchDownFrames.Add((int32)FingerIndex, GFrameCounter);
		DispatchTouchAction(Action, true);
		// the finger on FIRE (or ADS) also turns the camera, like in mobile shooters, even while another one swipes
		if (Action == TEXT("Fire") || Action == TEXT("Aim"))
		{
			LookFingers.Add((int32)FingerIndex, Pos);
		}
		return;
	}
	// a swipe anywhere on the right side of the screen turns the camera (the move stick takes touches bottom left),
	// also while FIRE is held
	int32 ViewX = 0, ViewY = 0;
	GetViewportSize(ViewX, ViewY);
	if (Pos.X > ViewX * 0.3f)
	{
		LookFingers.Add((int32)FingerIndex, Pos);
	}
}

void ADHPlayerController::OnTouchMoved(ETouchIndex::Type FingerIndex, FVector Location)
{
	if (bLayoutEditing)
	{
		if (ADHHUD* DHHUD = Cast<ADHHUD>(GetHUD()))
		{
			DHHUD->LayoutTouch((int32)FingerIndex, ETouchType::Moved, FVector2D(Location.X, Location.Y));
		}
		return;
	}
	FVector2D* Last = LookFingers.Find((int32)FingerIndex);
	if (!Last)
	{
		return;
	}
	const FVector2D Pos(Location.X, Location.Y);
	const FVector2D Delta = Pos - *Last;
	*Last = Pos;
	if (ADHCharacter* Char = Cast<ADHCharacter>(GetPawn()))
	{
		int32 ViewX = 0, ViewY = 0;
		GetViewportSize(ViewX, ViewY);
		Char->AddTouchLook(Delta, (float)ViewY);
	}
}

void ADHPlayerController::OnTouchReleased(ETouchIndex::Type FingerIndex, FVector Location)
{
	if (bLayoutEditing)
	{
		if (ADHHUD* DHHUD = Cast<ADHHUD>(GetHUD()))
		{
			DHHUD->LayoutTouch((int32)FingerIndex, ETouchType::Ended, FVector2D(Location.X, Location.Y));
		}
		return;
	}
	LookFingers.Remove((int32)FingerIndex);
	FName Action;
	if (ActiveTouches.RemoveAndCopyValue((int32)FingerIndex, Action))
	{
		uint64 DownFrame = 0;
		TouchDownFrames.RemoveAndCopyValue((int32)FingerIndex, DownFrame);
		if (DownFrame == GFrameCounter)
		{
			// a quick tap at a low frame rate: press and release came in together. Let go next frame,
			// or the press never reaches the game (a jump is cancelled before the character moves)
			DeferredReleases.Add(Action);
		}
		else
		{
			DispatchTouchAction(Action, false);
		}
	}
}

void ADHPlayerController::FlushDeferredReleases()
{
	if (DeferredReleases.Num() > 0)
	{
		const TArray<FName> Releases = MoveTemp(DeferredReleases);
		DeferredReleases.Reset();
		for (const FName& Action : Releases)
		{
			DispatchTouchAction(Action, false);
		}
	}
}

void ADHPlayerController::ReleaseTouches()
{
	FlushDeferredReleases();
	TArray<FName> Held;
	ActiveTouches.GenerateValueArray(Held);
	ActiveTouches.Reset();
	TouchDownFrames.Reset();
	LookFingers.Reset();
	for (const FName& Action : Held)
	{
		DispatchTouchAction(Action, false);
	}
}

bool ADHPlayerController::IsTouchActionHeld(FName Action) const
{
	for (const TPair<int32, FName>& Pair : ActiveTouches)
	{
		if (Pair.Value == Action)
		{
			return true;
		}
	}
	return false;
}

bool ADHPlayerController::ShouldShowTouchControls() const
{
	return bShowTouch && DHInput::GetDevice() != DHInput::EDevice::Gamepad;
}

void ADHPlayerController::UpdateTouchInterface()
{
	if (!IsLocalController() || !ShouldShowTouchControls() || bLayoutEditing)
	{
		return; // the layout editor draws the stick itself
	}
	int32 ViewX = 0, ViewY = 0;
	GetViewportSize(ViewX, ViewY);
	const FDHUserSettings& Set = FDHUserSettings::Get();
	if (ViewX <= 0 || ViewY <= 0 || (TouchStick && FIntPoint(ViewX, ViewY) == TouchStickViewport && TouchStickScale == Set.ButtonScale && TouchStickOpacity == Set.ButtonOpacity
		&& TouchStickLayout == Set.TouchLayoutStamp))
	{
		return;
	}
	TouchStickViewport = FIntPoint(ViewX, ViewY);
	TouchStickScale = Set.ButtonScale;
	TouchStickOpacity = Set.ButtonOpacity;
	TouchStickLayout = Set.TouchLayoutStamp;

	// The HUD lays out touch buttons in 1080-tall units (smaller on narrow screens); the virtual joystick measures in
	// 1024-wide units. Rebuilt whenever the viewport changes size (a foldable opened or closed, a split-screen window)
	// and when the layout editor moved the stick.
	const float HudU = (ViewY / 1080.f) * FDHUserSettings::LayoutFit(ViewX, ViewY) * Set.ButtonScale;
	const float ToStick = 1024.f / FMath::Max(ViewX, ViewY);
	const ADHHUD* DHHUD = Cast<ADHHUD>(GetHUD());
	const float RightInset = DHHUD ? DHHUD->GetTouchRightInset() : 0.f;
	float StickR = 150.f * HudU;
	const FVector2D StickAt = ADHHUD::PlaceTouchButton(TEXT("Stick"), ViewX, ViewY, HudU, RightInset, StickR);
	const FVector2D Grab = ADHHUD::StickGrabHalfSize(ViewX, ViewY, HudU, RightInset);
	const float Size = StickR / (150.f * HudU);
	FTouchInputControl Stick;
	Stick.Image1 = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/MobileResources/HUD/VirtualJoystick_Thumb.VirtualJoystick_Thumb"));
	Stick.Image2 = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/MobileResources/HUD/VirtualJoystick_Background.VirtualJoystick_Background"));
	Stick.Center = FVector2D(StickAt.X * ToStick, -(ViewY - StickAt.Y) * ToStick); // from the left, from the bottom
	Stick.VisualSize = FVector2D(2.f * StickR * ToStick);
	Stick.ThumbSize = FVector2D(120.f * HudU * Size * ToStick);
	Stick.InteractionSize = 2.f * Grab * ToStick; // a thumb anywhere bottom left grabs the stick
	Stick.InputScale = FVector2D(1.f, 1.f);
	Stick.MainInputKey = EKeys::Gamepad_LeftX;
	Stick.AltInputKey = EKeys::Gamepad_LeftY;

	TouchStick = NewObject<UTouchInterface>(this);
	TouchStick->Controls.Add(Stick);
	TouchStick->ActiveOpacity = FMath::Clamp(Set.ButtonOpacity + 0.3f, 0.f, 1.f);
	TouchStick->InactiveOpacity = Set.ButtonOpacity;
	TouchStick->TimeUntilDeactive = 0.5f;
	TouchStick->TimeUntilReset = 2.f;
	TouchStick->ActivationDelay = 0.f;
	TouchStick->StartupDelay = 0.f;
	ActivateTouchInterface(TouchStick);
}

void ADHPlayerController::TickAutoSprint(float DeltaTime)
{
	ADHCharacter* Char = Cast<ADHCharacter>(GetPawn());
	if (!Char || Char->bDead || !FDHUserSettings::Get().bAutoSprint || Menu.IsValid())
	{
		AutoSprintHold = 0.f;
		bAutoSprintWasOn = false;
		return;
	}
	const float Forward = Char->GetForwardInput();
	// FIRE, NADE and MELEE stop a sprint; it comes back once you stop fighting.
	// Crouch / slide and ADS hold it off while they last (crouch is only wished for until the character moves).
	const bool bFighting = IsTouchActionHeld(TEXT("Fire")) || GetWorld()->GetTimeSeconds() - LastCombatTouchTime < 0.6f;
	const bool bHeldOff = Char->bIsCrouched || Char->GetCharacterMovement()->bWantsToCrouch || Char->bAiming || Char->IsScoped();
	if (Forward < 0.5f)
	{
		bAutoSprintArmed = true; // the stick eased off: the next full push sprints again
	}
	else if (bAutoSprintWasOn && !Char->bSprinting && !bFighting && !bHeldOff)
	{
		// the RUN button or running out of breath ended the sprint: leave it until the stick eases off
		bAutoSprintArmed = false;
	}
	bAutoSprintWasOn = Char->bSprinting;
	if (bAutoSprintArmed && !bFighting && !bHeldOff && Forward > 0.92f && !Char->bSprinting && !Char->IsBuildMode() && !Char->IsPanelOpen())
	{
		AutoSprintHold += DeltaTime;
		if (AutoSprintHold > 0.3f)
		{
			Char->SprintPressed(); // ends by itself when the stick comes back
			AutoSprintHold = 0.f;
		}
	}
	else
	{
		AutoSprintHold = 0.f;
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
	if (Action.ToString().StartsWith(TEXT("Scr")))
	{
		if (bPressed) Char->HandleScreenButton(Action); // inventory / map screen
		return;
	}
	if (Action == TEXT("Fire") || Action == TEXT("Grenade") || Action == TEXT("Melee"))
	{
		LastCombatTouchTime = GetWorld()->GetTimeSeconds(); // auto sprint waits
	}
	if (Action == TEXT("Fire"))        { bPressed ? Char->FirePressed() : Char->FireReleased(); return; }
	if (Action == TEXT("Jump"))        { bPressed ? Char->JumpPressed() : Char->JumpReleased(); return; }
	if (Action == TEXT("Sprint"))
	{
		// in a sniper scope: hold to hold your breath; otherwise a tap toggles sprinting
		if (Char->IsScoped()) { bPressed ? Char->SprintPressed() : Char->SprintReleased(); }
		else if (bPressed)    { Char->bSprinting ? Char->SprintReleased() : Char->SprintPressed(); }
		return;
	}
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
	else if (Action == TEXT("Grenade"))  Char->ThrowGrenade();
	else if (Action == TEXT("Perks"))    Char->PerksPressed();
	else if (Action == TEXT("Ready"))    Char->ReadyPressed();
	else if (Action == TEXT("Eat"))      Char->UseFood();
	else if (Action == TEXT("Drink"))    Char->UseWater();
	else if (Action == TEXT("Cure"))     Char->UseAntibiotics();
	else if (Action == TEXT("Spare"))    Char->CycleSpareWeapon();
	else if (Action == TEXT("Bag"))      Char->ToggleInventory();
	else if (Action == TEXT("Map"))      Char->ToggleMap();
	else if (Action == TEXT("Pause"))    PausePressed();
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

void ADHPlayerController::ClientHitMarker_Implementation(bool bKill, bool bHead, float Damage, FVector_NetQuantize At)
{
	HitMarkerTime = GetWorld()->GetTimeSeconds();
	if (FDHUserSettings::Get().bDamageNumbers && Damage >= 0.5f && !At.IsZero())
	{
		// a burst into one body adds up on one number (until it pauses for a quarter second)
		FDHDamageNumber* Last = DamageNumbers.Num() > 0 ? &DamageNumbers.Last() : nullptr;
		if (Last && HitMarkerTime - Last->Time < 0.25f && !Last->bKill && FVector::Dist(Last->At, At) < 120.f)
		{
			Last->Amount += Damage;
			Last->Time = HitMarkerTime;
			Last->bHead |= bHead;
			Last->bKill |= bKill;
		}
		else
		{
			FDHDamageNumber& Num = DamageNumbers.AddDefaulted_GetRef();
			Num.At = At;
			Num.Amount = Damage;
			Num.Time = HitMarkerTime;
			Num.Nudge = FMath::FRandRange(-28.f, 28.f);
			Num.bHead = bHead;
			Num.bKill = bKill;
			if (DamageNumbers.Num() > 20)
			{
				DamageNumbers.RemoveAt(0);
			}
		}
	}
	bHitKill = bKill;
	bHitHead = bHead;
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	if (USoundBase* Sound = DHAssets::Load(bKill && !Art->KillConfirmSound.IsNull() ? Art->KillConfirmSound : Art->HitMarkerSound))
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
	if (bHead)
	{
		if (USoundBase* Crack = DHAssets::Load(Art->HeadshotSound))
		{
			UGameplayStatics::PlaySound2D(this, Crack, 0.8f);
		}
	}
}

void ADHPlayerController::ClientDamaged_Implementation(float Amount, FVector_NetQuantize From)
{
	DamageFlashTime = GetWorld()->GetTimeSeconds();
	if (!From.IsZero())
	{
		DamageFrom = From;
		DamageFromTime = DamageFlashTime;
	}
	DamageFlashAmount = FMath::Clamp(Amount / 40.f, 0.2f, 1.f);
	if (bNightTracked)
	{
		NightDamage += Amount;
	}
	if (const ADHCharacter* Char = Cast<ADHCharacter>(GetPawn()))
	{
		Char->Rumble(0.3f + DamageFlashAmount * 0.6f, 0.2f, true);
	}
	// a grunt, louder for a hard hit (not one for every pellet or every lick of fire)
	if (Amount >= 3.f && DamageFlashTime >= NextHurtSoundTime)
	{
		NextHurtSoundTime = DamageFlashTime + FMath::FRandRange(0.5f, 0.9f);
		DHAssets::PlaySound2D(this, DHAssets::LoadRandom(UDHAssetSettings::Get()->PlayerHurtSounds), FMath::Clamp(0.5f + Amount / 60.f, 0.5f, 1.f), FMath::FRandRange(0.95f, 1.05f));
	}
}

// ============================================================================
// Progression / loop
// ============================================================================

void ADHPlayerController::PlayerTick(float DeltaTime)
{
	FlushDeferredReleases(); // last frame's quick taps, before this frame's input
	Super::PlayerTick(DeltaTime);
	if (IsLocalController())
	{
		TickNightReport();
	}
	if (bShowTouch && IsLocalController())
	{
		// a gamepad on a phone or tablet: the touch controls step aside while it is in use
		const bool bTouchNow = ShouldShowTouchControls();
		if (bTouchNow != bTouchShown)
		{
			bTouchShown = bTouchNow;
			TouchStick = nullptr; // rebuilt below when touch comes back
			if (!bTouchNow)
			{
				ReleaseTouches();
				ActivateTouchInterface(nullptr);
			}
		}
		if (bTouchNow)
		{
			UpdateTouchInterface();
			TickAutoSprint(DeltaTime);
		}
	}
	// a foldable opened or closed, or a split-screen window resized: the solo game waits in the pause menu while the
	// player gets a grip on the new screen (the HUD and the touch controls follow the new size on their own).
	// Small changes, like the system bars hiding after the start, do not count.
	if (IsLocalController() && FDHUserSettings::IsMobile())
	{
		int32 VX = 0, VY = 0;
		GetViewportSize(VX, VY);
		if (VX > 0 && VY > 0)
		{
			const FIntPoint Size(VX, VY);
			if (LastViewport.X > 0 && Size != LastViewport)
			{
				const float AspectChange = FMath::Abs(((float)VX / VY) / ((float)LastViewport.X / LastViewport.Y) - 1.f);
				const float AreaChange = FMath::Abs((float)VX * VY / ((float)LastViewport.X * LastViewport.Y) - 1.f);
				UE_LOG(LogTemp, Log, TEXT("Viewport %dx%d -> %dx%d"), LastViewport.X, LastViewport.Y, VX, VY);
				if ((AspectChange > 0.1f || AreaChange > 0.35f) && GetWorld()->GetRealTimeSeconds() > 5.f)
				{
					OnAppDeactivate();
				}
			}
			LastViewport = Size;
		}
	}
	// lifetime play time: alive, in the game, no menu over it
	if (IsLocalController())
	{
		const ADHCharacter* Me = Cast<ADHCharacter>(GetPawn());
		if (Me && !Me->bDead && !Menu.IsValid())
		{
			PlayTimeAccum += DeltaTime;
			if (PlayTimeAccum >= 1.f)
			{
				const int32 Whole = FMath::FloorToInt32(PlayTimeAccum);
				PlayTimeAccum -= Whole;
				RecordStat(DHStat::PlaySeconds, Whole);
			}
		}
		const float Real = GetWorld()->GetRealTimeSeconds();
		if (Real - LastStatsSave > 30.f)
		{
			LastStatsSave = Real;
			FDHStats::Get().SaveIfDirty();
		}
	}
	if (!Menu.IsValid())
	{
		return;
	}
	// in-game menus close themselves when they no longer apply
	const EDHMenuPage Page = Menu->GetPage();
	if (Page == EDHMenuPage::Perks)
	{
		const ADHPlayerState* PS = GetPlayerState<ADHPlayerState>();
		if (!PS || PS->PerkPoints <= 0)
		{
			CloseMenu();
		}
	}
	else if (Page == EDHMenuPage::Shop)
	{
		const ADHCharacter* Char = Cast<ADHCharacter>(GetPawn());
		if (!Char || Char->bDead || !ADHTrader::IsNearAny(GetWorld(), Char->GetActorLocation()))
		{
			CloseMenu();
		}
	}
}

void ADHPlayerController::ShowBanner(const FString& Title, const FString& Subtitle, const FLinearColor& Color)
{
	BannerTitle = Title;
	BannerSub = Subtitle;
	BannerColor = Color;
	BannerTime = GetWorld()->GetTimeSeconds();
}

void ADHPlayerController::ClientLevelUp_Implementation(int32 NewLevel)
{
	ShowBanner(FString::Printf(TEXT("LEVEL %d"), NewLevel), bShowTouch ? TEXT("Tap PERK to pick a perk") : TEXT("Press [U] to pick a perk"), FLinearColor(1.f, 0.8f, 0.25f));
	if (USoundBase* Sound = DHAssets::Load(UDHAssetSettings::Get()->LevelUpSound))
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
}

void ADHPlayerController::ClientPickup_Implementation(const FString& Text, FLinearColor Color)
{
	PushMessage(Text, Color);
	if (USoundBase* Sound = DHAssets::Load(UDHAssetSettings::Get()->PickupSound))
	{
		UGameplayStatics::PlaySound2D(this, Sound, 0.8f);
	}
}

void ADHPlayerController::ClientReward_Implementation(int32 Cash, int32 XP, bool bHead)
{
	const float Now = GetWorld()->GetTimeSeconds();
	FDHRewardPop Pop;
	// Last Stand pays points, not dollars (and a hit no XP)
	const TCHAR* Unit = ADHGameState::IsWaves(this) ? TEXT("") : TEXT("$");
	Pop.Text = bHead ? FString::Printf(TEXT("HEADSHOT  +%s%d  +%d XP"), Unit, Cash, XP) : XP > 0 ? FString::Printf(TEXT("+%s%d  +%d XP"), Unit, Cash, XP) : FString::Printf(TEXT("+%s%d"), Unit, Cash);
	Pop.Color = bHead ? FLinearColor(1.f, 0.55f, 0.2f) : FLinearColor(1.f, 0.85f, 0.3f);
	Pop.Time = Now;
	Pops.Add(Pop);
	if (Pops.Num() > 5)
	{
		Pops.RemoveAt(0);
	}
	// kills in quick succession (Last Stand's points for a hit or a board come without XP and are no kill)
	if (XP <= 0)
	{
		return;
	}
	KillStreak = Now - LastKillTime < 1.8f ? KillStreak + 1 : 1;
	LastKillTime = Now;
	if (KillStreak >= 2)
	{
		static const TCHAR* Names[] = { TEXT(""), TEXT(""), TEXT("DOUBLE KILL"), TEXT("TRIPLE KILL"), TEXT("MULTI KILL"), TEXT("RAMPAGE") };
		StreakText = KillStreak < UE_ARRAY_COUNT(Names) ? FString(Names[KillStreak]) : FString::Printf(TEXT("UNSTOPPABLE x%d"), KillStreak);
		StreakTime = Now;
	}
}

void ADHPlayerController::ClientContractDone_Implementation(const FString& Text, int32 Cash, int32 XP)
{
	FDHRewardPop Pop;
	Pop.Text = FString::Printf(TEXT("CONTRACT DONE  +$%d  +%d XP"), Cash, XP);
	Pop.Color = FLinearColor(0.45f, 1.f, 0.55f);
	Pop.Time = GetWorld()->GetTimeSeconds();
	Pops.Add(Pop);
	if (Pops.Num() > 5)
	{
		Pops.RemoveAt(0);
	}
	PushMessage(FString::Printf(TEXT("Contract complete: %s  (+$%d, +%d XP)"), *Text, Cash, XP), FLinearColor(0.45f, 1.f, 0.55f));
	if (USoundBase* Sound = DHAssets::Load(UDHAssetSettings::Get()->LevelUpSound))
	{
		UGameplayStatics::PlaySound2D(this, Sound, 0.7f, 1.3f);
	}
}

FString ADHPlayerController::DeathCauseText(uint8 Cause, const FString& Name)
{
	switch ((EDHDeathCause)Cause)
	{
	case EDHDeathCause::Infected:     return FString::Printf(TEXT("was killed by a %s"), *Name);
	case EDHDeathCause::Npc:          return FString::Printf(TEXT("was killed by a %s"), *Name.ToLower());
	case EDHDeathCause::Player:       return FString::Printf(TEXT("was killed by %s"), *Name);
	case EDHDeathCause::Explosion:    return TEXT("was blown up");
	case EDHDeathCause::OwnExplosion: return TEXT("blew themselves up");
	case EDHDeathCause::Fire:         return TEXT("burned to death");
	case EDHDeathCause::Bleeding:     return TEXT("bled out");
	case EDHDeathCause::Hunger:       return TEXT("starved");
	case EDHDeathCause::Thirst:       return TEXT("died of thirst");
	case EDHDeathCause::Infection:    return TEXT("died of the infection");
	default:                          return TEXT("died");
	}
}

void ADHPlayerController::ClientGameOver_Implementation(uint8 Cause, const FString& CauseName)
{
	DeathCause = Cause;
	DeathCauseName = CauseName;
	FDHUserSettings& S = FDHUserSettings::Get();
	const ADHGameState* WaveGS = GetWorld()->GetGameState<ADHGameState>();
	if (WaveGS && WaveGS->bWaves)
	{
		// Last Stand keeps its own record (the wave), the run history is for the survival game
		bFinishedWaves = true;
		PrevBestWave = S.BestWave;
		S.BestWave = FMath::Max(S.BestWave, WaveGS->Wave);
		S.Save();
		FDHStats::Get().SaveIfDirty();
		FTimerHandle WaveHandle;
		GetWorldTimerManager().SetTimer(WaveHandle, [this]() { OpenMenu(EDHMenuPage::GameOver); }, 3.f, false);
		return;
	}
	PrevBestNight = S.BestNight;
	PrevBestScore = S.BestScore;
	const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	const ADHPlayerState* PS = GetPlayerState<ADHPlayerState>();
	S.BestNight = FMath::Max(S.BestNight, GS ? GS->DayNumber : 1);
	S.BestScore = FMath::Max(S.BestScore, PS ? PS->TotalScore : 0);
	// a daily run: the best of its day (a newer day starts over, an older one no longer counts)
	FinishedDaily = GS ? GS->DailyDate : 0;
	if (FinishedDaily > 0)
	{
		PrevDailyBestNight = S.DailyDate == FinishedDaily ? S.DailyBestNight : 0;
		PrevDailyBestScore = S.DailyDate == FinishedDaily ? S.DailyBestScore : 0;
		if (FinishedDaily > S.DailyDate)
		{
			S.DailyDate = FinishedDaily;
			S.DailyBestNight = 0;
			S.DailyBestScore = 0;
		}
		if (FinishedDaily == S.DailyDate)
		{
			S.DailyBestNight = FMath::Max(S.DailyBestNight, GS->DayNumber);
			S.DailyBestScore = FMath::Max(S.DailyBestScore, PS ? PS->TotalScore : 0);
		}
	}
	S.Save();
	if (FDHStats::IsRecording())
	{
		FDHRunRecord Run;
		Run.Night = GS ? GS->DayNumber : 1;
		Run.Kills = PS ? PS->ZombieKills : 0;
		Run.Score = PS ? PS->TotalScore : 0;
		Run.Kit = PS ? PS->StarterKit : 0;
		Run.Difficulty = GS ? (uint8)GS->Difficulty : 1;
		Run.When = FDateTime::UtcNow();
		Run.Cause = Cause;
		Run.CauseName = CauseName;
		Run.DailyDate = FinishedDaily;
		FDHStats::Get().AddRun(Run);
	}
	FDHStats::Get().SaveIfDirty();
	// let the death sink in, then the stats
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, [this]() { OpenMenu(EDHMenuPage::GameOver); }, 2.5f, false);
}

void ADHPlayerController::ClientStat_Implementation(uint8 Stat, int32 Amount)
{
	RecordStat(Stat, Amount);
}

void ADHPlayerController::ClientKill_Implementation(uint8 Flags)
{
	RecordStat(DHStat::Kills, 1);
	if (Flags & DHStat::Head)  RecordStat(DHStat::Headshots, 1);
	if (Flags & DHStat::Melee) RecordStat(DHStat::MeleeKills, 1);
	if (Flags & DHStat::Blast) RecordStat(DHStat::BlastKills, 1);
	if (Flags & DHStat::Boss)  RecordStat(DHStat::BossKills, 1);
}

void ADHPlayerController::RecordStat(uint8 Stat, int64 Amount)
{
	if (!IsLocalController() || !FDHStats::IsRecording() || Stat >= DHStat::Count)
	{
		return;
	}
	const uint32 KitsBefore = FDHStats::Get().KitBits();
	const TArray<int32> NewAchievements = FDHStats::Get().Add((DHStat::Type)Stat, Amount);
	// a new starting kit: a line in the feed (it is picked in the menu before the next run)
	if (const uint32 NewKits = FDHStats::Get().KitBits() & ~KitsBefore)
	{
		for (int32 i = 0; i < DHKit::Count; ++i)
		{
			if (NewKits & (1u << i))
			{
				UE_LOG(LogTemp, Log, TEXT("Starting kit %d unlocked: %s"), i, FDHStats::GetKit(i).NameEn);
				PushMessage(FString::Printf(TEXT("New starting kit: %s"), FDHStats::GetKit(i).NameEn), FLinearColor(0.55f, 0.9f, 1.f));
			}
		}
		FDHStats::Get().Save();
	}
	for (const int32 Index : NewAchievements)
	{
		const FDHAchievementDef& Def = FDHStats::GetAchievement(Index);
		UE_LOG(LogTemp, Log, TEXT("Achievement %d: %s"), Index, Def.NameEn);
		// a banner unless another one (night, level, boss) is still up
		if (GetWorld()->GetTimeSeconds() - BannerTime > 4.f)
		{
			ShowBanner(TEXT("ACHIEVEMENT UNLOCKED"), Def.NameEn, FLinearColor(1.f, 0.8f, 0.25f));
		}
		PushMessage(FString::Printf(TEXT("Achievement unlocked: %s"), Def.NameEn), FLinearColor(1.f, 0.8f, 0.25f));
		if (USoundBase* Sound = DHAssets::Load(UDHAssetSettings::Get()->LevelUpSound))
		{
			UGameplayStatics::PlaySound2D(this, Sound, 0.8f, 1.2f);
		}
		FDHStats::Get().Save();
	}
}

void ADHPlayerController::TickNightReport()
{
	const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	const ADHPlayerState* PS = GetPlayerState<ADHPlayerState>();
	if (!GS || !PS)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if ((uint8)GS->Phase != LastPhase)
	{
		LastPhase = (uint8)GS->Phase;
		if (GS->Phase == EDHPhase::Horde)
		{
			// also when the game starts in the horde (a run continued from the midnight checkpoint, a late join)
			bNightTracked = true;
			NightStartKills = PS->ZombieKills;
			NightStartHeads = PS->Headshots;
			NightStartBosses = PS->BossKills;
			NightStartCash = PS->Cash;
			NightStartScore = PS->TotalScore;
			NightDamage = 0.f;
		}
		else if (GS->Phase == EDHPhase::Dawn && bNightTracked)
		{
			NightReportDue = Now + 2.f; // after the last kill's streak and reward pops have gone
		}
		else
		{
			bNightTracked = false;
		}
	}
	if (NightReportDue < 0.f || Now < NightReportDue)
	{
		return;
	}
	NightReportDue = -1.f;
	bNightTracked = false;
	const ADHCharacter* Char = Cast<ADHCharacter>(GetPawn());
	if (!Char || Char->bDead)
	{
		return; // only who saw the sun come up
	}
	NightReport.Night = GS->DayNumber;
	NightReport.Kills = FMath::Max(0, PS->ZombieKills - NightStartKills);
	NightReport.Headshots = FMath::Clamp(PS->Headshots - NightStartHeads, 0, NightReport.Kills);
	NightReport.Bosses = FMath::Max(0, PS->BossKills - NightStartBosses);
	NightReport.Damage = FMath::RoundToInt(NightDamage);
	NightReport.Cash = PS->Cash - NightStartCash;
	NightReport.Score = FMath::Max(0, PS->TotalScore - NightStartScore);
	NightReport.bBest = NightReport.Kills >= 10 && NightReport.Kills > FDHStats::Get().Value(DHStat::BestNightKills);
	NightReportTime = Now;
	UE_LOG(LogTemp, Log, TEXT("Night report %d: kills %d, headshots %d, bosses %d, damage %d, cash %d, score %d, best %d"), NightReport.Night,
		NightReport.Kills, NightReport.Headshots, NightReport.Bosses, NightReport.Damage, NightReport.Cash, NightReport.Score, NightReport.bBest ? 1 : 0);
	RecordStat(DHStat::BestNightKills, NightReport.Kills);
}

void ADHPlayerController::ServerChoosePerk_Implementation(int32 Index)
{
	ADHPlayerState* PS = GetPlayerState<ADHPlayerState>();
	if (!PS || !PS->PerkOffer.IsValidIndex(Index))
	{
		return;
	}
	const EDHPerk Perk = (EDHPerk)PS->PerkOffer[Index];
	if (PS->ChoosePerk(Index))
	{
		const FDHPerkDef& Def = DHData::GetPerk(Perk);
		ClientNotify(FString::Printf(TEXT("%s %d/%d: %s"), Def.Name, PS->GetPerk(Perk), Def.MaxLevel, Def.Effect), FLinearColor(1.f, 0.85f, 0.3f));
	}
}

void ADHPlayerController::ServerSetReady_Implementation(bool bReady)
{
	if (ADHGameMode* GM = GetWorld()->GetAuthGameMode<ADHGameMode>())
	{
		GM->SetReady(this, bReady);
	}
}

FString ADHPlayerController::ShopBlockReason(int32 Index) const
{
	const FDHShopDef& Def = DHData::GetShopItem(Index);
	const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	const ADHPlayerState* PS = GetPlayerState<ADHPlayerState>();
	const ADHCharacter* Char = Cast<ADHCharacter>(GetPawn());
	if (GS && GS->DayNumber < Def.MinDay)
	{
		return FString::Printf(TEXT("ab Nacht %d"), Def.MinDay);
	}
	if (Char && Def.bArmor && Char->Survival->Armor >= 99.f)
	{
		return TEXT("voll");
	}
	if (Char && Def.Weapon != EDHWeaponId::None)
	{
		if (Char->Slots[0] == Def.Weapon || Char->Slots[1] == Def.Weapon || Char->Inventory->Has(DHData::ItemFromWeapon(Def.Weapon), 1))
		{
			return TEXT("im Besitz");
		}
	}
	if (!PS || PS->Cash < Def.Price)
	{
		return TEXT("zu teuer");
	}
	return FString();
}

void ADHPlayerController::ServerBuy_Implementation(int32 Index)
{
	ADHCharacter* Char = Cast<ADHCharacter>(GetPawn());
	ADHPlayerState* PS = GetPlayerState<ADHPlayerState>();
	if (!Char || Char->bDead || !PS || Index < 0 || Index >= DHData::NumShopItems())
	{
		return;
	}
	if (!ADHTrader::IsNearAny(GetWorld(), Char->GetActorLocation()))
	{
		ClientNotify(TEXT("You need to stand at a trader"), FLinearColor(1.f, 0.5f, 0.4f));
		return;
	}
	const FString Blocked = ShopBlockReason(Index);
	if (!Blocked.IsEmpty())
	{
		return;
	}
	const FDHShopDef& Def = DHData::GetShopItem(Index);
	PS->Cash -= Def.Price;
	if (Def.bArmor)
	{
		Char->Survival->Armor = 100.f;
	}
	else if (Def.Weapon != EDHWeaponId::None)
	{
		const FDHWeaponDef& W = DHData::GetWeapon(Def.Weapon);
		Char->ReceiveWeapon(Def.Weapon);
		Char->Inventory->Add(W.AmmoItem, W.MagSize * 2);
	}
	else
	{
		Char->Inventory->Add(Def.Item, Def.Count);
		if (Def.Item == EDHItem::Food && FCString::Strstr(Def.Name, TEXT("Water")))
		{
			Char->Inventory->Add(EDHItem::Water, Def.Count);
		}
	}
	ClientPickup(FString::Printf(TEXT("Bought %s  (-$%d)"), Def.Name, Def.Price), FLinearColor(0.6f, 1.f, 0.6f));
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
	TArray<FString> LocalParts;
	Spec.ToLower().ParseIntoArray(LocalParts, TEXT(","));
	if (LocalParts.Contains(TEXT("again")))
	{
		UE_LOG(LogTemp, Log, TEXT("DHTest again: %s"), MenuWavesAgain() ? TEXT("restarting") : TEXT("waiting for the host"));
	}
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
		else if (P == TEXT("ak")) Weapon = EDHWeaponId::AK;
		else if (P == TEXT("val")) Weapon = EDHWeaponId::Val;
		else if (P == TEXT("p90")) Weapon = EDHWeaponId::P90;
		else if (P == TEXT("mac")) Weapon = EDHWeaponId::Mac;
		else if (P == TEXT("shot12")) Weapon = EDHWeaponId::AutoShotgun;
		else if (P == TEXT("lmg")) Weapon = EDHWeaponId::LMG;
		else if (P == TEXT("gl")) Weapon = EDHWeaponId::GL;
		else if (P == TEXT("m45")) Weapon = EDHWeaponId::M45;
		else if (P == TEXT("dmr")) Weapon = EDHWeaponId::DMR;
		else if (P == TEXT("slug")) Weapon = EDHWeaponId::Slug;
		else if (P == TEXT("m4a4")) Weapon = EDHWeaponId::M4A4;
		else if (P == TEXT("m1982")) Weapon = EDHWeaponId::M1982;
		else if (P == TEXT("coach")) Weapon = EDHWeaponId::CoachGun;
		else if (P == TEXT("hc50")) Weapon = EDHWeaponId::HandCannon;
		else if (P == TEXT("br3")) Weapon = EDHWeaponId::Burst;
		else if (P == TEXT("shredder")) Weapon = EDHWeaponId::Shredder;
		else if (P == TEXT("arc")) Weapon = EDHWeaponId::Arc;
		else if (P.StartsWith(TEXT("day")))
		{
			if (ADHGameState* TestGS = GetWorld()->GetGameState<ADHGameState>())
			{
				TestGS->DayNumber = FMath::Max(1, FCString::Atoi(*P.RightChop(3)));
			}
		}
		else if (P.StartsWith(TEXT("event")))
		{
			ADHGameMode* TestGM = GetWorld()->GetAuthGameMode<ADHGameMode>();
			const FString Name = P.RightChop(5);
			const EDHNightEvent E = Name == TEXT("blood") ? EDHNightEvent::BloodMoon : Name == TEXT("fog") ? EDHNightEvent::Fog
				: Name == TEXT("swarm") ? EDHNightEvent::Swarm : Name == TEXT("toxic") ? EDHNightEvent::Toxic
				: Name == TEXT("siege") ? EDHNightEvent::Siege : EDHNightEvent::None;
			if (TestGM) TestGM->ForceNightEvent(E);
		}
		else if (P.StartsWith(TEXT("tier"))) Mods.Tier = (uint8)FMath::Clamp(FCString::Atoi(*P.RightChop(4)), 0, 3);
		else if (P.StartsWith(TEXT("pitch"))) ClientSetRotation(FRotator(-FCString::Atof(*P.RightChop(5)), GetControlRotation().Yaw, 0.f));
		else if (P.StartsWith(TEXT("turn"))) ClientSetRotation(FRotator(GetControlRotation().Pitch, GetControlRotation().Yaw + FCString::Atof(*P.RightChop(4)), 0.f));
		else if (P.StartsWith(TEXT("hour")))
		{
			if (ADHGameState* TestGS = GetWorld()->GetGameState<ADHGameState>())
			{
				TestGS->TimeOfDay = FMath::Fmod(FCString::Atof(*P.RightChop(4)), 24.f);
			}
		}
		else if (P.StartsWith(TEXT("rain")))
		{
			if (ADHGameState* TestGS = GetWorld()->GetGameState<ADHGameState>())
			{
				TestGS->Rain = FMath::Clamp(FCString::Atof(*P.RightChop(4)) / 100.f, 0.f, 1.f);
			}
		}
		else if (P.StartsWith(TEXT("w")) && (P == TEXT("wclear") || P == TEXT("wcloudy") || P == TEXT("wrain") || P == TEXT("wstorm") || P == TEXT("wfog")))
		{
			// the weather, right away
			const EDHWeather W = P == TEXT("wcloudy") ? EDHWeather::Cloudy : P == TEXT("wrain") ? EDHWeather::Rain
				: P == TEXT("wstorm") ? EDHWeather::Storm : P == TEXT("wfog") ? EDHWeather::Fog : EDHWeather::Clear;
			if (ADHGameMode* TestGM = GetWorld()->GetAuthGameMode<ADHGameMode>())
			{
				TestGM->SetWeather(W, true);
			}
		}
	}
	if (Weapon == EDHWeaponId::P90 && Mods.Optic == EDHMod::None)
	{
		Mods.Optic = EDHMod::RedDot;
	}
	if (Weapon == EDHWeaponId::DMR && Mods.Optic == EDHMod::None)
	{
		Mods.Optic = EDHMod::PrismScope;
	}
	// the campaign keeps its own kit unless a step names a gun
	const bool bKeepKit = ADHGameState::IsCampaign(this) && Weapon == EDHWeaponId::Rifle && !Parts.Contains(TEXT("rifle"));
	if (!bKeepKit)
	{
		Char->Inventory->Add(EDHItem::Grenade, 5);
	}
	if (Parts.Contains(TEXT("throwables")))
	{
		Char->Inventory->Add(EDHItem::Molotov, 3);
		Char->Inventory->Add(EDHItem::Flashbang, 3);
		Char->Inventory->Add(EDHItem::SmokeGrenade, 3);
	}
	// "knife", "axe", "sledge", "pickaxe": that melee weapon in the bag and equipped ("melee": all four)
	{
		const TPair<const TCHAR*, EDHItem> MeleeTokens[] = { { TEXT("knife"), EDHItem::Knife }, { TEXT("axe"), EDHItem::FireAxe }, { TEXT("sledge"), EDHItem::Sledgehammer }, { TEXT("pickaxe"), EDHItem::Pickaxe } };
		for (const TPair<const TCHAR*, EDHItem>& M : MeleeTokens)
		{
			if (Parts.Contains(TEXT("melee")))
			{
				Char->Inventory->Add(M.Value, 1);
			}
			if (Parts.Contains(M.Key))
			{
				Char->Inventory->Add(M.Value, 1);
				Char->MeleeItem = M.Value;
			}
		}
	}
	if (Parts.Contains(TEXT("kit")))
	{
		// a full bag for the inventory screen
		const TPair<EDHItem, int32> Kit[] = { { EDHItem::AmmoRifle, 120 }, { EDHItem::AmmoShotgun, 24 }, { EDHItem::AmmoSniper, 15 }, { EDHItem::Bandage, 3 },
			{ EDHItem::Medkit, 2 }, { EDHItem::Antibiotics, 1 }, { EDHItem::Food, 3 }, { EDHItem::Water, 2 }, { EDHItem::Claymore, 2 }, { EDHItem::Turret, 1 },
			{ EDHItem::WeaponDMR, 1 }, { EDHItem::WeaponSMG, 1 }, { EDHItem::Scrap, 12 }, { EDHItem::Wood, 9 } };
		for (const TPair<EDHItem, int32>& K : Kit)
		{
			Char->Inventory->Add(K.Key, K.Value);
		}
	}
	ADHPlayerState* PS = GetPlayerState<ADHPlayerState>();
	if (Parts.Contains(TEXT("god")) && GetPawn())
	{
		GetPawn()->SetCanBeDamaged(false);
	}
	// "infected": a bite went bad; "killcount": five infected on the kill counter (both bring up their tip)
	if (Parts.Contains(TEXT("infected")))
	{
		Char->Survival->bInfected = true;
	}
	if (PS && Parts.Contains(TEXT("killcount")))
	{
		PS->ZombieKills = FMath::Max(PS->ZombieKills, 5);
	}
	if (PS && Parts.Contains(TEXT("cash")))
	{
		PS->AddCash(5000);
	}
	if (PS && Parts.Contains(TEXT("levelup")))
	{
		PS->AddXP(DHData::XPForLevel(PS->Level) + DHData::XPForLevel(PS->Level + 1) + 5);
	}
	const FVector Fwd = Char->GetActorForwardVector();
	const FVector Right = Char->GetActorRightVector();
	// "right140": step the survivor sideways ("fwd" is handled with the view nudges further down)
	for (const FString& P : Parts)
	{
		if (P.StartsWith(TEXT("right")))
		{
			const float D = FCString::Atof(*P.RightChop(5));
			Char->SetActorLocation(Char->GetActorLocation() + Right * D, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
	if (Parts.Contains(TEXT("shop")))
	{
		// stand in front of the nearest trader
		ADHTrader* Best = nullptr;
		float BestDist = TNumericLimits<float>::Max();
		for (TActorIterator<ADHTrader> It(GetWorld()); It; ++It)
		{
			const float D = FVector::Dist(It->GetActorLocation(), Char->GetActorLocation());
			if (D < BestDist) { BestDist = D; Best = *It; }
		}
		if (Best)
		{
			const FVector Front = Best->GetActorForwardVector();
			const FVector Loc = Best->GetActorLocation() + Front * 180.f + FVector(0.f, 0.f, 60.f);
			Char->TeleportTo(Loc, FRotator(0.f, (-Front).Rotation().Yaw, 0.f));
			ClientSetRotation(FRotator(-10.f, (-Front).Rotation().Yaw, 0.f));
		}
	}
	// "seeres" etc.: hover above a district looking at it (mil, down, res, ind, con, park, hosp, gas, house, map);
	// "inhouse": stand inside the first walk-in house
	ADHCityGenerator* City = nullptr;
	for (TActorIterator<ADHCityGenerator> It(GetWorld()); It; ++It)
	{
		City = *It;
	}
	for (const FString& P : Parts)
	{
		if (!City)
		{
			break;
		}
		if (P.StartsWith(TEXT("see")) && P != TEXT("seeloot") && P != TEXT("seelooter") && !P.StartsWith(TEXT("seecamp")) && !P.StartsWith(TEXT("seeedge")))
		{
			using EDistrict = ADHCityGenerator::EDistrict;
			// "seeshoplow": at street level instead of hovering over the block
			const bool bLow = P.EndsWith(TEXT("low"));
			const FString Name = P.RightChop(3).LeftChop(bLow ? 3 : 0);
			const TMap<FString, EDistrict> Names = { { TEXT("mil"), EDistrict::Military }, { TEXT("down"), EDistrict::Downtown }, { TEXT("res"), EDistrict::Residential },
				{ TEXT("ind"), EDistrict::Industrial }, { TEXT("con"), EDistrict::Construction }, { TEXT("park"), EDistrict::Park }, { TEXT("hosp"), EDistrict::Hospital },
				{ TEXT("gas"), EDistrict::GasStation }, { TEXT("pol"), EDistrict::Police }, { TEXT("shop"), EDistrict::Shops } };
			FVector Target(0.f);
			float Height = 2400.f;
			float Back = 3400.f;
			float HouseYaw = 0.f;
			if (Name == TEXT("map"))
			{
				Height = 30000.f;
				Back = 24000.f;
			}
			else if (Name == TEXT("house"))
			{
				if (!City->FindHouse(Target, HouseYaw)) continue;
				Height = 800.f;
				Back = 2000.f;
			}
			else if (const EDistrict* D = Names.Find(Name))
			{
				if (!City->FindDistrict(*D, Target)) continue;
			}
			else
			{
				continue;
			}
			FVector Dir = FVector(1.f, 0.55f, 0.f).GetSafeNormal();
			FVector Eye = Target - Dir * Back + FVector(0.f, 0.f, Height);
			if (bLow)
			{
				// standing at the block's corner in the street, looking along its -X side past the fronts
				const float HalfB = City->BlockSize * 0.5f;
				Eye = Target + FVector(-HalfB - City->StreetWidth * 0.3f, -HalfB - City->StreetWidth * 0.3f, 170.f);
				Dir = FVector(0.22f, 1.f, -0.03f).GetSafeNormal();
				Target = Eye + Dir * 1000.f;
			}
			Char->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
			Char->GetCharacterMovement()->StopMovementImmediately();
			Char->TeleportTo(Eye, Dir.Rotation(), false, true);
			ClientSetRotation((Target - Eye).Rotation());
		}
		else if (P == TEXT("seelooter"))
		{
			// hover 20 m off a looter (one out on a raid if there is one), looking at it: run it a few times to follow
			ADHLooter* Pick = nullptr;
			for (TActorIterator<ADHLooter> It(GetWorld()); It; ++It)
			{
				if (!It->bDead && (!Pick || (It->GetGoal() && !Pick->GetGoal())))
				{
					Pick = *It;
				}
			}
			if (Pick)
			{
				const FVector At = Pick->GetActorLocation();
				const FVector Eye = At + FVector(-1300.f, -1300.f, 800.f);
				Char->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
				Char->GetCharacterMovement()->StopMovementImmediately();
				Char->TeleportTo(Eye, FRotator::ZeroRotator, false, true);
				ClientSetRotation((At - Eye).Rotation());
				UE_LOG(LogTemp, Log, TEXT("seelooter: %s at %s, goal %s, carrying %d"), *Pick->GetName(), *At.ToString(), Pick->GetGoal() ? *Pick->GetGoal()->GetLabel() : TEXT("-"), Pick->CarriedStacks());
			}
		}
		else if (P == TEXT("seeloot"))
		{
			// hover behind the highest container in the first house (upper floor), looking at it
			FVector Center;
			float Yaw = 0.f;
			ADHLootContainer* Best = nullptr;
			if (City->FindHouse(Center, Yaw))
			{
				for (TActorIterator<ADHLootContainer> It(GetWorld()); It; ++It)
				{
					if (FVector::Dist2D(It->GetActorLocation(), Center) < 1100.f && (!Best || It->GetActorLocation().Z > Best->GetActorLocation().Z))
					{
						Best = *It;
					}
				}
			}
			if (Best)
			{
				Char->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
				Char->GetCharacterMovement()->StopMovementImmediately();
				const FVector Eye = Best->GetActorLocation() + FVector(-220.f, -60.f, 120.f);
				Char->TeleportTo(Eye, FRotator(0.f, 0.f, 0.f), false, true);
				ClientSetRotation((Best->GetActorLocation() - Eye - FVector(0.f, 0.f, 64.f)).Rotation());
				UE_LOG(LogTemp, Log, TEXT("seeloot: %s at %s"), *Best->GetName(), *Best->GetActorLocation().ToString());
			}
		}
		else if (P.StartsWith(TEXT("walk")) || P.StartsWith(TEXT("roof")) || P.StartsWith(TEXT("stairs")) || P.StartsWith(TEXT("look")))
		{
			// "walk3": inside walk-in building 3 (ground floor), "stairs3": in front of its stairwell door,
			// "roof3": on its roof, "look3": hovering outside, looking at it
			const int32 Prefix = P.StartsWith(TEXT("stairs")) ? 6 : 4;
			const FString Digits = P.RightChop(Prefix);
			FVector Center, Size;
			float Yaw = 0.f;
			if (Digits.IsEmpty() || !Digits.IsNumeric() || !City->FindWalkIn(FCString::Atoi(*Digits), Center, Yaw, Size))
			{
				continue;
			}
			const FRotator R(0.f, Yaw, 0.f);
			const float M = ADHCityGenerator::Module;
			const FVector Cell = Center + R.RotateVector(FVector(-Size.X * 0.5f + M * 1.5f, -Size.Y * 0.5f + M * 0.5f, 0.f));
			if (P.StartsWith(TEXT("look")))
			{
				const FVector Eye = Center + R.RotateVector(FVector(-Size.X * 0.5f - 900.f, -Size.Y * 0.5f - 1300.f, 0.f)) + FVector(0.f, 0.f, Size.Z * 0.5f + 500.f);
				Char->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
				Char->GetCharacterMovement()->StopMovementImmediately();
				Char->TeleportTo(Eye, FRotator::ZeroRotator, false, true);
				ClientSetRotation((Center + FVector(0.f, 0.f, Size.Z * 0.4f) - Eye).Rotation());
				continue;
			}
			FVector Spot = Cell + FVector(0.f, 0.f, 110.f);
			float Face = Yaw + 90.f;
			if (P.StartsWith(TEXT("stairs")))
			{
				Spot = Center + R.RotateVector(FVector(-Size.X * 0.5f + M * 0.5f, Size.Y * 0.5f - 2.f * M - 150.f, 110.f));
			}
			else if (P.StartsWith(TEXT("roof")))
			{
				Spot.Z += Size.Z;
			}
			const bool bMoved = Char->TeleportTo(Spot, FRotator(0.f, Face, 0.f));
			ClientSetRotation(FRotator(-5.f, Face, 0.f));
			UE_LOG(LogTemp, Log, TEXT("DHTest %s: building at %s yaw %.0f size %s, to %s: %s"), *P, *Center.ToString(), Yaw, *Size.ToString(), *Spot.ToString(), bMoved ? TEXT("ok") : TEXT("blocked"));
		}
		else if (P.StartsWith(TEXT("seecamp")) || P.StartsWith(TEXT("seeedge")))
		{
			// "seecamp0": hovering over the first shanty camp; "seeedge0": at the city limit on a highway (0..3),
			// looking out of town
			const int32 Index = FCString::Atoi(*P.RightChop(7));
			FVector Eye, Look;
			if (P.StartsWith(TEXT("seecamp")))
			{
				if (!City->GetCampSpots().IsValidIndex(Index))
				{
					continue;
				}
				const FVector Camp = City->GetCampSpots()[Index].GetLocation();
				const FVector Back = City->GetCampSpots()[Index].GetRotation().GetForwardVector();
				Eye = Camp + Back * 2600.f + FVector(0.f, 0.f, 1500.f);
				Look = Camp;
			}
			else
			{
				const float Half = City->GetHalfExtent();
				const float Road = -Half + City->StreetWidth * 0.5f + (City->GridSize / 2) * (City->BlockSize + City->StreetWidth);
				const FVector Out = FRotator(0.f, (Index % 4) * 90.f, 0.f).Vector();
				const FVector Lat = FMath::Abs(Out.X) > 0.5f ? FVector(0.f, 1.f, 0.f) : FVector(1.f, 0.f, 0.f);
				Eye = Lat * Road + Out * (Half - 600.f) + FVector(0.f, 0.f, 700.f);
				Look = Lat * Road + Out * (Half + 5000.f);
			}
			Char->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
			Char->GetCharacterMovement()->StopMovementImmediately();
			Char->TeleportTo(Eye, FRotator::ZeroRotator, false, true);
			ClientSetRotation((Look - Eye).Rotation());
		}
		else if (P == TEXT("inhouse"))
		{
			FVector Center;
			float Yaw = 0.f;
			if (City->FindHouse(Center, Yaw))
			{
				Char->TeleportTo(Center + FVector(0.f, 0.f, 110.f), FRotator(0.f, Yaw, 0.f));
				ClientSetRotation(FRotator(-8.f, Yaw, 0.f));
			}
		}
	}
	// Last Stand: "camX_Y_Z_TX_TY_TZ" hover at X,Y,Z looking at TX,TY,TZ; "standX_Y_Yaw" stand there; "opengates";
	// "use" the nearest station; "boardsoff" every board torn off; "repair" the nearest breach;
	// "wave7" the next wave is wave 7 and starts now; "wavelog" what the wave is doing, once a second
	ADHGameMode* WaveGM = GetWorld()->GetAuthGameMode<ADHGameMode>();
	for (const FString& P : Parts)
	{
		TArray<FString> N;
		if (P.StartsWith(TEXT("cam")) && P.RightChop(3).ParseIntoArray(N, TEXT("_")) == 6)
		{
			const FVector Eye(FCString::Atof(*N[0]), FCString::Atof(*N[1]), FCString::Atof(*N[2]));
			const FVector At(FCString::Atof(*N[3]), FCString::Atof(*N[4]), FCString::Atof(*N[5]));
			Char->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
			Char->GetCharacterMovement()->StopMovementImmediately();
			Char->TeleportTo(Eye, FRotator::ZeroRotator, false, true);
			ClientSetRotation((At - Eye).Rotation());
		}
		else if (P.StartsWith(TEXT("stand")) && P.RightChop(5).ParseIntoArray(N, TEXT("_")) == 3)
		{
			const float Yaw = FCString::Atof(*N[2]);
			Char->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			const bool bMoved = Char->TeleportTo(FVector(FCString::Atof(*N[0]), FCString::Atof(*N[1]), 140.f), FRotator(0.f, Yaw, 0.f));
			ClientSetRotation(FRotator(-5.f, Yaw, 0.f));
			UE_LOG(LogTemp, Log, TEXT("DHTest %s: %s"), *P, bMoved ? TEXT("ok") : TEXT("blocked"));
		}
		else if (P.StartsWith(TEXT("opengate")) && WaveGM)
		{
			// "opengates": all of them, "opengate0": only the first
			const bool bAll = P == TEXT("opengates");
			const int32 Only = bAll ? -1 : FCString::Atoi(*P.RightChop(8));
			for (TActorIterator<ADHArenaStation> It(GetWorld()); It; ++It)
			{
				if (It->Kind == EDHStation::Gate && (bAll || It->GateIndex == Only))
				{
					WaveGM->ArenaGateOpened(It->GateIndex, Char);
					It->Destroy();
				}
			}
		}
		else if (P == TEXT("use") || P == TEXT("repair"))
		{
			AActor* Best = nullptr;
			float BestDist = 400.f;
			for (TActorIterator<AActor> It(GetWorld()); It; ++It)
			{
				const bool bFits = P == TEXT("use") ? It->IsA<ADHArenaStation>() : It->IsA<ADHArenaBreach>();
				const float D = FVector::Dist2D(It->GetActorLocation(), Char->GetActorLocation());
				if (bFits && D < BestDist)
				{
					BestDist = D;
					Best = *It;
				}
			}
			if (ADHArenaStation* Station = Cast<ADHArenaStation>(Best))
			{
				UE_LOG(LogTemp, Log, TEXT("DHTest use: %s"), *Station->GetPrompt(Char));
				Station->Use(Char);
			}
			else if (ADHArenaBreach* Breach = Cast<ADHArenaBreach>(Best))
			{
				Breach->SetBoards(Breach->Boards - 1);
				UE_LOG(LogTemp, Log, TEXT("DHTest repair: %s"), Breach->Repair(Char) ? TEXT("ok") : TEXT("refused"));
			}
		}
		else if (P == TEXT("killothers") || P == TEXT("killall"))
		{
			for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
			{
				if (!It->bDead && (*It != Char || P == TEXT("killall")))
				{
					const FString Who = It->GetPlayerState() ? It->GetPlayerState()->GetPlayerName() : GetNameSafe(*It);
					It->SetCanBeDamaged(true);
					It->Boosts = 0;   // Second Chance would save them
					UGameplayStatics::ApplyDamage(*It, 100000.f, nullptr, nullptr, UDamageType::StaticClass());
					UE_LOG(LogTemp, Log, TEXT("DHTest %s: %s is %s"), *P, *Who, It->bDead ? TEXT("down") : TEXT("still up"));
				}
			}
		}
		else if (P.StartsWith(TEXT("powerup")) && P.RightChop(7).IsNumeric() && WaveGM)
		{
			// "powerup2": that power-up on the floor 2.5 m ahead ("fwd250" after it walks into it)
			const FVector Feet = Char->GetActorLocation() - FVector(0.f, 0.f, Char->GetSimpleCollisionHalfHeight());
			const int32 Kind = FMath::Clamp(FCString::Atoi(*P.RightChop(7)), 0, (int32)EDHPowerUp::MAX - 1);
			WaveGM->ArenaSpawnPowerUp((EDHPowerUp)Kind, Feet + FRotator(0.f, Char->GetActorRotation().Yaw, 0.f).Vector() * 250.f);
		}
		else if (P == TEXT("boardsoff"))
		{
			for (TActorIterator<ADHArenaBreach> It(GetWorld()); It; ++It)
			{
				It->SetBoards(0);
			}
		}
		else if (P == TEXT("wavelog"))
		{
			TSharedRef<FTimerHandle> Handle = MakeShared<FTimerHandle>();
			TSharedRef<int32> Left = MakeShared<int32>(6);
			TWeakObjectPtr<ADHCharacter> WeakChar = Char;
			GetWorldTimerManager().SetTimer(*Handle, FTimerDelegate::CreateWeakLambda(this, [this, Handle, Left, WeakChar]()
			{
				const ADHGameState* LogGS = GetWorld()->GetGameState<ADHGameState>();
				if (!WeakChar.IsValid() || !LogGS || --*Left < 0)
				{
					GetWorldTimerManager().ClearTimer(*Handle);
					return;
				}
				const ADHCityGenerator* LogCity = ADHCityGenerator::Find(GetWorld());
				int32 Inside = 0, Outside = 0, Moving = 0;
				float Nearest = 1e9f, PaceSum = 0.f;
				for (TActorIterator<ADHZombie> It(GetWorld()); It; ++It)
				{
					if (It->bDead) continue;
					const FVector L = It->GetActorLocation();
					(LogCity && LogCity->GetArena().ZoneOf(L) >= 0 ? Inside : Outside)++;
					Moving += It->GetVelocity().Size2D() > 30.f ? 1 : 0;
					PaceSum += It->GetMoveSpeed();
					Nearest = FMath::Min(Nearest, FVector::Dist2D(L, WeakChar->GetActorLocation()));
				}
				FString Boards;
				for (TActorIterator<ADHArenaBreach> It(GetWorld()); It; ++It)
				{
					Boards += FString::FromInt(It->Boards);
				}
				const ADHPlayerState* LogPS = WeakChar->GetPlayerState<ADHPlayerState>();
				UE_LOG(LogTemp, Log, TEXT("DHTest wave %d: left %d, break %.0f, infected %d inside %d outside (%d moving, pace %.0f), nearest %.1f m, boards %s, points %d, health %.0f, killshot %.0f, double %.0f"),
					LogGS->Wave, LogGS->WaveLeft, LogGS->WaveBreak, Inside, Outside, Moving, Inside + Outside > 0 ? PaceSum / (Inside + Outside) : 0.f, Nearest / 100.f, *Boards,
					LogPS ? LogPS->Cash : 0, WeakChar->Survival->Health, LogGS->KillshotLeft(), LogGS->DoubleScoreLeft());
			}), 1.f, true);
		}
		else if (P == TEXT("autokill"))
		{
			// a bot's trigger finger: twice a second the nearest infected within 9 m takes a hit, then dies
			TSharedRef<FTimerHandle> Handle = MakeShared<FTimerHandle>();
			TSharedRef<int32> Left = MakeShared<int32>(13);
			TWeakObjectPtr<ADHCharacter> WeakChar = Char;
			GetWorldTimerManager().SetTimer(*Handle, FTimerDelegate::CreateWeakLambda(this, [this, Handle, Left, WeakChar]()
			{
				if (!WeakChar.IsValid() || --*Left < 0)
				{
					GetWorldTimerManager().ClearTimer(*Handle);
					return;
				}
				ADHZombie* Best = nullptr;
				float BestDist = 900.f;
				for (TActorIterator<ADHZombie> It(GetWorld()); It; ++It)
				{
					const float D = FVector::Dist(It->GetActorLocation(), WeakChar->GetActorLocation());
					if (!It->bDead && D < BestDist)
					{
						BestDist = D;
						Best = *It;
					}
				}
				if (Best)
				{
					UGameplayStatics::ApplyDamage(Best, 5.f, this, WeakChar.Get(), UDamageType::StaticClass());
					UGameplayStatics::ApplyDamage(Best, 100000.f, this, WeakChar.Get(), UDamageType::StaticClass());
					UE_LOG(LogTemp, Log, TEXT("DHTest autokill at %.1f m"), BestDist / 100.f);
				}
			}), 0.5f, true);
		}
		else if (P.StartsWith(TEXT("wave")) && P.RightChop(4).IsNumeric() && WaveGM)
		{
			WaveGM->DebugWave(FCString::Atoi(*P.RightChop(4)));
		}
		// the campaign: "cnext" chapter done, "cwipe" all down, "cskip" no more waiting (gate, rescue), "cmob" a mob,
		// "cnoend" nothing ends the chapter (screenshots), "downme" this survivor goes down
		else if ((P == TEXT("cnext") || P == TEXT("cwipe") || P == TEXT("cskip") || P == TEXT("cmob") || P == TEXT("cnoend") || P == TEXT("crescue") || P == TEXT("cwatch") || P == TEXT("czap")) && WaveGM)
		{
			WaveGM->DebugCampaign(P.RightChop(1));
		}
		else if (P == TEXT("downme"))
		{
			const bool bDown = Char->GoDown();
			UE_LOG(LogTemp, Log, TEXT("DHTest downme: %s"), bDown ? TEXT("down") : TEXT("not down"));
		}
		else if (City && City->IsCampaign() && (P.StartsWith(TEXT("croute")) || P == TEXT("cgate") || P == TEXT("cend") || P == TEXT("cradio") || P == TEXT("cover") || P == TEXT("cfront")))
		{
			// "croute40": on the route 40 % of the way, looking along it; "cgate": in front of the alarm gate;
			// "cend": inside the end room, facing its door; "cradio": at the radio; "cover": high over the middle of
			// the route looking down; "cfront": 6 m out of the start room's door, looking back at it
			const ADHCityGenerator::FCampaignLayout& L = City->GetCampaign();
			auto Stand = [this, Char](const FVector& At, float Yaw)
			{
				Char->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
				const bool bMoved = Char->TeleportTo(FVector(At.X, At.Y, 140.f), FRotator(0.f, Yaw, 0.f));
				ClientSetRotation(FRotator(-5.f, Yaw, 0.f));
				return bMoved;
			};
			bool bOk = true;
			if (P.StartsWith(TEXT("croute")))
			{
				const float S = L.Length * FMath::Clamp(FCString::Atof(*P.RightChop(6)) / 100.f, 0.f, 1.f);
				bOk = Stand(L.PointAt(S), L.DirAt(S).Rotation().Yaw);
			}
			else if (P == TEXT("cgate") && L.GateS >= 0.f)
			{
				const FVector D = L.DirAt(L.GateS);
				bOk = Stand(L.PointAt(L.GateS) - D * 500.f, D.Rotation().Yaw);
			}
			else if (P == TEXT("cend"))
			{
				const FVector F = L.EndDoor.GetRotation().GetForwardVector();
				bOk = Stand(L.EndBox.GetCenter() + F * 150.f, F.Rotation().Yaw);
			}
			else if (P == TEXT("cradio"))
			{
				for (TActorIterator<ADHArenaStation> It(GetWorld()); It; ++It)
				{
					if (It->Kind == EDHStation::Radio)
					{
						const FVector F = It->GetActorForwardVector();
						bOk = Stand(It->GetActorLocation() + F * 150.f, (-F).Rotation().Yaw);
					}
				}
			}
			else if (P == TEXT("cfront"))
			{
				const FVector F = L.StartDoor.GetRotation().GetForwardVector();
				bOk = Stand(L.StartDoor.GetLocation() + F * 600.f, (-F).Rotation().Yaw);
			}
			else if (P == TEXT("cover"))
			{
				const FVector Mid = L.PointAt(L.Length * 0.5f);
				FBox Span(ForceInit);
				for (const FVector& V : L.Route)
				{
					Span += V;
				}
				const float Up = FMath::Max(Span.GetSize().X, Span.GetSize().Y) * 0.9f + 3000.f;
				Char->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
				Char->GetCharacterMovement()->StopMovementImmediately();
				const FVector Eye = Span.GetCenter() + FVector(-Up * 0.35f, 0.f, Up);
				Char->TeleportTo(Eye, FRotator::ZeroRotator, false, true);
				ClientSetRotation((Span.GetCenter() - Eye).Rotation());
				(void)Mid;
			}
			UE_LOG(LogTemp, Log, TEXT("DHTest %s: %s"), *P, bOk ? TEXT("ok") : TEXT("blocked"));
		}
		else if (P == TEXT("crevive"))
		{
			// "crevive": beside the nearest teammate on the ground, helping them up
			ADHCharacter* Down = nullptr;
			for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
			{
				if (*It != Char && It->bDowned && !It->bDead)
				{
					Down = *It;
				}
			}
			if (Down)
			{
				const FVector At = Down->GetActorLocation() + FVector(120.f, 0.f, 40.f);
				Char->TeleportTo(At, FRotator(0.f, 180.f, 0.f));
				Char->BeginRevive(Down);
			}
			UE_LOG(LogTemp, Log, TEXT("DHTest crevive: %s"), Down ? *Down->GetName() : TEXT("nobody down"));
		}
		else if (P == TEXT("cuse") || P == TEXT("cusedoor"))
		{
			// "cuse": the nearest station, whatever it is (doors, the gate, the radio, a crate); "cusedoor": the
			// nearest safe room door
			ADHArenaStation* Best = nullptr;
			float BestDist = 600.f;
			for (TActorIterator<ADHArenaStation> It(GetWorld()); It; ++It)
			{
				const float D = FVector::Dist(It->GetActorLocation(), Char->GetActorLocation());
				if (D < BestDist && !It->IsHidden() && (P == TEXT("cuse") || It->Kind == EDHStation::SafeDoor))
				{
					BestDist = D;
					Best = *It;
				}
			}
			if (Best)
			{
				Best->Use(Char);
			}
			UE_LOG(LogTemp, Log, TEXT("DHTest cuse: %s at %.1f m"), Best ? *UEnum::GetValueAsString(Best->Kind) : TEXT("nothing"), BestDist / 100.f);
		}
		else if (P == TEXT("clog"))
		{
			// once a second: what the chapter is doing
			TWeakObjectPtr<ADHCharacter> WeakChar = Char;
			FTimerHandle Handle;
			GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, WeakChar]()
			{
				const ADHGameState* LogGS = GetWorld()->GetGameState<ADHGameState>();
				if (!LogGS || !LogGS->bCampaign)
				{
					return;
				}
				int32 Horde = 0, Roam = 0, Near = 0;
				for (TActorIterator<ADHZombie> It(GetWorld()); It; ++It)
				{
					if (It->bDead) continue;
					(It->IsHorde() ? Horde : Roam)++;
					Near += WeakChar.IsValid() && FVector::Dist(It->GetActorLocation(), WeakChar->GetActorLocation()) < 2000.f ? 1 : 0;
				}
				UE_LOG(LogTemp, Log, TEXT("DHTest camp: stage %d, %.0f / %.0f m, timer %.0f, infected %d hunting %d roaming (%d within 20 m), health %.0f%s"),
					LogGS->Stage, LogGS->RouteProgress / 100.f, LogGS->RouteLength / 100.f, LogGS->StageTimer, Horde, Roam, Near,
					WeakChar.IsValid() ? WeakChar->Survival->Health : 0.f,
					WeakChar.IsValid() && WeakChar->bDowned ? *FString::Printf(TEXT(" DOWN %.0f"), WeakChar->DownHealth) : TEXT(""));
			}), 1.f, true);
		}
		else if (P.StartsWith(TEXT("gun")) && P.Len() > 3)
		{
			// "gunarc", "gunbr3" ...: that gun in the hands as if bought, its ammo full
			const FString Name = P.RightChop(3);
			const TPair<const TCHAR*, EDHWeaponId> Guns[] = { { TEXT("coach"), EDHWeaponId::CoachGun }, { TEXT("hc50"), EDHWeaponId::HandCannon },
				{ TEXT("br3"), EDHWeaponId::Burst }, { TEXT("shredder"), EDHWeaponId::Shredder }, { TEXT("arc"), EDHWeaponId::Arc },
				{ TEXT("m870"), EDHWeaponId::Shotgun }, { TEXT("m45"), EDHWeaponId::M45 }, { TEXT("lmg"), EDHWeaponId::LMG } };
			for (const TPair<const TCHAR*, EDHWeaponId>& G : Guns)
			{
				if (Name == G.Key)
				{
					Char->ArenaGiveWeapon(G.Value);
					UE_LOG(LogTemp, Log, TEXT("DHTest gun: %s, %d in the magazine"), DHData::GetWeapon(G.Value).Name, Char->MagAmmo[Char->ActiveSlot]);
				}
			}
		}
		else if (P == TEXT("shoot") || P == TEXT("shoot3") || (P.StartsWith(TEXT("shootd")) && P.RightChop(6).IsNumeric()))
		{
			// a tap on the trigger; "shoot3": three, a second apart; "shootd54": one after 5.4 s (just before the
			// step's screenshot)
			const int32 Taps = P == TEXT("shoot3") ? 3 : 1;
			const float Delay = P.StartsWith(TEXT("shootd")) ? FCString::Atof(*P.RightChop(6)) / 10.f : 0.f;
			TWeakObjectPtr<ADHCharacter> WeakChar = Char;
			for (int32 i = 0; i < Taps; ++i)
			{
				const float At = Delay + 1.f * i;
				if (At <= 0.f)
				{
					Char->FirePressed();
					Char->FireReleased();
					continue;
				}
				FTimerHandle Handle;
				GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [WeakChar]()
				{
					if (WeakChar.IsValid())
					{
						WeakChar->FirePressed();
						WeakChar->FireReleased();
						UE_LOG(LogTemp, Log, TEXT("DHTest shoot: %d left in the magazine"), WeakChar->MagAmmo[WeakChar->ActiveSlot]);
					}
				}), At, false);
			}
		}
	}
	// "aimnear": look at the chest of the nearest infected (after the zoo above has put some down)
	if (Parts.Contains(TEXT("aimnear")))
	{
		const FVector Eye = Char->GetPawnViewLocation();
		const ADHZombie* Best = nullptr;
		for (TActorIterator<ADHZombie> It(GetWorld()); It; ++It)
		{
			if (!It->bDead && (!Best || FVector::DistSquared(Eye, It->GetActorLocation()) < FVector::DistSquared(Eye, Best->GetActorLocation())))
			{
				Best = *It;
			}
		}
		if (Best)
		{
			ClientSetRotation((Best->GetActorLocation() + FVector(0.f, 0.f, 25.f) - Eye).Rotation());
			UE_LOG(LogTemp, Log, TEXT("DHTest aimnear: %s at %.0f cm"), *Best->GetName(), FVector::Dist(Eye, Best->GetActorLocation()));
		}
	}
	// "turn90", "tilt-20", "fwd300", "lift280": nudge the view or the position after the teleports above;
	// "run25": walk forward for 2.5 seconds (stairs, doors)
	for (const FString& P : Parts)
	{
		const FRotator View = GetControlRotation();
		if (P.StartsWith(TEXT("turn")))
		{
			ClientSetRotation(FRotator(View.Pitch, View.Yaw + FCString::Atof(*P.RightChop(4)), 0.f));
		}
		else if (P.StartsWith(TEXT("tilt")))
		{
			ClientSetRotation(FRotator(-FCString::Atof(*P.RightChop(4)), View.Yaw, 0.f));
		}
		else if (P.StartsWith(TEXT("fwd")) || P.StartsWith(TEXT("lift")))
		{
			const bool bFwd = P.StartsWith(TEXT("fwd"));
			const float Dist = FCString::Atof(*P.RightChop(bFwd ? 3 : 4));
			const FVector Move = bFwd ? FRotator(0.f, View.Yaw, 0.f).Vector() * Dist : FVector(0.f, 0.f, Dist);
			Char->TeleportTo(Char->GetActorLocation() + Move, Char->GetActorRotation());
		}
		else if (P.StartsWith(TEXT("run")))
		{
			TSharedRef<FTimerHandle> Handle = MakeShared<FTimerHandle>();
			TSharedRef<float> Left = MakeShared<float>(FCString::Atof(*P.RightChop(3)) * 0.1f);
			TWeakObjectPtr<ADHCharacter> WeakChar = Char;
			UE_LOG(LogTemp, Log, TEXT("DHTest run: from %s"), *Char->GetActorLocation().ToString());
			GetWorldTimerManager().SetTimer(*Handle, FTimerDelegate::CreateWeakLambda(this, [this, Handle, Left, WeakChar]()
			{
				*Left -= 0.02f;
				if (!WeakChar.IsValid() || *Left <= 0.f)
				{
					if (WeakChar.IsValid())
					{
						UE_LOG(LogTemp, Log, TEXT("DHTest run: ended at %s"), *WeakChar->GetActorLocation().ToString());
					}
					GetWorldTimerManager().ClearTimer(*Handle);
					return;
				}
				WeakChar->AddMovementInput(FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector(), 1.f);
			}), 0.02f, true);
		}
		else if (P == TEXT("roamers"))
		{
			// once a second through the step: how far the roaming infected are and whether they come your way
			TSharedRef<FTimerHandle> Handle = MakeShared<FTimerHandle>();
			TSharedRef<int32> Left = MakeShared<int32>(6);
			TWeakObjectPtr<ADHCharacter> WeakChar = Char;
			GetWorldTimerManager().SetTimer(*Handle, FTimerDelegate::CreateWeakLambda(this, [this, Handle, Left, WeakChar]()
			{
				if (!WeakChar.IsValid() || --*Left < 0)
				{
					GetWorldTimerManager().ClearTimer(*Handle);
					return;
				}
				const FVector At = WeakChar->GetActorLocation();
				int32 Count = 0, Close = 0, Moving = 0, Toward = 0;
				float Nearest = 0.f;
				for (TActorIterator<ADHZombie> It(GetWorld()); It; ++It)
				{
					if (It->bDead || It->IsHorde()) continue;
					const float D = FVector::Dist2D(At, It->GetActorLocation());
					Nearest = Count++ == 0 ? D : FMath::Min(Nearest, D);
					Close += D < 2200.f ? 1 : 0;
					const FVector V = It->GetVelocity();
					if (V.Size2D() > 30.f)
					{
						++Moving;
						Toward += FVector::DotProduct(V.GetSafeNormal2D(), (At - It->GetActorLocation()).GetSafeNormal2D()) > 0.f ? 1 : 0;
					}
				}
				UE_LOG(LogTemp, Log, TEXT("DHTest roamers: %d alive, nearest %.0f m, %d within 22 m, %d of %d moving your way"), Count, Nearest / 100.f, Close, Toward, Moving);
			}), 1.f, true);
		}
	}
	ADHHordeDirector* Director = ADHHordeDirector::Get(Char);
	const bool bZoo = Parts.Contains(TEXT("zoo"));
	if (bZoo && Director)
	{
		// one of every infected in a row in front of you, frozen for screenshots; "near": only the kinds that can be
		// slim infected, 4 m away
		TArray<EDHZombieType> Kinds;
		const bool bNear = Parts.Contains(TEXT("near"));
		for (int32 i = 0; i < (int32)EDHZombieType::MAX; ++i)
		{
			if (!bNear || UDHAssetSettings::Get()->InfectedChance.Contains((EDHZombieType)i))
			{
				Kinds.Add((EDHZombieType)i);
			}
		}
		const int32 Num = Kinds.Num();
		for (int32 k = 0; k < Num; ++k)
		{
			const int32 i = (int32)Kinds[k];
			FVector Ground;
			const bool bBig = i == (int32)EDHZombieType::Boss || i == (int32)EDHZombieType::Matriarch;
			const FVector XY = Char->GetActorLocation() + Fwd * (bNear ? 420.f : bBig ? 1900.f : 1300.f) + Right * (k - (Num - 1) * 0.5f) * (bNear ? 105.f : 175.f);
			if (Director->FindGround(XY, Ground))
			{
				if (ADHZombie* Z = Director->SpawnZombie(Ground, false, (EDHZombieType)i))
				{
					Z->SetActorRotation(FRotator(0.f, (-Fwd).Rotation().Yaw, 0.f));
					Z->CustomTimeDilation = Parts.Contains(TEXT("live")) ? 1.f : 0.f;
				}
			}
		}
	}
	// "deer", "stag", "bandits", "looters": NPCs in front of you; with "pose" they stand still facing you (for screenshots)
	if (Director && (Parts.Contains(TEXT("deer")) || Parts.Contains(TEXT("stag")) || Parts.Contains(TEXT("bandits")) || Parts.Contains(TEXT("looters"))))
	{
		const bool bPose = Parts.Contains(TEXT("pose"));
		auto Place = [&](EDHNPCKind Kind, float Ahead, float Side)
		{
			FVector Ground;
			if (Director->FindGround(Char->GetActorLocation() + Fwd * Ahead + Right * Side, Ground))
			{
				if (ADHNPC* N = Director->SpawnNPC(Ground, Kind))
				{
					const bool bHuman = Kind == EDHNPCKind::Bandit || Kind == EDHNPCKind::Looter;
					N->SetActorRotation(FRotator(0.f, (-Fwd).Rotation().Yaw + (bHuman ? 0.f : 90.f), 0.f));
					N->bFrozenForTest = bPose;
				}
			}
		};
		if (Parts.Contains(TEXT("deer")))
		{
			Place(EDHNPCKind::Deer, bPose ? 700.f : 1500.f, -150.f);
			Place(EDHNPCKind::Deer, bPose ? 800.f : 1700.f, 250.f);
		}
		if (Parts.Contains(TEXT("stag")))
		{
			Place(EDHNPCKind::Stag, bPose ? 650.f : 1200.f, 0.f);
		}
		if (Parts.Contains(TEXT("looters")))
		{
			// -DHHeld=P,Y,R,X,Y,Z|...: with "pose", how the weapon sits in the hand, one variant per looter from left to right
			FString HeldList;
			TArray<FString> Variants;
			if (bPose && FParse::Value(FCommandLine::Get(), TEXT("DHHeld="), HeldList, false))
			{
				HeldList.ParseIntoArray(Variants, TEXT("|"));
			}
			const int32 Count = FMath::Max(3, Variants.Num());
			for (int32 i = 0; i < Count; ++i)
			{
				const float Side = Variants.Num() > 0 ? (i - (Count - 1) * 0.5f) * 110.f : (i == 0 ? -100.f : i == 1 ? 70.f : -230.f);
				const float Ahead = bPose ? (Variants.Num() > 0 ? 300.f : 260.f + i * 70.f) : 1100.f + i * 150.f;
				FVector Ground;
				if (!Director->FindGround(Char->GetActorLocation() + Fwd * Ahead + Right * Side, Ground))
				{
					continue;
				}
				ADHLooter* L = Cast<ADHLooter>(Director->SpawnNPC(Ground, EDHNPCKind::Looter));
				if (!L)
				{
					continue;
				}
				L->SetActorRotation(FRotator(0.f, (-Fwd).Rotation().Yaw, 0.f));
				L->bFrozenForTest = bPose;
				TArray<FString> N;
				if (Variants.IsValidIndex(i) && Variants[i].ParseIntoArray(N, TEXT(",")) == 6)
				{
					L->SetHeldOffset(FTransform(FRotator(FCString::Atof(*N[0]), FCString::Atof(*N[1]), FCString::Atof(*N[2])), FVector(FCString::Atof(*N[3]), FCString::Atof(*N[4]), FCString::Atof(*N[5]))));
				}
			}
		}
		if (Parts.Contains(TEXT("bandits")))
		{
			if (bPose)
			{
				Place(EDHNPCKind::Bandit, 260.f, -110.f);
				Place(EDHNPCKind::Bandit, 300.f, 60.f);
				Place(EDHNPCKind::Bandit, 420.f, -240.f);
				Place(EDHNPCKind::Bandit, 450.f, 230.f);
			}
			else
			{
				Director->SpawnBandits(Char->GetActorLocation() + Fwd * 2800.f, 3, Char->GetActorLocation());
			}
		}
	}
	// "gallery0", "gallery1"...: the static meshes of that group in -DHGallery=/Game/a/SM_A+/Game/b/SM_B|/Game/c/SM_C
	// in a row in front of you (left to right in list order; the previous group goes away), for looking at models
	// before they go into the city
	FString GalleryList;
	int32 GalleryGroup = -1;
	for (const FString& P : Parts)
	{
		if (P.StartsWith(TEXT("gallery")))
		{
			GalleryGroup = FCString::Atoi(*P.RightChop(7));
		}
	}
	if (GalleryGroup >= 0 && FParse::Value(FCommandLine::Get(), TEXT("DHGallery="), GalleryList, false))
	{
		static TArray<TWeakObjectPtr<AActor>> Shown;
		for (const TWeakObjectPtr<AActor>& Old : Shown)
		{
			if (Old.IsValid())
			{
				Old->Destroy();
			}
		}
		Shown.Reset();
		TArray<FString> Groups, Paths;
		GalleryList.ParseIntoArray(Groups, TEXT("|"));
		if (Groups.IsValidIndex(GalleryGroup))
		{
			Groups[GalleryGroup].ParseIntoArray(Paths, TEXT("+"));
		}
		TArray<UStaticMesh*> Meshes;
		float Total = 0.f;
		for (const FString& Path : Paths)
		{
			UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *Path);
			UE_LOG(LogTemp, Log, TEXT("DHTest gallery %d: %s %s"), Meshes.Num(), *Path, M ? TEXT("") : TEXT("(missing)"));
			if (M)
			{
				Meshes.Add(M);
				Total += FMath::Max(M->GetBoundingBox().GetSize().X, M->GetBoundingBox().GetSize().Y) + 60.f;
			}
		}
		const float Dist = FMath::Max(450.f, Total * 0.55f);
		float Cursor = -Total * 0.5f;
		for (UStaticMesh* M : Meshes)
		{
			const FBox B = M->GetBoundingBox();
			const float W = FMath::Max(B.GetSize().X, B.GetSize().Y) + 60.f;
			const FVector Spot = Char->GetActorLocation() + Fwd * Dist + Right * (Cursor + W * 0.5f);
			Cursor += W;
			FVector Ground = Spot - FVector(0.f, 0.f, 90.f);
			if (Director)
			{
				Director->FindGround(Spot, Ground);
			}
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FRotator Face(0.f, (-Fwd).Rotation().Yaw, 0.f);
			if (AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(Face, Ground - Face.RotateVector(B.GetCenter() * FVector(1.f, 1.f, 0.f)) - FVector(0.f, 0.f, B.Min.Z)), SP))
			{
				A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				A->GetStaticMeshComponent()->SetStaticMesh(M);
				Shown.Add(A);
			}
		}
	}
	// "lootrow": every kind of container that has models, one row per kind, its looks side by side (full on the left,
	// searched on the right), for checking the Container Models
	if (Parts.Contains(TEXT("lootrow")))
	{
		const EDHContainer Kinds[] = { EDHContainer::Crate, EDHContainer::Military, EDHContainer::AmmoCache, EDHContainer::Stash, EDHContainer::CarTrunk };
		const FVector Base = Char->GetActorLocation();
		const FRotator Face(0.f, (-Fwd).Rotation().Yaw, 0.f);
		for (int32 k = 0; k < UE_ARRAY_COUNT(Kinds); ++k)
		{
			for (int32 c = 0; c < 8; ++c)
			{
				const FVector Spot = Base + Fwd * (500.f + k * 190.f) + Right * ((c - 3.5f) * 150.f);
				FVector Ground = Spot - FVector(0.f, 0.f, 90.f);
				if (Director)
				{
					Director->FindGround(Spot, Ground);
				}
				ADHLootContainer* C = ADHLootContainer::SpawnContainer(GetWorld(), Kinds[k], FTransform(Face, Ground + FVector(0.f, 0.f, ADHLootContainer::HalfHeight(Kinds[k]) + 1.f)), c % 4);
				if (C && c >= 4)
				{
					C->TakeAll();
				}
			}
		}
		Char->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		Char->GetCharacterMovement()->StopMovementImmediately();
		const FVector Eye = Base + Fwd * 150.f + FVector(0.f, 0.f, 520.f);
		Char->TeleportTo(Eye, Char->GetActorRotation(), false, true);
		ClientSetRotation((Base + Fwd * 900.f - FVector(0.f, 0.f, 150.f) - Eye).Rotation());
	}
	if (Director && Parts.Contains(TEXT("brawl")))
	{
		// bandits 20 m ahead, infected 7 m beyond them: they fight each other
		Director->SpawnBandits(Char->GetActorLocation() + Fwd * 2000.f, 3, Char->GetActorLocation() + Fwd * 2700.f);
		for (int32 i = 0; i < 5; ++i)
		{
			FVector Ground;
			if (Director->FindGround(Char->GetActorLocation() + Fwd * 2700.f + Right * (i - 2) * 160.f, Ground))
			{
				Director->SpawnZombie(Ground, false, EDHZombieType::Shambler);
			}
		}
	}
	// "starve": no food left and water at 12 (the warnings in the feed and on the bars)
	if (Parts.Contains(TEXT("starve")))
	{
		Char->Survival->Hunger = 0.f;
		Char->Survival->Thirst = 12.f;
	}
	// "dying": 3 HP and bleeding (bleeds out in a few seconds); "diebrute" (with "live"): 5 HP, a Brute 2.5 m ahead
	if (Parts.Contains(TEXT("dying")) || Parts.Contains(TEXT("diebrute")))
	{
		Char->Survival->Health = Parts.Contains(TEXT("dying")) ? 3.f : 5.f;
		Char->Survival->Armor = 0.f;
		Char->Survival->bBleeding = Parts.Contains(TEXT("dying"));
		FVector Ground;
		if (Director && Parts.Contains(TEXT("diebrute")) && Director->FindGround(Char->GetActorLocation() + Fwd * 250.f, Ground))
		{
			if (ADHZombie* Z = Director->SpawnZombie(Ground, false, EDHZombieType::Brute))
			{
				Z->SetActorRotation(FRotator(0.f, (-Fwd).Rotation().Yaw, 0.f));
			}
		}
	}
	if (Parts.Contains(TEXT("aimnpc")))
	{
		// keeps looking at the nearest living NPC (with "fire": hunting it)
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, [this, Char]()
		{
			if (!IsValid(Char)) return;
			const ADHNPC* Best = nullptr;
			float BestD = FMath::Square(5000.f);
			for (TActorIterator<ADHNPC> It(GetWorld()); It; ++It)
			{
				const float D = FVector::DistSquared(It->GetActorLocation(), Char->GetActorLocation());
				if (!It->bDead && D < BestD)
				{
					BestD = D;
					Best = *It;
				}
			}
			if (Best)
			{
				ClientSetRotation((Best->BodyBox->GetComponentLocation() - Char->GetPawnViewLocation()).Rotation());
			}
		}, 0.1f, true, 0.3f);
	}
	if (Parts.Contains(TEXT("aimzed")))
	{
		// keeps looking at the chest of the nearest living infected (with "fire": shooting it)
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, [this, Char]()
		{
			if (!IsValid(Char)) return;
			const ADHZombie* Best = nullptr;
			float BestD = FMath::Square(5000.f);
			for (TActorIterator<ADHZombie> It(GetWorld()); It; ++It)
			{
				const float D = FVector::DistSquared(It->GetActorLocation(), Char->GetActorLocation());
				if (!It->bDead && D < BestD)
				{
					BestD = D;
					Best = *It;
				}
			}
			if (Best)
			{
				ClientSetRotation((Best->BodyMesh->GetComponentLocation() - Char->GetPawnViewLocation()).Rotation());
			}
		}, 0.1f, true, 0.3f);
	}
	if (Parts.Contains(TEXT("killhorde")))
	{
		// every infected dies from the player's hand, twice a second for a minute: the horde is cleared, dawn comes early
		TSharedRef<int32> Rounds = MakeShared<int32>(0);
		TSharedRef<FTimerHandle> Handle = MakeShared<FTimerHandle>();
		GetWorldTimerManager().SetTimer(*Handle, [this, Char, Rounds, Handle]()
		{
			if (!IsValid(Char) || ++(*Rounds) > 120)
			{
				GetWorldTimerManager().ClearTimer(*Handle);
				return;
			}
			TArray<ADHZombie*> Victims;
			for (TActorIterator<ADHZombie> It(GetWorld()); It; ++It)
			{
				if (!It->bDead)
				{
					Victims.Add(*It);
				}
			}
			for (ADHZombie* Z : Victims)
			{
				UGameplayStatics::ApplyPointDamage(Z, 100000.f, Char->GetActorForwardVector(), FHitResult(), this, Char, nullptr);
			}
		}, 0.5f, true, 0.5f);
	}
	if (Parts.Contains(TEXT("killnpcs")))
	{
		// every NPC around dies from the player's hand after 1.5 s (ragdolls, loot bags and rewards)
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, [this, Char]()
		{
			if (!IsValid(Char)) return;
			TArray<ADHNPC*> Victims;
			for (TActorIterator<ADHNPC> It(GetWorld()); It; ++It)
			{
				if (!It->bDead && FVector::Dist(It->GetActorLocation(), Char->GetActorLocation()) < 4000.f)
				{
					Victims.Add(*It);
				}
			}
			for (ADHNPC* N : Victims)
			{
				UGameplayStatics::ApplyPointDamage(N, 500.f, Char->GetActorForwardVector(), FHitResult(), this, Char, nullptr);
			}
		}, 1.5f, false);
	}
	// "mates": other survivors 4 m ahead facing you, one per weapon family (third-person body and gun);
	// "mateads": the same, aiming; "matefire": aiming and shooting
	const bool bMateFire = Parts.Contains(TEXT("matefire"));
	if ((Parts.Contains(TEXT("mates")) || Parts.Contains(TEXT("mateads")) || bMateFire) && Director)
	{
		const EDHWeaponId Kinds[] = { EDHWeaponId::Rifle, EDHWeaponId::Pistol, EDHWeaponId::AK, EDHWeaponId::M4A4, EDHWeaponId::Shotgun, EDHWeaponId::P90 };
		for (int32 i = 0; i < UE_ARRAY_COUNT(Kinds); ++i)
		{
			FVector Ground;
			if (!Director->FindGround(Char->GetActorLocation() + Fwd * 420.f + Right * (i - 2.5f) * 110.f, Ground))
			{
				continue;
			}
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			// "mates" stand side on (to check the guns), the others face you
			const float Face = Parts.Contains(TEXT("mates")) ? Right.Rotation().Yaw : (-Fwd).Rotation().Yaw;
			ADHCharacter* Mate = GetWorld()->SpawnActor<ADHCharacter>(Char->GetClass(), Ground + FVector(0.f, 0.f, 96.f), FRotator(0.f, Face, 0.f), SP);
			if (!Mate)
			{
				continue;
			}
			Mate->Slots[0] = Kinds[i];
			Mate->ActiveSlot = 0;
			Mate->OnRep_Weapons_Public();
			Mate->bAiming = !Parts.Contains(TEXT("mates"));
			if (bMateFire)
			{
				TWeakObjectPtr<ADHCharacter> Weak(Mate);
				FTimerHandle Shots;
				GetWorldTimerManager().SetTimer(Shots, [Weak]()
				{
					if (ADHCharacter* M = Weak.Get())
					{
						const FVector From = M->GetActorLocation() + FVector(0.f, 0.f, 50.f);
						M->TestFireFX(From, From + M->GetActorForwardVector() * 3000.f);
					}
				}, 0.6f, true, 0.5f);
			}
		}
	}
	// "boom": a frag going off 7 m ahead without damage (scorch mark, blast effect)
	if (Parts.Contains(TEXT("lootnear")))
	{
		// loot the five nearest containers (save test: they stay empty after continuing)
		TArray<ADHLootContainer*> Near;
		for (TActorIterator<ADHLootContainer> It(GetWorld()); It; ++It)
		{
			if (!It->bEmpty && It->Kind != EDHContainer::Bag && It->Kind != EDHContainer::Airdrop)
			{
				Near.Add(*It);
			}
		}
		const FVector From = Char->GetActorLocation();
		Near.Sort([From](const ADHLootContainer& A, const ADHLootContainer& B) { return FVector::DistSquared(A.GetActorLocation(), From) < FVector::DistSquared(B.GetActorLocation(), From); });
		for (int32 i = 0; i < FMath::Min(5, Near.Num()); ++i)
		{
			Near[i]->LootBy(Char);
			UE_LOG(LogTemp, Log, TEXT("DHTest looted %s at %s"), *Near[i]->GetLabel(), *Near[i]->GetActorLocation().ToCompactString());
		}
	}
	if (Parts.Contains(TEXT("loadingscreen")) && GEngine && GEngine->GameViewport)
	{
		// the loading screen, shown in the game viewport so a screenshot can catch it
		GEngine->GameViewport->AddViewportWidgetContent(DHLoading::MakeScreen(), 200);
	}
	if (Parts.Contains(TEXT("mainmenu")))
	{
		OpenMenu(EDHMenuPage::Main);
	}
	if (Parts.Contains(TEXT("pausemenu")))
	{
		OpenMenu(EDHMenuPage::Pause);
	}
	// "autotrig": auto-fire on for this run (not saved) from 0.5 s on; the log says how many rounds it used in the
	// next 3 s (the test kit arrives just after the spec; "zoo,near,turn7,tilt4" puts an infected under the crosshair)
	if (Parts.Contains(TEXT("autotrig")))
	{
		TWeakObjectPtr<ADHCharacter> WeakChar = Char;
		TSharedRef<int32> Ammo0 = MakeShared<int32>(0);
		FTimerHandle Start, End;
		GetWorldTimerManager().SetTimer(Start, FTimerDelegate::CreateWeakLambda(this, [WeakChar, Ammo0]()
		{
			if (WeakChar.IsValid())
			{
				*Ammo0 = WeakChar->CurrentMag(); // the magazine only: a kill may drop ammo that is picked up at once
				WeakChar->bTouchAutoFire = true;
			}
		}), 0.5f, false);
		GetWorldTimerManager().SetTimer(End, FTimerDelegate::CreateWeakLambda(this, [WeakChar, Ammo0]()
		{
			if (WeakChar.IsValid())
			{
				UE_LOG(LogTemp, Log, TEXT("DHTest autotrig: %d rounds used in 3 s (magazine %d -> %d)"), *Ammo0 - WeakChar->CurrentMag(), *Ammo0, WeakChar->CurrentMag());
			}
		}), 3.5f, false);
	}
	// "duallook" (with -touch): one finger holds FIRE and drags it, another swipes across the screen, for a second;
	// the log says how far the view turned and how many shots went off
	if (Parts.Contains(TEXT("duallook")))
	{
		ADHHUD* TestHUD = Cast<ADHHUD>(GetHUD());
		FVector2D FireAt;
		int32 VX = 0, VY = 0;
		GetViewportSize(VX, VY);
		if (TestHUD && TestHUD->FindTouchButton(TEXT("Fire"), FireAt))
		{
			const FVector2D SwipeAt(VX * 0.55f, VY * 0.35f);
			const float Yaw0 = GetControlRotation().Yaw;
			TSharedRef<int32> LastMag = MakeShared<int32>(Char->CurrentMag());
			TSharedRef<int32> Shots = MakeShared<int32>(0);
			OnTouchPressed(ETouchIndex::Touch1, FVector(FireAt, 0.f));
			OnTouchPressed(ETouchIndex::Touch2, FVector(SwipeAt, 0.f));
			TSharedRef<int32> Step = MakeShared<int32>(0);
			TSharedRef<FTimerHandle> Handle = MakeShared<FTimerHandle>();
			TWeakObjectPtr<ADHCharacter> WeakChar = Char;
			GetWorldTimerManager().SetTimer(*Handle, FTimerDelegate::CreateWeakLambda(this, [this, Step, Handle, FireAt, SwipeAt, Yaw0, LastMag, Shots, WeakChar]()
			{
				++*Step;
				const int32 Mag = WeakChar.IsValid() ? WeakChar->CurrentMag() : 0;
				*Shots += FMath::Max(0, *LastMag - Mag);
				*LastMag = Mag;
				OnTouchMoved(ETouchIndex::Touch2, FVector(SwipeAt + FVector2D(8.f * *Step, 0.f), 0.f));
				OnTouchMoved(ETouchIndex::Touch1, FVector(FireAt + FVector2D(4.f * *Step, 0.f), 0.f));
				if (*Step >= 20)
				{
					GetWorldTimerManager().ClearTimer(*Handle);
					UE_LOG(LogTemp, Log, TEXT("DHTest duallook: view turned %.1f deg while firing (%d shots), %d look fingers"),
						FRotator::NormalizeAxis(GetControlRotation().Yaw - Yaw0), *Shots, LookFingers.Num());
					OnTouchReleased(ETouchIndex::Touch1, FVector(FireAt, 0.f));
					OnTouchReleased(ETouchIndex::Touch2, FVector(SwipeAt, 0.f));
				}
			}), 0.05f, true);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("DHTest duallook: no FIRE button (run with -touch)"));
		}
	}
	if (Parts.Contains(TEXT("savenow")))
	{
		// solo save test (needs -DHSaveTest, test runs never save otherwise)
		if (ADHGameMode* GM = GetWorld()->GetAuthGameMode<ADHGameMode>())
		{
			GM->SaveRun();
		}
	}
	if (Parts.Contains(TEXT("boom")) && Director)
	{
		FVector Ground;
		if (Director->FindGround(Char->GetActorLocation() + Fwd * 700.f, Ground))
		{
			ADHExplosion::Explode(GetWorld(), Ground + FVector(0.f, 0.f, 10.f), 520.f, 0.f, this, Char, EDHBlast::Frag, 0.f, false);
		}
	}
	const bool bGoreFly = Parts.Contains(TEXT("gorefly"));
	const bool bDummies = Parts.Contains(TEXT("dummies")); // the same row left whole, to shoot at
	if ((bGoreFly || bDummies || Parts.Contains(TEXT("gore"))) && Director)
	{
		// six infected in a row, cut up differently: whole, forearm, arm, head, hand + foot, blown apart.
		// gore: right away (pieces on the ground); gorefly: just before the screenshot (pieces in the air)
		TArray<TWeakObjectPtr<ADHZombie>> Row;
		const bool bNear = Parts.Contains(TEXT("near"));
		const bool bClose = Parts.Contains(TEXT("close")); // within arm's reach, for melee
		for (int32 i = 0; i < 6; ++i)
		{
			FVector Ground;
			if (Director->FindGround(Char->GetActorLocation() + Fwd * (bClose ? 150.f : bNear ? 330.f : 480.f) + Right * (i - 2.5f) * (bNear || bClose ? 95.f : 135.f), Ground))
			{
				if (ADHZombie* Z = Director->SpawnZombie(Ground, false, EDHZombieType::Shambler))
				{
					Z->SetActorRotation(FRotator(0.f, (-Fwd).Rotation().Yaw, 0.f));
					Z->CustomTimeDilation = Parts.Contains(TEXT("live")) ? 1.f : 0.f;
					Row.Add(Z);
				}
			}
		}
		TWeakObjectPtr<ADHCharacter> WeakChar = Char;
		FTimerHandle Handle;
		if (!bDummies) GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [Row, WeakChar, Fwd]()
		{
			const FVector Push = Fwd * 350.f + FVector(0.f, 0.f, 320.f);
			auto At = [&Row](int32 i) { return Row.IsValidIndex(i) ? Row[i].Get() : nullptr; };
			if (ADHZombie* Z = At(1)) Z->Sever(EDHLimb::ForeArmL, Push);
			if (ADHZombie* Z = At(2)) Z->Sever(EDHLimb::ArmR, Push);
			if (ADHZombie* Z = At(3)) Z->Sever(EDHLimb::Head, Push + FVector(0.f, 0.f, 200.f));
			if (ADHZombie* Z = At(4)) { Z->Sever(EDHLimb::HandL, Push); Z->Sever(EDHLimb::FootR, Push); }
			if (ADHZombie* Z = At(5)) Z->CustomTimeDilation = 1.f; // the ragdoll needs time to fall
			if (ADHZombie* Z = At(5)) UGameplayStatics::ApplyDamage(Z, 99999.f, nullptr, WeakChar.Get(), UDHBlastDamage::StaticClass());
			for (int32 i = 0; i < Row.Num(); ++i)
			{
				if (ADHZombie* Z = At(i))
				{
					UE_LOG(LogTemp, Log, TEXT("DHTest gore: %d gore=%d severed=0x%x"), i, Z->IsGore() ? 1 : 0, (int32)Z->Severed);
				}
			}
		}), bGoreFly ? 5.1f : 1.f, false);
	}
	if (Parts.Contains(TEXT("deploy")))
	{
		// a turret 5 m ahead, a claymore beside it, a few barrels further on
		Char->Inventory->Add(EDHItem::Claymore, 3);
		Char->Inventory->Add(EDHItem::Turret, 2);
		auto Place = [&](EDHBuildPiece Piece, const FVector& XY, float Yaw)
		{
			FHitResult Hit;
			if (!GetWorld()->LineTraceSingleByChannel(Hit, XY + FVector(0.f, 0.f, 300.f), XY - FVector(0.f, 0.f, 600.f), ECC_Visibility))
			{
				return;
			}
			const FDHBuildDef& Def = DHData::GetBuild(Piece);
			const FTransform Xform(FRotator(0.f, Yaw, 0.f), Hit.ImpactPoint + FVector(0.f, 0.f, Def.Size.Z * 0.5f));
			if (ADHBuildable* B = GetWorld()->SpawnActorDeferred<ADHBuildable>(ADHBuildable::StaticClass(), Xform, Char, Char, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				B->Piece = Piece;
				B->FinishSpawning(Xform);
			}
		};
		const float Yaw = Fwd.Rotation().Yaw;
		Place(EDHBuildPiece::Turret, Char->GetActorLocation() + Fwd * 450.f, Yaw);
		Place(EDHBuildPiece::Claymore, Char->GetActorLocation() + Fwd * 350.f + Right * 160.f, Yaw);
		for (int32 i = 0; i < 2; ++i)
		{
			ADHBarrel::Spawn(GetWorld(), Char->GetActorLocation() + Fwd * (900.f + 90.f * i) - Right * (180.f - 80.f * i) + FVector(0.f, 0.f, -35.f), 0.f);
		}
	}
	if (Parts.Contains(TEXT("base")))
	{
		// a whole base 3 to 10 m ahead: structure, campfire, chest, bed, power, farm, traps
		UDHInventoryComponent* Inv = Char->Inventory;
		Inv->Add(EDHItem::Wood, 60);
		Inv->Add(EDHItem::Scrap, 60);
		Inv->Add(EDHItem::Electronics, 20);
		Inv->Add(EDHItem::Cloth, 10);
		Inv->Add(EDHItem::Fuel, 6);
		Inv->Add(EDHItem::RawMeat, 3);
		const float Yaw = Fwd.Rotation().Yaw;
		auto Place = [&](EDHBuildPiece Piece, float F, float R, float YawOffset) -> ADHBuildable*
		{
			const FVector XY = Char->GetActorLocation() + Fwd * F + Right * R;
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(DHTestBase), false, Char);
			if (!GetWorld()->LineTraceSingleByChannel(Hit, XY + FVector(0.f, 0.f, 300.f), XY - FVector(0.f, 0.f, 600.f), ECC_Visibility, Q))
			{
				return nullptr;
			}
			const FDHBuildDef& Def = DHData::GetBuild(Piece);
			const FTransform Xform(FRotator(0.f, Yaw + YawOffset, 0.f), Hit.ImpactPoint + FVector(0.f, 0.f, Def.Size.Z * 0.5f));
			if (Piece == EDHBuildPiece::Workbench)
			{
				if (ADHWorkbench* Bench = ADHWorkbench::Spawn(GetWorld(), FTransform(Xform.GetRotation(), Hit.ImpactPoint)))
				{
					Bench->bPlayerBuilt = true;
				}
				return nullptr;
			}
			ADHBuildable* B = GetWorld()->SpawnActorDeferred<ADHBuildable>(ADHBuildable::StaticClass(), Xform, Char, Char, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (B)
			{
				B->Piece = Piece;
				B->FinishSpawning(Xform);
			}
			return B;
		};
		// structure: a wall line with a door and a window, stairs at the side
		Place(EDHBuildPiece::WoodWall, 1000.f, -700.f, 90.f);
		Place(EDHBuildPiece::StoneWall, 1000.f, -350.f, 90.f);
		ADHBuildable* Door = Place(EDHBuildPiece::Door, 1000.f, 0.f, 90.f);
		Place(EDHBuildPiece::WindowWall, 1000.f, 350.f, 90.f);
		Place(EDHBuildPiece::MetalWall, 1000.f, 700.f, 90.f);
		if (ADHBuildable* St = Place(EDHBuildPiece::Stairs, 800.f, -1100.f, 0.f))
		{
			UE_LOG(LogTemp, Log, TEXT("DHTest base: stairs at %s"), *St->GetActorLocation().ToString());
		}
		Place(EDHBuildPiece::Floor, 1350.f, -350.f, 0.f);
		// living: bed, campfire, chest, rain barrel, workbench
		if (ADHBuildable* Bed = Place(EDHBuildPiece::Bed, 650.f, -470.f, 90.f)) Bed->Use(Char);
		if (ADHBuildable* Fire = Place(EDHBuildPiece::Campfire, 640.f, -160.f, 0.f)) Fire->Use(Char);
		if (ADHBuildable* Chest = Place(EDHBuildPiece::Chest, 650.f, 140.f, 90.f))
		{
			Chest->StashAdd(EDHItem::Food, 4);
			Chest->StashAdd(EDHItem::AmmoRifle, 90);
			Chest->StashAdd(EDHItem::Medkit, 1);
		}
		if (ADHBuildable* Barrel = Place(EDHBuildPiece::WaterBarrel, 660.f, 380.f, 0.f)) Barrel->Store = 5.f;
		Place(EDHBuildPiece::Workbench, 820.f, 520.f, 90.f);
		// power: generator, battery, solar, turbine, two lamps
		if (ADHBuildable* Gen = Place(EDHBuildPiece::Generator, 380.f, 260.f, -90.f)) Gen->Use(Char);
		Place(EDHBuildPiece::Battery, 380.f, 430.f, 0.f);
		Place(EDHBuildPiece::SolarPanel, 520.f, 620.f, 180.f);
		Place(EDHBuildPiece::WindTurbine, 780.f, 760.f, 180.f);
		Place(EDHBuildPiece::Lamp, 500.f, -320.f, 0.f);
		Place(EDHBuildPiece::Lamp, 500.f, 300.f, 0.f);
		// farm: a ripe small planter, a big one with four crops at four stages, a sprinkler
		Inv->Add(EDHItem::SeedBerry, 1);
		if (ADHBuildable* Small = Place(EDHBuildPiece::Planter, 380.f, -520.f, 0.f))
		{
			Small->Use(Char);
			Small->DebugGrow(1.f);
		}
		Inv->Add(EDHItem::SeedCorn, 1);
		Inv->Add(EDHItem::SeedTomato, 1);
		Inv->Add(EDHItem::SeedPotato, 1);
		Inv->Add(EDHItem::SeedBerry, 1);
		if (ADHBuildable* Big = Place(EDHBuildPiece::BigPlanter, 400.f, -170.f, 0.f))
		{
			Big->Use(Char);
			Big->DebugGrow(0.f);
		}
		Place(EDHBuildPiece::Sprinkler, 300.f, 20.f, 0.f);
		// traps out on the flank
		Place(EDHBuildPiece::ShockFence, 450.f, 1100.f, 0.f);
		Place(EDHBuildPiece::Flamethrower, 300.f, 900.f, 0.f);
		if (Door && Parts.Contains(TEXT("open")))
		{
			Door->Use(Char);
		}
		Inv->Add(EDHItem::SeedCorn, 3);
		Inv->Add(EDHItem::SeedTomato, 2);
		if (Parts.Contains(TEXT("basetest")) && Director)
		{
			// a frozen infected in front of the flame trap and one against the shock fence; then the log says
			// who died, what the grids make and store, and whether the door blocks closed and lets through open
			TArray<TWeakObjectPtr<ADHZombie>> Victims;
			for (const FVector2D& FR : { FVector2D(520.f, 900.f), FVector2D(450.f, 1170.f) })
			{
				FVector Ground;
				if (Director->FindGround(Char->GetActorLocation() + Fwd * FR.X + Right * FR.Y, Ground))
				{
					if (ADHZombie* Z = Director->SpawnZombie(Ground, false, EDHZombieType::Shambler))
					{
						Z->CustomTimeDilation = 0.f;
						Victims.Add(Z);
					}
				}
			}
			TWeakObjectPtr<ADHBuildable> WDoor = Door;
			const FVector DoorA = Char->GetActorLocation() + Fwd * 880.f + FVector(0.f, 0.f, 40.f);
			const FVector DoorB = Char->GetActorLocation() + Fwd * 1120.f + FVector(0.f, 0.f, 40.f);
			auto DoorBlocked = [this, DoorA, DoorB]()
			{
				FHitResult Hit;
				return GetWorld()->SweepSingleByChannel(Hit, DoorA, DoorB, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(25.f)) && Cast<ADHBuildable>(Hit.GetActor()) != nullptr;
			};
			UE_LOG(LogTemp, Log, TEXT("DHTest base: door closed blocks=%d"), DoorBlocked() ? 1 : 0);
			if (WDoor.IsValid())
			{
				WDoor->Use(Char);
			}
			FTimerHandle Handle;
			GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, Victims, DoorBlocked]()
			{
				UE_LOG(LogTemp, Log, TEXT("DHTest base: door open blocks=%d"), DoorBlocked() ? 1 : 0);
				for (int32 i = 0; i < Victims.Num(); ++i)
				{
					const ADHZombie* Z = Victims[i].Get();
					UE_LOG(LogTemp, Log, TEXT("DHTest base: victim %d %s"), i, !Z ? TEXT("gone") : Z->bDead ? TEXT("dead") : *FString::Printf(TEXT("alive %.0f%%"), Z->GetHealthPct() * 100.f));
				}
				for (TActorIterator<ADHBuildable> It(GetWorld()); It; ++It)
				{
					if (It->IsPowerPiece() || It->IsPlanter() || It->Piece == EDHBuildPiece::Campfire || It->Piece == EDHBuildPiece::WaterBarrel)
					{
						UE_LOG(LogTemp, Log, TEXT("DHTest base: %s on=%d powered=%d store=%.0f | %s"), DHData::GetBuild(It->Piece).Name, It->bOn ? 1 : 0, It->bPowered ? 1 : 0, It->Store, *It->GetInfoLine());
					}
				}
			}), 5.f, false);
		}
	}
	if (Parts.Contains(TEXT("wallhit")) && Director)
	{
		// a stone wall 20 m behind you that keeps taking hits for 30 s (the horde's "under attack" marker)
		FVector Ground;
		if (Director->FindGround(Char->GetActorLocation() - Fwd * 2000.f + Right * 600.f, Ground))
		{
			const FDHBuildDef& Def = DHData::GetBuild(EDHBuildPiece::StoneWall);
			const FTransform Xform(FRotator(0.f, Fwd.Rotation().Yaw + 90.f, 0.f), Ground - FVector(0.f, 0.f, 100.f) + FVector(0.f, 0.f, Def.Size.Z * 0.5f));
			if (ADHBuildable* Wall = GetWorld()->SpawnActorDeferred<ADHBuildable>(ADHBuildable::StaticClass(), Xform, Char, Char, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				Wall->Piece = EDHBuildPiece::StoneWall;
				Wall->FinishSpawning(Xform);
				TWeakObjectPtr<ADHBuildable> WeakWall(Wall);
				FTimerHandle HitTimer;
				GetWorldTimerManager().SetTimer(HitTimer, [WeakWall]()
				{
					if (WeakWall.IsValid())
					{
						UGameplayStatics::ApplyDamage(WeakWall.Get(), 4.f, nullptr, nullptr, UDamageType::StaticClass());
					}
				}, 0.4f, true);
			}
		}
	}
	if (Parts.Contains(TEXT("airdrop")))
	{
		FVector Ground;
		if (Director && Director->FindGround(Char->GetActorLocation() + Fwd * 1200.f, Ground))
		{
			ADHAirdrop::Drop(GetWorld(), Ground);
		}
	}
	if (bKeepKit)
	{
		Char->ForceNetUpdate();
		GetWorldTimerManager().ClearTimer(CheatTimer);
		return;
	}
	Char->Inventory->Add(EDHItem::AmmoRifle, 120);
	Char->Inventory->Add(EDHItem::AmmoPistol, 120);
	Char->Inventory->Add(EDHItem::AmmoShotgun, 40);
	Char->Inventory->Add(EDHItem::AmmoSniper, 40);
	Char->Inventory->Add(EDHItem::AmmoSMG, 120);
	Char->Inventory->Add(EDHItem::Ammo40mm, 6);
	// a weapon named in a later step of a sequence (both slots taken by then) replaces the second one instead of
	// going into the bag
	const bool bNamedWeapon = Weapon != EDHWeaponId::Rifle || Parts.Contains(TEXT("rifle"));
	if (bNamedWeapon && Char->Slots[0] != Weapon && Char->Slots[1] != Weapon && Char->Slots[0] != EDHWeaponId::None && Char->Slots[1] != EDHWeaponId::None)
	{
		Char->Slots[1] = EDHWeaponId::None;
	}
	Char->ReceiveWeapon(Weapon);
	// "mag0": the test weapon comes with an empty magazine (the reserve stays)
	const bool bEmptyMag = Parts.Contains(TEXT("mag0"));
	for (int32 i = 0; i < 2; ++i)
	{
		if (Char->Slots[i] == Weapon)
		{
			Char->Mods[i] = Mods;
			Char->MagAmmo[i] = bEmptyMag ? 0 : DHData::ApplyMods(DHData::GetWeapon(Weapon), Mods).MagSize;
			Char->ActiveSlot = i;
		}
	}
	Char->ForceNetUpdate();
	if (bZoo || bGoreFly || bDummies || Parts.Contains(TEXT("gore")) || Parts.Contains(TEXT("live")) || Parts.Contains(TEXT("roamers")) || Parts.Contains(TEXT("basetest")) || ADHGameState::IsWaves(this) || ADHGameState::IsCampaign(this))
	{
		// an earlier step's clean-up must not take this step's infected away
		GetWorldTimerManager().ClearTimer(CheatTimer);
		return;
	}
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

#if !UE_BUILD_SHIPPING
static int32 GSeqResume = 0;
#endif

void ADHPlayerController::RunSeqStep()
{
#if !UE_BUILD_SHIPPING
	SeqIndex = FMath::Max(SeqIndex, GSeqResume);
	if (SeqIndex >= SeqSteps.Num())
	{
		FPlatformMisc::RequestExit(false);
		return;
	}
	FString Spec, Name;
	if (!SeqSteps[SeqIndex].Split(TEXT(">"), &Spec, &Name))
	{
		Spec = SeqSteps[SeqIndex];
		Name = FString::Printf(TEXT("seq%d"), SeqIndex);
	}
	++SeqIndex;
	GSeqResume = SeqIndex;
	if (ACharacter* C = GetCharacter())
	{
		C->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
	// "res1224x924": the window changes size like a foldable switching screens (the start size is clamped by the desktop)
	TArray<FString> Tokens;
	Spec.ToLower().ParseIntoArray(Tokens, TEXT(","));
	for (const FString& Token : Tokens)
	{
		FString W, H;
		if (Token.StartsWith(TEXT("res")) && Token.Mid(3).Split(TEXT("x"), &W, &H) && W.IsNumeric() && H.IsNumeric())
		{
			ConsoleCommand(FString::Printf(TEXT("r.SetRes %sx%sw"), *W, *H));
		}
	}
	DHTest(Spec);
	FTimerHandle Shot;
	GetWorldTimerManager().SetTimer(Shot, [Name]()
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots") / (Name + TEXT(".png")), true, false);
	}, 5.5f, false);
	GetWorldTimerManager().SetTimer(SeqTimer, this, &ADHPlayerController::RunSeqStep, 7.f, false);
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
	if (Spec.Contains(TEXT("touchsim")))
	{
		// fake fingers through the normal touch path: swipe right on the right half, then hold FIRE for a second
		int32 VX = 0, VY = 0;
		GetViewportSize(VX, VY);
		const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0);
		const FTouchId Swipe(Device, ETouchIndex::Touch2), Trigger(Device, ETouchIndex::Touch3);
		const FVector2D Start(VX * 0.62f, VY * 0.3f);
		const float U = VY / 1080.f * FDHUserSettings::LayoutFit(VX, VY) * FDHUserSettings::Get().ButtonScale;
		const ADHHUD* TestHUD = Cast<ADHHUD>(GetHUD());
		const float Edge = TestHUD ? TestHUD->GetTouchRightInset() : 0.f;
		const FVector2D FireAt(VX - Edge - 250.f * U, VY - 300.f * U);
		const float Yaw0 = GetControlRotation().Yaw;
		const int32 Mag0 = Char->CurrentMag();
		InputTouch(Swipe, ETouchType::Began, Start, 1.f, FPlatformTime::Cycles64());
		for (int32 i = 1; i <= 12; ++i)
		{
			FTimerHandle H;
			GetWorldTimerManager().SetTimer(H, [this, Swipe, Start, i]() { InputTouch(Swipe, i < 12 ? ETouchType::Moved : ETouchType::Ended, Start + FVector2D(25.f * i, 0.f), 1.f, FPlatformTime::Cycles64()); }, 0.05f * i, false);
		}
		FTimerHandle H1, H2, H3;
		GetWorldTimerManager().SetTimer(H1, [this, Trigger, FireAt]() { InputTouch(Trigger, ETouchType::Began, FireAt, 1.f, FPlatformTime::Cycles64()); }, 1.2f, false);
		GetWorldTimerManager().SetTimer(H2, [this, Trigger, FireAt]() { InputTouch(Trigger, ETouchType::Ended, FireAt, 1.f, FPlatformTime::Cycles64()); }, 2.2f, false);
		GetWorldTimerManager().SetTimer(H3, [this, Char, Yaw0, Mag0]()
		{
			if (IsValid(Char))
			{
				PushMessage(FString::Printf(TEXT("touchsim: yaw %.0f -> %.0f, mag %d -> %d"), Yaw0, GetControlRotation().Yaw, Mag0, Char->CurrentMag()), FLinearColor(0.4f, 1.f, 1.f));
			}
		}, 2.6f, false);
	}
	if (Spec.Contains(TEXT("tapsim")))
	{
		// quick taps through the touch path, press and release in one frame (a phone at a low frame rate),
		// with the move stick pushed all the way forward so auto sprint is on
		int32 VX = 0, VY = 0;
		GetViewportSize(VX, VY);
		const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0);
		const float U = VY / 1080.f * FDHUserSettings::LayoutFit(VX, VY) * FDHUserSettings::Get().ButtonScale;
		const ADHHUD* TestHUD = Cast<ADHHUD>(GetHUD());
		const float Edge = TestHUD ? TestHUD->GetTouchRightInset() : 0.f;
		const FVector2D FireAt(VX - Edge - 250.f * U, VY - 300.f * U);
		const FVector2D JumpMiss(VX - Edge - 95.f * U - 60.f * 1.18f * U, VY - 150.f * U); // just left of JUMP
		const FVector2D CrouchAt(VX - Edge - 430.f * U, VY - 130.f * U);
		const FVector2D PauseRightEdge(VX - Edge - 60.f * U + 30.f * U, 60.f * U); // the right part of II
		UE_LOG(LogTemp, Log, TEXT("DHTest tapsim: viewport %dx%d, right edge inset %.0f px"), VX, VY, Edge);
		TWeakObjectPtr<ADHCharacter> WeakChar(Char);
		auto Tap = [this, Device](ETouchIndex::Type Finger, FVector2D At)
		{
			const FTouchId Id(Device, Finger);
			InputTouch(Id, ETouchType::Began, At, 1.f, FPlatformTime::Cycles64());
			InputTouch(Id, ETouchType::Ended, At, 1.f, FPlatformTime::Cycles64());
		};
		auto Report = [WeakChar](const TCHAR* Label)
		{
			if (ADHCharacter* C = WeakChar.Get())
			{
				UE_LOG(LogTemp, Log, TEXT("DHTest tapsim %s: mag %d sprint %d crouch %d falling %d"), Label, C->CurrentMag(), C->bSprinting ? 1 : 0,
					C->bIsCrouched ? 1 : 0, C->GetCharacterMovement()->IsFalling() ? 1 : 0);
			}
		};
		auto At = [this](float Time, TFunction<void()> Fn)
		{
			FTimerHandle H;
			GetWorldTimerManager().SetTimer(H, [Fn]() { Fn(); }, Time, false);
		};
		// the stick, as the on-screen joystick sends it: all the time, until 6 s
		for (int32 i = 0; i < 300; ++i)
		{
			const float Value = i < 299 ? 1.f : 0.f;
			At(0.02f * (i + 1), [this, Device, Value]() { InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::Gamepad_LeftY, Value, 0.02f, 1, FPlatformTime::Cycles64())); });
		}
		At(1.0f, [Report]() { Report(TEXT("stick forward")); });
		At(1.1f, [Tap, FireAt]() { Tap(ETouchIndex::Touch3, FireAt); });
		At(1.6f, [Report]() { Report(TEXT("after a quick FIRE tap")); });
		At(2.6f, [Report]() { Report(TEXT("1 s later")); });
		At(2.7f, [Tap, CrouchAt]() { Tap(ETouchIndex::Touch3, CrouchAt); });
		At(3.6f, [Report]() { Report(TEXT("0.9 s after CROUCH")); });
		At(3.7f, [Tap, CrouchAt]() { Tap(ETouchIndex::Touch3, CrouchAt); });
		At(4.6f, [Report]() { Report(TEXT("0.9 s after standing up")); });
		At(4.8f, [Tap, JumpMiss]() { Tap(ETouchIndex::Touch3, JumpMiss); });
		At(4.95f, [Report]() { Report(TEXT("just after a near miss on JUMP")); });
		// last: II opens the pause menu, which stops game time, so the check runs on real time and closes it again
		At(5.3f, [this, Tap, PauseRightEdge]()
		{
			Tap(ETouchIndex::Touch3, PauseRightEdge);
			TWeakObjectPtr<ADHPlayerController> WeakPC(this);
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakPC](float)
			{
				if (ADHPlayerController* PC = WeakPC.Get())
				{
					UE_LOG(LogTemp, Log, TEXT("DHTest tapsim pause menu open after tapping II: %d"), PC->Menu.IsValid() ? 1 : 0);
					PC->CloseMenu();
				}
				return false;
			}), 0.4f);
		});
	}
	// touch layout editor: "btnedit" opens it from the settings, "btndrag" moves FIRE up and left with a finger, the
	// stick up and right, and makes FIRE two steps smaller; "btndone" taps DONE and closes the menu
	if (Spec.Contains(TEXT("btnedit")))
	{
		OpenMenu(EDHMenuPage::Settings);
		BeginTouchLayoutEdit();
	}
	if (Spec.Contains(TEXT("btndrag")) && bLayoutEditing)
	{
		if (ADHHUD* TestHUD = Cast<ADHHUD>(GetHUD()))
		{
			const FVector2D Size = TestHUD->GetLastCanvasSize();
			const float U = TestHUD->GetTouchUnit();
			const float Right = TestHUD->GetTouchRightInset();
			auto Drag = [TestHUD, Size, U, Right](FName Action, const FVector2D& By)
			{
				float R = 0.f;
				const FVector2D From = ADHHUD::PlaceTouchButton(Action, Size.X, Size.Y, U, Right, R) + FVector2D(R * 0.3f, 0.f);
				TestHUD->LayoutTouch(3, ETouchType::Began, From);
				for (int32 i = 1; i <= 10; ++i)
				{
					TestHUD->LayoutTouch(3, ETouchType::Moved, From + By * U * (i / 10.f));
				}
				TestHUD->LayoutTouch(3, ETouchType::Ended, From + By * U);
			};
			Drag(TEXT("Stick"), FVector2D(120.f, -140.f));
			Drag(TEXT("Fire"), FVector2D(-160.f, -120.f));
			// the "-" button: left end of the toolbar, tapped twice
			const float S = U / FDHUserSettings::Get().ButtonScale;
			const float Total = (90.f + 250.f + 90.f + 210.f + 200.f) * S + 4.f * 12.f * S;
			const FVector2D Minus((Size.X - Total) * 0.5f + 45.f * S, 14.f * S + 90.f * S + 33.f * S);
			TestHUD->LayoutTouch(4, ETouchType::Began, Minus);
			TestHUD->LayoutTouch(4, ETouchType::Ended, Minus);
			TestHUD->LayoutTouch(4, ETouchType::Began, Minus);
			TestHUD->LayoutTouch(4, ETouchType::Ended, Minus);
			const FVector3f Fire = FDHUserSettings::Get().GetTouchLayout(TEXT("Fire"));
			const FVector3f Stick = FDHUserSettings::Get().GetTouchLayout(TEXT("Stick"));
			UE_LOG(LogTemp, Log, TEXT("DHTest btndrag: FIRE %.0f %.0f size %.2f, stick %.0f %.0f size %.2f"), Fire.X, Fire.Y, Fire.Z, Stick.X, Stick.Y, Stick.Z);
		}
	}
	if (Spec.Contains(TEXT("btndone")))
	{
		EndTouchLayoutEdit();
		CloseMenu();
	}
	if (Spec.Contains(TEXT("shop")))
	{
		OpenMenu(EDHMenuPage::Shop);
	}
	if (Spec.Contains(TEXT("invscreen")))
	{
		Char->OpenScreen(ADHCharacter::EDHScreen::Inventory);
	}
	if (Spec.Contains(TEXT("mapscreen")))
	{
		Char->OpenScreen(ADHCharacter::EDHScreen::Map);
	}
	if (Spec.Contains(TEXT("craftscreen")))
	{
		Char->OpenScreen(ADHCharacter::EDHScreen::Craft);
	}
	if (Spec.Contains(TEXT("chestscreen")))
	{
		ADHBuildable* Best = nullptr;
		for (TActorIterator<ADHBuildable> It(GetWorld()); It; ++It)
		{
			if (It->IsChest() && (!Best || FVector::DistSquared(It->GetActorLocation(), Char->GetActorLocation()) < FVector::DistSquared(Best->GetActorLocation(), Char->GetActorLocation())))
			{
				Best = *It;
			}
		}
		Char->OpenChestScreen(Best);
	}
	if (Spec.Contains(TEXT("closescreen")))
	{
		Char->CloseScreen();
	}
	if (Spec.Contains(TEXT("settings")))
	{
		OpenMenu(EDHMenuPage::Settings);
		int32 Scroll = 0;
		if (Menu.IsValid() && FParse::Value(*Spec, TEXT("scroll"), Scroll))
		{
			Menu->ScrollSettings((float)Scroll);
		}
	}
	if (Spec.Contains(TEXT("perks")))
	{
		OpenMenu(EDHMenuPage::Perks);
	}
	if (Spec.Contains(TEXT("kitpage")))
	{
		OpenMenu(EDHMenuPage::Kit);
	}
	if (Spec.Contains(TEXT("mappage")))
	{
		OpenMenu(EDHMenuPage::Maps);
	}
	if (Spec.Contains(TEXT("camppage")))
	{
		OpenMenu(EDHMenuPage::Campaign);
	}
	if (Spec.Contains(TEXT("statspage")))
	{
		OpenMenu(EDHMenuPage::Stats);
		int32 Scroll = 0;
		if (Menu.IsValid() && FParse::Value(*Spec, TEXT("scroll"), Scroll))
		{
			Menu->ScrollStats((float)Scroll);
		}
	}
	if (Spec.Contains(TEXT("gameover")))
	{
		OpenMenu(EDHMenuPage::GameOver);
	}
	if (Spec.Contains(TEXT("banner")))
	{
		ShowBanner(TEXT("NIGHT 3"), TEXT("The horde is coming - Spitters and Bloaters"), FLinearColor(1.f, 0.25f, 0.2f));
	}
	if (Spec.Contains(TEXT("nade")))
	{
		Char->ThrowGrenade();
	}
	// "throwmolotov", "throwflash", "throwsmoke": pick it and throw it at once. With a time ("throwmolotov54") it
	// leaves 5.4 s into the step instead, to catch it in flight (screenshots are taken at 5.5 s; this runs 1.5 s in)
	{
		const TPair<const TCHAR*, EDHItem> Throws[] = { { TEXT("throwmolotov"), EDHItem::Molotov }, { TEXT("throwflash"), EDHItem::Flashbang }, { TEXT("throwsmoke"), EDHItem::SmokeGrenade } };
		for (const TPair<const TCHAR*, EDHItem>& T : Throws)
		{
			if (!Spec.Contains(T.Key))
			{
				continue;
			}
			const EDHItem Item = T.Value;
			auto Throw = [Char, Item]()
			{
				if (IsValid(Char))
				{
					Char->SelectThrowable(Item);
					Char->ThrowGrenade();
				}
			};
			int32 ThrowAt = 0;
			if (FParse::Value(*Spec, T.Key, ThrowAt) && ThrowAt > 0)
			{
				FTimerHandle HT;
				GetWorldTimerManager().SetTimer(HT, Throw, FMath::Max(ThrowAt * 0.1f - 1.5f, 0.05f), false);
			}
			else
			{
				Throw();
			}
		}
	}
	// "meleehold3": the melee weapon in hand, the swing frozen 0.3 s in (lining up the grip)
	int32 HoldAt = 0;
	if (FParse::Value(*Spec, TEXT("meleehold"), HoldAt))
	{
		FTimerHandle HH;
		GetWorldTimerManager().SetTimer(HH, [Char, HoldAt]() { if (IsValid(Char)) Char->DebugMeleeHold(HoldAt * 0.1f); }, 1.f, false);
	}
	// "swing51": a melee swing 5.1 s into the step (screenshots are taken at 5.5 s; this runs 1.5 s in)
	int32 SwingAt = 0;
	if (FParse::Value(*Spec, TEXT("swing"), SwingAt) && SwingAt > 0)
	{
		FTimerHandle HS;
		GetWorldTimerManager().SetTimer(HS, [Char]()
		{
			if (IsValid(Char))
			{
				UE_LOG(LogTemp, Log, TEXT("DHTest swing with %s"), DHData::GetMelee(Char->GetMeleeItem()).Name);
				Char->MeleePressed();
			}
		}, FMath::Max(SwingAt * 0.1f - 1.5f, 0.05f), false);
	}
	if (Spec.Contains(TEXT("dusk")))
	{
		Char->ReadyPressed(); // day -> dusk: the horde's sides are announced
	}
	if (Spec.Contains(TEXT("night")))
	{
		// the real loop: ready -> dusk, ready again -> the horde
		Char->ReadyPressed();
		FTimerHandle H3;
		GetWorldTimerManager().SetTimer(H3, [Char]() { if (IsValid(Char)) Char->ReadyPressed(); }, 1.5f, false);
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
		Char->CloseScreen();
		Char->FireReleased();
		Char->AimReleased();
	}
	ReleaseTouches();
	if (bLayoutEditing)
	{
		EndTouchLayoutEdit(); // the app went to the background, or the screen changed: the menu comes back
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
	// single player: the world stops while a menu is open (not in a test sequence: its timer would stop too)
	if (GetNetMode() == NM_Standalone && SeqSteps.Num() == 0)
	{
		// give lighting / exposure a moment to settle on a fresh start, then freeze
		const bool bFresh = GetWorld()->GetTimeSeconds() < 2.f;
		FTimerHandle PauseTimer;
		GetWorldTimerManager().SetTimer(PauseTimer, [this]() { if (Menu.IsValid()) SetPause(true); }, bFresh ? 2.5f : 0.01f, false);
	}
	UpdateMenuMusic();
}

void ADHPlayerController::UpdateMenuMusic()
{
	if (!IsLocalController())
	{
		return;
	}
	const bool bWant = Menu.IsValid() && (Menu->IsOverMainMenu() || Menu->IsOverGameOver());
	const float Vol = FDHUserSettings::Get().MusicVolume;
	if (bWant && Vol > 0.01f)
	{
		if (!MenuMusicComp)
		{
			USoundBase* Music = GetDefault<UDHAssetSettings>()->MenuMusic.LoadSynchronous();
			MenuMusicComp = Music ? UGameplayStatics::CreateSound2D(this, Music, 1.f, 1.f, 0.f, nullptr, false, false) : nullptr;
			if (!MenuMusicComp)
			{
				return;
			}
			// plays on while the solo game is paused behind the menu
			MenuMusicComp->bIsUISound = true;
			MenuMusicComp->OnAudioFinishedNative.AddUObject(this, &ADHPlayerController::OnMenuMusicFinished);
		}
		MenuMusicComp->SetVolumeMultiplier(Vol);
		if (!MenuMusicComp->IsPlaying() || bMenuMusicFading)
		{
			bMenuMusicFading = false;
			MenuMusicComp->FadeIn(2.5f, 1.f);
		}
	}
	else if (MenuMusicComp && MenuMusicComp->IsPlaying() && !bMenuMusicFading)
	{
		bMenuMusicFading = true;
		MenuMusicComp->FadeOut(bWant ? 0.3f : 1.8f, 0.f);
	}
}

void ADHPlayerController::OnMenuMusicFinished(UAudioComponent* Comp)
{
	// the track ended (it may not loop) or a fade out finished
	bMenuMusicFading = false;
	if (Menu.IsValid())
	{
		UpdateMenuMusic();
	}
}

void ADHPlayerController::BeginTouchLayoutEdit()
{
	ADHHUD* DHHUD = Cast<ADHHUD>(GetHUD());
	if (!DHHUD || !Menu.IsValid() || bLayoutEditing)
	{
		return;
	}
	bLayoutEditing = true;
	ReleaseTouches();
	Menu->SetVisibility(EVisibility::Collapsed);
	// the game viewport takes the touches now (a paused solo game passes them on, see SetupInputComponent)
	FInputModeGameOnly Mode;
	SetInputMode(Mode);
	FSlateApplication::Get().SetAllUserFocusToGameViewport();
	ActivateTouchInterface(nullptr);
	TouchStick = nullptr;
	DHHUD->BeginLayoutEdit();
}

void ADHPlayerController::EndTouchLayoutEdit()
{
	if (!bLayoutEditing)
	{
		return;
	}
	bLayoutEditing = false;
	if (ADHHUD* DHHUD = Cast<ADHHUD>(GetHUD()))
	{
		DHHUD->EndLayoutEdit();
	}
	FDHUserSettings::Get().Save();
	if (Menu.IsValid())
	{
		Menu->SetVisibility(EVisibility::Visible);
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(Menu);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
	}
	UpdateTouchInterface(); // the move stick comes back where the editor left it
}

void ADHPlayerController::CloseMenu()
{
	if (bLayoutEditing)
	{
		EndTouchLayoutEdit();
	}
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
	UpdateMenuMusic();
}

bool ADHPlayerController::IsMainMenuOpen() const
{
	return Menu.IsValid() && Menu->IsOverMainMenu();
}

void ADHPlayerController::OnAppDeactivate()
{
	FDHStats::Get().SaveIfDirty();
	// back in the game the pause menu waits instead of the horde
	const ADHCharacter* Char = Cast<ADHCharacter>(GetPawn());
	if (GetNetMode() == NM_Standalone && !Menu.IsValid() && Char && !Char->bDead)
	{
		OpenMenu(EDHMenuPage::Pause);
	}
}

void ADHPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	FCoreDelegates::ApplicationWillDeactivateDelegate.Remove(DeactivateHandle);
	if (IsLocalController())
	{
		FDHStats::Get().SaveIfDirty();
	}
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
	if (bLayoutEditing)
	{
		EndTouchLayoutEdit(); // Back (or Esc) leaves the layout editor like DONE
		return;
	}
	if (Menu.IsValid())
	{
		if (!IsMainMenuOpen() && !Menu->IsOverGameOver())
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
		if (Char->IsScreenOpen())
		{
			Char->CloseScreen();
			return;
		}
	}
	OpenMenu(EDHMenuPage::Pause);
}

void ADHPlayerController::MenuSolo()
{
	// the city behind the menu is already a fresh single player game: it only needs the kit picked just now
	ADHCharacter* Char = Cast<ADHCharacter>(GetPawn());
	if (Char && !Char->bDead && GetNetMode() == NM_Standalone)
	{
		Char->GiveStarterKit(GetStarterKit());
	}
	CloseMenu();
}

uint8 ADHPlayerController::GetStarterKit() const
{
	return IsLocalController() ? (uint8)FDHStats::Get().ResolveKit(FDHUserSettings::Get().StarterKit) : JoinKit;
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
	ClientTravel(Addr + FString::Printf(TEXT("?nomenu?Kit=%d"), FDHStats::Get().ResolveKit(FDHUserSettings::Get().StarterKit)), TRAVEL_Absolute);
}

void ADHPlayerController::MenuMainMenu()
{
	if (ADHGameMode* GM = GetWorld()->GetAuthGameMode<ADHGameMode>())
	{
		GM->SaveRun();
	}
	CloseMenu();
	// leaving a server or restarting single player: back to a fresh city with the main menu
	ClientTravel(TEXT("/Engine/Maps/Entry"), TRAVEL_Absolute);
}

void ADHPlayerController::MenuRestart()
{
	CloseMenu();
	ClientTravel(TEXT("/Engine/Maps/Entry?nomenu"), TRAVEL_Absolute);
}

void ADHPlayerController::MenuSetDifficulty(int32 Level)
{
	ADHGameMode* GM = GetWorld()->GetAuthGameMode<ADHGameMode>();
	if (GM && GetNetMode() == NM_Standalone)
	{
		GM->SetDifficulty((EDHDifficulty)FMath::Clamp(Level, 0, 3));
	}
}

void ADHPlayerController::MenuWaves(uint8 Map)
{
	CloseMenu();
	ClientTravel(FString::Printf(TEXT("/Engine/Maps/Entry?nomenu?waves?arena=%d"), Map), TRAVEL_Absolute);
}

void ADHPlayerController::MenuWavesHost(uint8 Map)
{
	CloseMenu();
	ConsoleCommand(FString::Printf(TEXT("open /Engine/Maps/Entry?listen?nomenu?waves?arena=%d"), Map));
}

void ADHPlayerController::MenuCampaign(uint8 Campaign, uint8 Chapter, bool bHost)
{
	CloseMenu();
	const FString Options = FString::Printf(TEXT("campaign=%d?chapter=%d"), Campaign, Chapter);
	if (bHost)
	{
		ConsoleCommand(TEXT("open /Engine/Maps/Entry?listen?nomenu?") + Options);
	}
	else
	{
		ClientTravel(TEXT("/Engine/Maps/Entry?nomenu?") + Options, TRAVEL_Absolute);
	}
}

void ADHPlayerController::ClientCampaignDone_Implementation(uint8 Campaign)
{
	FDHUserSettings& S = FDHUserSettings::Get();
	S.CampaignDone |= 1 << Campaign;
	S.Save();
}

uint8 ADHPlayerController::CurrentArenaMap() const
{
	const ADHCityGenerator* City = ADHCityGenerator::Find(GetWorld());
	return City && City->IsArena() ? City->GetArena().Map : DHArenaMap::Yard;
}

bool ADHPlayerController::IsWaitingForHost() const
{
	return bFinishedWaves && GetNetMode() == NM_Client;
}

bool ADHPlayerController::MenuWavesAgain()
{
	if (GetNetMode() == NM_Client)
	{
		return false;   // the host restarts, and the restart takes this player along
	}
	if (GetNetMode() == NM_ListenServer)
	{
		// a fresh arena of the same plan for everyone: the joined players reconnect on their own
		CloseMenu();
		GetWorld()->ServerTravel(FString::Printf(TEXT("/Engine/Maps/Entry?listen?nomenu?waves?arena=%d"), CurrentArenaMap()), true);
		return true;
	}
	MenuWaves(CurrentArenaMap());
	return true;
}

void ADHPlayerController::MenuDaily()
{
	CloseMenu();
	ClientTravel(FString::Printf(TEXT("/Engine/Maps/Entry?nomenu?daily=%d"), ADHGameState::TodayDate()), TRAVEL_Absolute);
}

void ADHPlayerController::MenuContinue()
{
	CloseMenu();
	ClientTravel(TEXT("/Engine/Maps/Entry?nomenu?continue"), TRAVEL_Absolute);
}

void ADHPlayerController::MenuQuit()
{
	if (ADHGameMode* GM = GetWorld()->GetAuthGameMode<ADHGameMode>())
	{
		GM->SaveRun();
	}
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
		Char->TouchSensitivity = S.TouchSensitivity;
		Char->bTouchAimAssist = bShowTouch && S.bAimAssist;
		Char->bTouchAutoFire = (bShowTouch || FParse::Param(FCommandLine::Get(), TEXT("DHAutoFire"))) && S.bAutoFire;
		Char->bGamepadAimAssist = S.bAimAssist;
		Char->GamepadSensitivity = S.GamepadSensitivity;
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
