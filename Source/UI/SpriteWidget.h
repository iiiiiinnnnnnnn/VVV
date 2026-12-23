#pragma once

#include "Core/Foundation/Property.h"

#include "Widget.h"
#include "Rendering/Renderer/SpriteRenderer.h"

class SpriteWidget : public Widget
{
public:
	SpriteWidget(const std::string& name, std::filesystem::path spritePath,
		WidgetShaderId shaderId = WidgetShaderId::Base,
		const Color& color = Color(1, 1, 1, 1),
		WidgetRenderParams renderParams = {});
	SpriteWidget(const std::string& name, std::shared_ptr<Texture> texture,
		WidgetShaderId shaderId = WidgetShaderId::Base,
		const Color& color = Color(1, 1, 1, 1),
		WidgetRenderParams renderParams = {});
	void OnAwake() override;
	void DrawShadow(const RenderContext& rc, const Vector2& offset, const Color& color) override;

	Texture* GetTexture() const { return texture.get(); }

	GETTER(shaderId)
	GETTER(color)
	GETTER(horizontalFill)
	void SetSourceRect(const Vector2& position, const Vector2& size)
	{
		sourcePosition = position;
		sourceSize = size;
		useSourceRect = true;
	}
	void ClearSourceRect() { useSourceRect = false; }

	GETTER_MUTABLE(renderParams)

protected:
	void OnRender(const RenderContext& rc) override;
	void OnDrawGUI() override;

private:
	void DrawSprite(const Vector2& offset, const Color& drawColor,
		WidgetShaderId drawShader, const WidgetRenderParams* params);

	std::filesystem::path spritePath;
	std::shared_ptr<Texture> texture;
	WidgetShaderId shaderId;
	Color color;
	float horizontalFill = 1.0f;
	Vector2 sourcePosition = Vector2::Zero;
	Vector2 sourceSize = Vector2::Zero;
	bool useSourceRect = false;
	WidgetRenderParams renderParams;

public:
	SETTER(color)
	SETTER(shaderId)
	SETTER_VALUE(texture, std::move(value))
	SETTER_VALUE(horizontalFill, std::clamp(value, 0.0f, 1.0f))
};
