#pragma once

#include "Core/Foundation/Property.h"

#include "Core/Object/Component.h"
#include "IconsFontAwesome5.h"

class SpriteRenderer;
class Texture;

class SpriteButton final : public Component
{
  public:
	SpriteButton(Object* owner, const std::string& backPath, const std::string& frontPath, const Color& backColor = {1, 1, 1, 1}, const Color& frontColor = {1, 1, 1, 1});
	const char* GetDebugName() const override
	{
		return ICON_FA_MOUSE " スプライトボタン";
	}
	void OnAwake() override;
	void OnUpdate() override;
	void OnRender(const RenderContext& rc) override;
	void OnDisabled() override
	{
		frontAlpha = 0.0f;
	}
	void OnDrawGUI() override;

  private:
	std::string backPath;
	std::string frontPath;
	std::shared_ptr<Texture> backTexture;
	std::shared_ptr<Texture> frontTexture;
	Vector2 backOffset = {0, 0};
	Vector2 frontOffset = {0, 0};
	Color backColor = {1, 1, 1};
	Color frontColor = {1, 1, 1};
	float frontAlpha = 0.0f;
	float blendSpeed = 14.0f;

public:
	SETTER(backOffset)
	SETTER(frontOffset)
	SETTER(backColor)
	SETTER(frontColor)
	SETTER(blendSpeed)
};
