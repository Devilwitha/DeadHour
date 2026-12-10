#pragma once

#include "CoreMinimal.h"

/**
 * Which device the local player used last. The HUD shows that device's button names,
 * touch controls hide while a gamepad is in use, and aim assist / rumble follow the gamepad.
 */
namespace DHInput
{
	enum class EDevice : uint8 { KeyboardMouse, Gamepad, Touch };

	/** Hooks a Slate input pre-processor once (local players call it on BeginPlay). */
	DEADHOUR_API void Init();
	DEADHOUR_API EDevice GetDevice();
	DEADHOUR_API bool IsUsingGamepad();
	/** Gamepad label for a keyboard hint key ("R" -> "X"), for HUD hints. */
	DEADHOUR_API const TCHAR* PadName(const TCHAR* KeyboardKey);
}
