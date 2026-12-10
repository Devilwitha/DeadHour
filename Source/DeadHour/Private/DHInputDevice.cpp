#include "DHInputDevice.h"

#include "DHMenu.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	DHInput::EDevice GDevice = DHInput::EDevice::KeyboardMouse;
	/** -gamepad: stay in gamepad mode (screenshots without a controller). */
	bool GForced = false;
	/** -padkeys (not in Shipping): the number pad acts as a gamepad, for tests without a controller. */
	bool GPadKeys = false;

	void SetDevice(DHInput::EDevice Device)
	{
		if (!GForced)
		{
			GDevice = Device;
		}
	}

	FName PadKeyFor(const FKey& Key)
	{
		if (Key == EKeys::NumPadEight) return EKeys::Gamepad_DPad_Up.GetFName();
		if (Key == EKeys::NumPadTwo)   return EKeys::Gamepad_DPad_Down.GetFName();
		if (Key == EKeys::NumPadFour)  return EKeys::Gamepad_DPad_Left.GetFName();
		if (Key == EKeys::NumPadSix)   return EKeys::Gamepad_DPad_Right.GetFName();
		if (Key == EKeys::NumPadFive)  return EKeys::Gamepad_FaceButton_Bottom.GetFName();
		if (Key == EKeys::NumPadZero)  return EKeys::Gamepad_FaceButton_Right.GetFName();
		if (Key == EKeys::NumPadOne)   return EKeys::Gamepad_FaceButton_Left.GetFName();
		if (Key == EKeys::NumPadThree) return EKeys::Gamepad_FaceButton_Top.GetFName();
		if (Key == EKeys::NumPadSeven) return EKeys::Gamepad_LeftShoulder.GetFName();
		if (Key == EKeys::NumPadNine)  return EKeys::Gamepad_RightShoulder.GetFName();
		if (Key == EKeys::Add)         return EKeys::Gamepad_RightTrigger.GetFName();
		if (Key == EKeys::Subtract)    return EKeys::Gamepad_LeftTrigger.GetFName();
		if (Key == EKeys::Multiply)    return EKeys::Gamepad_Special_Right.GetFName();
		if (Key == EKeys::Divide)      return EKeys::Gamepad_Special_Left.GetFName();
		return NAME_None;
	}

	class FDHInputWatcher : public IInputProcessor
	{
	public:
		virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

		virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& Event) override
		{
			if (GPadKeys)
			{
				const FName Pad = PadKeyFor(Event.GetKey());
				if (!Pad.IsNone())
				{
					SlateApp.OnControllerButtonPressed(Pad, Event.GetPlatformUserId(), Event.GetInputDeviceId(), Event.IsRepeat());
					return true;
				}
			}
			const FKey Key = Event.GetKey();
			if (Key.IsGamepadKey())
			{
				SetDevice(DHInput::EDevice::Gamepad);
			}
			else if (Key != EKeys::Android_Back && Key != EKeys::Android_Menu && Key != EKeys::Android_Volume_Up && Key != EKeys::Android_Volume_Down
				&& GDevice != DHInput::EDevice::Touch)
			{
				// a phone's system keys and a keyboard on a phone leave the touch layout alone
				SetDevice(DHInput::EDevice::KeyboardMouse);
			}
			return false;
		}

		virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& Event) override
		{
			if (GPadKeys)
			{
				const FName Pad = PadKeyFor(Event.GetKey());
				if (!Pad.IsNone())
				{
					SlateApp.OnControllerButtonReleased(Pad, Event.GetPlatformUserId(), Event.GetInputDeviceId(), false);
					return true;
				}
			}
			return false;
		}

		virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& Event) override
		{
			// the on-screen move stick also reports Gamepad_LeftX/Y: while touching, only real buttons switch to the gamepad
			if (GDevice != DHInput::EDevice::Touch && Event.GetKey().IsGamepadKey() && FMath::Abs(Event.GetAnalogValue()) > 0.4f)
			{
				SetDevice(DHInput::EDevice::Gamepad);
			}
			return false;
		}

		virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& Event) override
		{
			if (!Event.IsTouchEvent() && Event.GetCursorDelta().SizeSquared() > 9.f && GDevice != DHInput::EDevice::Touch)
			{
				SetDevice(DHInput::EDevice::KeyboardMouse);
			}
			return false;
		}

		virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& Event) override
		{
			SetDevice(Event.IsTouchEvent() || FDHUserSettings::IsTouchDevice() ? DHInput::EDevice::Touch : DHInput::EDevice::KeyboardMouse);
			return false;
		}

		virtual const TCHAR* GetDebugName() const override { return TEXT("DHInputWatcher"); }
	};

	TSharedPtr<FDHInputWatcher> GWatcher;
}

void DHInput::Init()
{
	if (GWatcher.IsValid() || !FSlateApplication::IsInitialized())
	{
		return;
	}
	GDevice = FDHUserSettings::IsTouchDevice() ? EDevice::Touch : EDevice::KeyboardMouse;
	if (FParse::Param(FCommandLine::Get(), TEXT("gamepad")))
	{
		GDevice = EDevice::Gamepad;
		GForced = true;
	}
#if !UE_BUILD_SHIPPING
	GPadKeys = FParse::Param(FCommandLine::Get(), TEXT("padkeys"));
#endif
	GWatcher = MakeShared<FDHInputWatcher>();
	FSlateApplication::Get().RegisterInputPreProcessor(GWatcher);
}

DHInput::EDevice DHInput::GetDevice()
{
	return GDevice;
}

bool DHInput::IsUsingGamepad()
{
	return GDevice == EDevice::Gamepad;
}

const TCHAR* DHInput::PadName(const TCHAR* Key)
{
	// Xbox layout names; the bindings live in Config/DefaultInput.ini and ADHCharacter::SetupPlayerInputComponent
	struct FPair { const TCHAR* Keyboard; const TCHAR* Pad; };
	static const FPair Pairs[] = {
		{ TEXT("R"), TEXT("X") },        { TEXT("F"), TEXT("Y") },      { TEXT("G"), TEXT("LB") },
		{ TEXT("V"), TEXT("R3") },       { TEXT("B"), TEXT("D-UP") },   { TEXT("E"), TEXT("LB") },
		{ TEXT("Q"), TEXT("D-LEFT") },   { TEXT("N"), TEXT("HOLD VIEW") },   { TEXT("U"), TEXT("Y") },
		{ TEXT("TAB"), TEXT("B") },      { TEXT("LMB"), TEXT("RT") },   { TEXT("1"), TEXT("RB") },
		{ TEXT("2"), TEXT("RB") },       { TEXT("5"), TEXT("D-LEFT") }, { TEXT("7"), TEXT("D-LEFT") },
		{ TEXT("Esc"), TEXT("START") },
	};
	for (const FPair& P : Pairs)
	{
		if (FCString::Stricmp(P.Keyboard, Key) == 0)
		{
			return P.Pad;
		}
	}
	return Key;
}
