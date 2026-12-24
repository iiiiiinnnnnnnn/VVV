#include "DissolveWidget.h"

#include "Rendering/Core/Graphics.h"
#include "Rendering/Renderer/SpriteRenderer.h"
#include "Resource/ResourceManager.h"

DissolveWidget::DissolveWidget(const std::string& name, const std::string& maskPath) : Widget(name), maskPath(maskPath)
{
}

void DissolveWidget::OnAwake()
{
	if (!maskPath.empty()) renderParams.dissolve.mask = ResourceManager::Instance().LoadTexture(maskPath);
	if (!texturePath.empty()) texture = ResourceManager::Instance().LoadTexture(texturePath);
}

void DissolveWidget::Set_texture(const std::string& path)
{
	texturePath = path;
	if (!isAwake) return;

	texture = ResourceManager::Instance().LoadTexture(path);
}

void DissolveWidget::Set_texture(const std::shared_ptr<Texture>& value)
{
	texturePath.clear();
	texture = value;
}

void DissolveWidget::SetDissolveMask(const std::string& path)
{
	maskPath = path;
	if (!isAwake) return;

	renderParams.dissolve.mask = ResourceManager::Instance().LoadTexture(path);
}

void DissolveWidget::DrawSprite(const std::shared_ptr<Texture>& sprite, const Vector2& position,
	const Vector2& size, const Vector2& sourceSize, float angle, const Color& color)
{
	if (!sprite) return;

	Game::Graphics::Instance().GetSpriteRenderer()->Draw(
		renderParams.dissolve.mask || !renderParams.dissolve.useTextureAlpha
			? WidgetShaderId::Dissolve : WidgetShaderId::Base,
		sprite, {position.x, position.y, 0.0f}, size, Vector2::Zero, sourceSize,
		angle, color, &renderParams);
}

void DissolveWidget::OnRender(const RenderContext& rc)
{
	if (!texture) return;

	DrawSprite(texture, Vector2::Zero, rect.size,
		{static_cast<float>(texture->Get_width()), static_cast<float>(texture->Get_height())},
		0.0f, color);
}
