#include "SpriteRendererComponent.h"

#include "UI/Widget.h"
#include "Resource/ResourceManager.h"
#include "Rendering/Core/Graphics.h"
#include "Rendering/Core/RenderContext.h"
#include "Rendering/Renderer/SpriteRenderer.h"

SpriteRendererComponent::SpriteRendererComponent(Object* owner, const std::string& path)
	: Component(owner), path(path)
{
}

void SpriteRendererComponent::OnAwake()
{
	texture = ResourceManager::Instance().LoadTexture(path);
}

void SpriteRendererComponent::Set_texture(const std::string& value)
{
	path = value;
	if (isAwake) OnAwake();
}

void SpriteRendererComponent::OnRender(const RenderContext& rc)
{
	auto* widget = dynamic_cast<Widget*>(owner);
	const RectTransform* rect = widget ? widget->GetRectTransform() : nullptr;
	if (!rect || !texture || fill <= 0.0f || color.w <= 0.0f) return;

	const Vector2 position = rect->size * localPosition;
	Vector2 size = rect->size * localSize;
	Vector2 source = sourceSize;
	if (source.x <= 0.0f || source.y <= 0.0f)
		source = {static_cast<float>(texture->Get_width()), static_cast<float>(texture->Get_height())};
	// 描画幅とUV幅を同じ割合で切るため、残量が減っても模様を潰さない
	size.x *= fill;
	source.x *= fill;
	rc.graphics->GetSpriteRenderer()->Draw(renderParams.dissolve.mask ? WidgetShaderId::Dissolve : WidgetShaderId::Base,
		texture, {position.x, position.y, 0.0f}, size, sourcePosition, source, 0.0f, color, &renderParams);
}
