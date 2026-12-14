#include "TitleLogoWidget.h"

TitleLogoWidget::TitleLogoWidget(const std::string& name, const std::filesystem::path& spritePath)
	: SpriteWidget(name, spritePath)
{
	rect.position = {960.0f, 479.0f};
	rect.angle = 0.0f;
	rect.size = {1920.0f, 1080.0f};
	rect.scale = {0.2f, 0.2f};
	rect.anchor = {0.5f, 0.5f};
	SetAffectedByPostProcess(false);
}
