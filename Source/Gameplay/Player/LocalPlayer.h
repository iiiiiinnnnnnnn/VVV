#pragma once

#include "Player.h"

class LocalPlayer final : public Player
{
public:
	LocalPlayer();

private:
	void OnAwake() override;
};
