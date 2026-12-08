#include "LocalPlayer.h"

#include "LocalPlayerInput.h"

LocalPlayer::LocalPlayer() = default;

void LocalPlayer::OnAwake()
{
    Player::OnAwake();
    AddComponent<LocalPlayerInput>();
}
