#include "WidgetAlpha.h"

WidgetAlpha::WidgetAlpha(Object* owner, float alpha) : Component(owner)
{
	Set_alpha(alpha);
}

void WidgetAlpha::OnDrawGUI()
{
	if (ImGui::SliderFloat("透明度", &alpha, 0.0f, 1.0f)) Set_alpha(alpha);
}
