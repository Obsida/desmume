// XInput is a second source for player one. Manual DirectInput bindings stay independent.
#pragma once
#include "inputdx.h"

namespace StudioGamepad
{
	enum Profile { Manual, Positions, Labels, Custom };
	int Controller();
	Profile Mode();
	void Select(Profile mode);

	int Deadzone();
	int Preferred();
	void Configure(int port,int deadzone);
	int Binding(int index);
	void Bind(int index,int button);
	int Pressed(int port);

	inline unsigned Map(const XINPUT_GAMEPAD& pad, Profile profile, int percent=24)
	{
		if (profile == Manual) return 0;
		const WORD b = pad.wButtons;
		const int dead = 32767*percent/100;
		unsigned result = 0;
		if ((b & XINPUT_GAMEPAD_DPAD_LEFT)  || pad.sThumbLX < -dead) result |= LEFT_MASK;
		if ((b & XINPUT_GAMEPAD_DPAD_RIGHT) || pad.sThumbLX >  dead) result |= RIGHT_MASK;
		if ((b & XINPUT_GAMEPAD_DPAD_UP)    || pad.sThumbLY >  dead) result |= UP_MASK;
		if ((b & XINPUT_GAMEPAD_DPAD_DOWN)  || pad.sThumbLY < -dead) result |= DOWN_MASK;
		if (b & XINPUT_GAMEPAD_START) result |= START_MASK;
		if (b & XINPUT_GAMEPAD_BACK)  result |= SELECT_MASK;
		if (b & XINPUT_GAMEPAD_LEFT_SHOULDER) result |= L_MASK;
		if (b & XINPUT_GAMEPAD_RIGHT_SHOULDER) result |= R_MASK;
		const bool positions = profile == Positions;
		if (b & XINPUT_GAMEPAD_A) result |= positions ? B_MASK : A_MASK;
		if (b & XINPUT_GAMEPAD_B) result |= positions ? A_MASK : B_MASK;
		if (b & XINPUT_GAMEPAD_X) result |= positions ? Y_MASK : X_MASK;
		if (b & XINPUT_GAMEPAD_Y) result |= positions ? X_MASK : Y_MASK;
		return result;
	}
}
