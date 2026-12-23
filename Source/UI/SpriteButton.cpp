#include "SpriteButton.h"
#include "UI/Widget.h"

#include "Application/Time/GameTime.h"
#include "Rendering/Core/Graphics.h"
#include "Rendering/Renderer/SpriteRenderer.h"
#include "Resource/ResourceManager.h"
#include "Resource/Texture.h"
#include "EventTrigger.h"

SpriteButton::SpriteButton(Object* owner, const std::string& backPath, const std::string& frontPath, const Color& backColor, const Color& frontColor)
	: Component(owner), backPath(backPath), frontPath(frontPath), backColor(backColor), frontColor(frontColor)
{
}

void SpriteButton::OnAwake()
{
	backTexture = ResourceManager::Instance().LoadTexture(backPath);
	frontTexture = ResourceManager::Instance().LoadTexture(frontPath);
}

void SpriteButton::OnUpdate()
{
	const auto* trigger = owner->GetComponent<EventTrigger>();
	const bool highlighted = trigger && trigger->IsInteractable() &&
		(trigger->Is_selected() || trigger->Is_pointerInside() || trigger->IsPressed());
	const float targetAlpha = highlighted ? 1.0f : 0.0f;
	const float blend = std::clamp(Game::Time::unscaledDeltaTime * blendSpeed, 0.0f, 1.0f);
	frontAlpha = std::lerp(frontAlpha, targetAlpha, blend);
}

void SpriteButton::OnRender(const RenderContext&)
{
	auto* widget = dynamic_cast<Widget*>(owner);
	if (!widget) return;

	auto* renderer = Game::Graphics::Instance().GetSpriteRenderer();

	// 背面
	renderer->Draw(WidgetShaderId::Base, backTexture, Vector3(backOffset.x, backOffset.y, 0), widget->GetRectTransform()->size,
		Vector2::Zero, Vector2(static_cast<float>(backTexture->Get_width()), static_cast<float>(backTexture->Get_height())),
		0.0f, Color(backColor.x, backColor.y, backColor.z, 1.0f));

	// 前面
	renderer->Draw(WidgetShaderId::Base, frontTexture, Vector3{0.0f, 0.0f, 0.0f} + Vector3(frontOffset.x, frontOffset.y, 0), widget->GetRectTransform()->size,
		Vector2::Zero, Vector2(static_cast<float>(frontTexture->Get_width()), static_cast<float>(frontTexture->Get_height())),
		0.0f, Color(frontColor.x, frontColor.y, frontColor.z, frontAlpha));
}

void SpriteButton::OnDrawGUI()
{
	ImGuiToolKit::DragPosFloat2("背面オフセット", &backOffset.x);
	ImGuiToolKit::DragPosFloat2("前面オフセット", &frontOffset.x);
	ImGuiToolKit::ColorPicker3("背面色", &backColor.x);
	ImGuiToolKit::ColorPicker3("前面色", &frontColor.x);
}
