#include "LabelButton.h"

#include "EventTrigger.h"

LabelButton::LabelButton(const std::string& name, const std::string& label, float fontSize,
	const std::string& fontPath)
	: TextWidget(name, label, fontSize, fontPath)
{
}

void LabelButton::OnRender(const RenderContext& rc)
{
	const auto* trigger = GetComponent<EventTrigger>();
	const bool highlighted = trigger && trigger->IsInteractable() &&
		(trigger->Is_selected() || trigger->Is_pointerInside());
	Set_color(highlighted ? highlightColor : normalColor);
	TextWidget::OnRender(rc);
}
