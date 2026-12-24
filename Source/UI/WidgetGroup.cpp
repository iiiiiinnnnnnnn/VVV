#include "WidgetGroup.h"

WidgetGroup::WidgetGroup(const std::string& name) : Widget(name)
{
}

void WidgetGroup::SetChildrenActive(bool active)
{
	for (const auto& child : children)
		if (child) child->Set_active(active);
}

void WidgetGroup::OnUpdate()
{
	for (const auto& child : children)
		if (child && !child->IsPendingDestroy()) child->Update();

	children.erase(
		std::remove_if(children.begin(), children.end(),
			[](const std::shared_ptr<Widget>& child)
			{
				if (!child) return true;

				if (!child->IsPendingDestroy()) return false;

				child->parent = nullptr;

				return true;
			}),
		children.end());
}

void WidgetGroup::OnRender(const RenderContext& rc)
{
	for (const auto& child : children)
		if (child && !child->IsPendingDestroy() && !child->Is_cutOffAutoRenderFunction()) child->Render(rc);
}

void WidgetGroup::DrawChildList()
{
	ImGui::TextDisabled("子Widget: %zu", children.size());

	for (const auto& child : children)
	{
		if (!child) continue;
		bool active = child->Is_active();

		ImGui::PushID(child.get());
		if (ImGui::Checkbox(child->Get_name().c_str(), &active)) child->Set_active(active);
		ImGui::PopID();
	}
}

WidgetGroup::~WidgetGroup()
{
	for (const auto& child : children)
		if (child) child->parent = nullptr;
}

void WidgetGroup::RemoveChild(Widget* child)
{
	std::erase_if(children, [child](const std::shared_ptr<Widget>& value)
	{
		if (value.get() != child) return false;

		value->parent = nullptr;

		return true;
	});
}
