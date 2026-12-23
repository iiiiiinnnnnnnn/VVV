#pragma once

#include <InputKit/InputKit.h>

#include "Application/Time/Clock.h"
#include "PlayerInput.h"

class LocalPlayerInput : public PlayerInput
{
  public:
	enum class Control
	{
		None,
		Pause,
		Move,
		Camera,
		Attack,
		Sprint,
		Dodge,
		Crouch,
		AlignCamera
	};
	bool IsControlHeld(Control control) const;
	static bool ReadControlHeld(Control control);

	LocalPlayerInput(Object* owner);
	InputContext Poll() override;
	bool PollAttackButton();

	void OnDisabled() override
	{
		ResetRuntime();
	}
	const char* GetDebugName() const override
	{
		return ICON_FA_GAMEPAD " ローカルプレイヤー入力";
	}

  private:
	enum class Action
	{
		Forward,
		Backward,
		Left,
		Right,
		Sprint,
		QuickShift,
		Crouch,
		Attack,
		AlignCamera,
		Count
	};
	using ButtonState = InputKit::ButtonState;
	static const char* ActionName(Action action);
	void ResetRuntime();

	InputContext previousInput;
	std::array<ButtonState, static_cast<size_t>(Action::Count)> rawStates{};
	float quickShiftHeldTime = 0.0f;
	bool sprintLatched = false;

	// 先行入力
	unsigned int savedInputDodgeDirections = 0;
	Countdown savedInputDodgeTimer{0.0f};
};
