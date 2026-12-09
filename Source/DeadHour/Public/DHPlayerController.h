#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "DHPlayerController.generated.h"

USTRUCT()
struct FDHMessage
{
	GENERATED_BODY()
	FString Text;
	FLinearColor Color = FLinearColor::White;
	float Time = 0.f;
};

UCLASS()
class DEADHOUR_API ADHPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void SetupInputComponent() override;
	virtual void BeginPlay() override;

	UFUNCTION(Client, Reliable) void ClientNotify(const FString& Text, FLinearColor Color);
	UFUNCTION(Client, Unreliable) void ClientHitMarker(bool bKill, bool bHead);
	UFUNCTION(Client, Unreliable) void ClientDamaged(float Amount);

	void PushMessage(const FString& Text, const FLinearColor& Color);

	/** Console command: "Host" starts a listen server on the current map. */
	UFUNCTION(Exec) void Host();
	/** Console command: "Join 192.168.0.10" */
	UFUNCTION(Exec) void Join(const FString& Address);
	/** Dev console command (not in Shipping): scrap, wood and a rifle, then teleports you to the nearest workbench and opens the weapon editor. */
	UFUNCTION(Exec) void DHBench();
	UFUNCTION(Server, Reliable) void ServerCheatBench();
	UFUNCTION(Client, Reliable) void ClientOpenWeaponEditor();

	UPROPERTY() TArray<FDHMessage> Messages;
	float HitMarkerTime = -10.f;
	bool bHitKill = false;
	bool bHitHead = false;
	float DamageFlashTime = -10.f;
	float DamageFlashAmount = 0.f;

	bool ShouldShowTouchControls() const { return bShowTouch; }

protected:
	void OnTouchPressed(ETouchIndex::Type FingerIndex, FVector Location);
	void OnTouchReleased(ETouchIndex::Type FingerIndex, FVector Location);
	void DispatchTouchAction(FName Action, bool bPressed);

	TMap<int32, FName> ActiveTouches;
	int32 CheatRetries = 0;
	FTimerHandle CheatTimer;
	bool bShowTouch = false;
};
