#include "WidgetManager.h"

#include <algorithm>
#include <cctype>
#include <ProfileKit/ProfileKit.h>

#include "IconsFontAwesome5.h"
#include "WidgetGroup.h"
#include "Gameplay/Scene/SceneManager.h"

void WidgetManager::Register(std::shared_ptr<Widget> widget)
{
	if (!widget || widget->Get_parent()) return;
	if (widget->IsPendingDestroy()) return;
	widget->widgetManager = this;

	widget->Awake();
	widget->Start();
	data.push_back(std::move(widget));
}

void WidgetManager::Update()
{
	PROFILE_FUNCTION();

	for (auto& d : data)
	{
		if (d && !d->Get_parent()) d->Update();
	}

	// 削除フラグありのオブジェクトを削除
	data.erase(std::remove_if(data.begin(), data.end(),
				   [](const std::shared_ptr<Widget>& widget) {
					   return !widget || widget->IsPendingDestroy() || widget->Get_parent();
				   }),
		data.end());

	// 全Widgetのレイアウト更新後に、イベント1回だけ発火
	eventSystem.Update(data);
}

void WidgetManager::Render(const RenderContext& rc)
{
	PROFILE_FUNCTION();

	for (auto& d : data)
	{
		if (!d)
		{
			continue;
		}

		if (d->IsPendingDestroy() || d->Get_parent())
		{
			continue;
		}

		if (d->Is_cutOffAutoRenderFunction()) continue;

		d->Render(rc);
	}
}

bool WidgetManager::DrawGUI(const char* search)
{
	selectionChanged = false;
	for (const std::shared_ptr<Widget>& widget : data) DrawWidgetNode(widget, search);
	return selectionChanged;
}

std::shared_ptr<Widget> WidgetManager::GetSelectedWidget() const
{
	auto selected = selectedWidget.lock();
	return selected && !selected->IsPendingDestroy() ? selected : nullptr;
}

void WidgetManager::DrawWidgetNode(const std::shared_ptr<Widget>& widget, const char* search)
{
	if (!widget || widget->IsPendingDestroy()) return;

	// 子が検索に当てはまれば、親も表示
	if (search && *search)
	{
		const auto contains = [&](const std::string& value) {
			std::string name = value, filter = search;
			std::transform(name.begin(), name.end(), name.begin(),
				[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			std::transform(filter.begin(), filter.end(), filter.begin(),
				[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return name.find(filter) != std::string::npos;
		};
		const auto matchesDescendant = [&](const auto& self, const std::shared_ptr<Widget>& node) -> bool {
			if (!node || node->IsPendingDestroy()) return false;
			if (contains(node->Get_name())) return true;
			if (auto* group = dynamic_cast<WidgetGroup*>(node.get()))
				for (const auto& child : group->Get_children())
					if (self(self, child)) return true;
			return false;
		};
		if (!matchesDescendant(matchesDescendant, widget)) return;
	}

	ImGui::PushID(widget.get());

	bool active = widget->Is_active();
	if (ImGui::Checkbox("##Active", &active)) widget->Set_active(active);

	ImGui::SameLine();

	WidgetGroup* group = dynamic_cast<WidgetGroup*>(widget.get());
	bool hasChildren = false;
	if (group) hasChildren = !group->Get_children().empty();

	ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
	if (!hasChildren) flags |= ImGuiTreeNodeFlags_Leaf;
	std::shared_ptr<Widget> selected = selectedWidget.lock();
	if (selected.get() == widget.get()) flags |= ImGuiTreeNodeFlags_Selected;

	const std::string& widgetName = widget->Get_name();
	const char* label = widgetName.c_str();
	if (widgetName.empty()) label = "名前なし";
	if (search && *search) ImGui::SetNextItemOpen(true, ImGuiCond_Always);
	const bool open = ImGui::TreeNodeEx("##WidgetNode", flags, ICON_FA_WINDOW_MAXIMIZE " %s", label);

	if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
	{
		selectedWidget = widget;
		selectionChanged = true;
	}
	if (open)
	{
		if (group)
		{
			for (const std::shared_ptr<Widget>& child : group->Get_children()) DrawWidgetNode(child, search);
		}
		ImGui::TreePop();
	}

	ImGui::PopID();
}

WidgetManager* WidgetManager::GetActive()
{
	auto* scene = SceneManager::Instance().GetCurrentScene();

	return scene ? &scene->Get_widgetManager() : nullptr;
}
