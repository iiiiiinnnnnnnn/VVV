#pragma once

#include "Player.h"

class LocalPlayer : public Player
{
public:
    LocalPlayer();

protected:
    void OnAwake() override;
};
