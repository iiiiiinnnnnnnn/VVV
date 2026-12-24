#include <ImBynder/ImBynder.h>
#include "Object.h"
#include "Core/Foundation/Console.h"

#include <ProfileKit/ProfileKit.h>

#include "IconsFontAwesome5.h"
#include "Rendering/Core/RenderContext.h"
#include "Physics/Core/PhysicsComponent.h"
#include "Rendering/Component/Terrain.h"

Object::~Object()
{
	while (!components.empty())
	{
		components.pop_back();
	}
}

void Object::Awake()
{
	if (isAwake) return;

	OnAwake();

	// OnAwakeで追加されたコンポーネントも、構成が揃ってから初期化する
	for (size_t i = 0; i < components.size(); ++i) components[i]->Awake();
	SortComponentsByUpdateOrder();

	isAwake = true;
}

void Object::Start()
{
	if (!isAwake) return;

    OnStart();

    for (size_t i = 0; i < components.size(); ++i)
    {
		Component* component = components[i].get();

        component->Start();
    }
}

void Object::Update()
{
    PROFILE_FUNCTION();

    if (!active) return;

	PROFILE_SCOPE(name.c_str());

	if (!isAwake) Console::LogThrow("更新前にObjectのAwakeを呼び出してください");

    if (destroyTimer && !IsUpdateSuspended()) destroyTimer->Update();

    if (!IsUpdateSuspended()) OnUpdate();

    for (auto& c : components)
    {
        if (c->Is_active() && (!IsUpdateSuspended() || c->RunsWhenOwnerSuspended()))
        {
            PROFILE_SCOPE(c->GetDebugName());
            c->Update();
        }
    }
}

void Object::LateUpdate()
{
    PROFILE_FUNCTION();

    if (!active) return;

	PROFILE_SCOPE(name.c_str());

    if (!IsUpdateSuspended())
		OnLateUpdate();

    for (auto& c : components)
    {
        if (c->Is_active() && (!IsUpdateSuspended() || c->RunsWhenOwnerSuspended()))
        {
            PROFILE_SCOPE(c->GetDebugName());
            c->LateUpdate();
        }
    }
}

void Object::Render(const RenderContext& rc)
{
	PROFILE_FUNCTION();

	if (!active) return;

	PROFILE_SCOPE(name.c_str());

	for (auto& c : components)
	{
		if (c->Is_active())
		{
			PROFILE_SCOPE(c->GetDebugName());

			const bool isCollider = dynamic_cast<PhysicsComponent*>(c.get()) != nullptr;
			c->Set_showDebug(
				rc.renderSettings.showDebug &&
				(isCollider ? rc.renderSettings.showColliderDebug : rc.renderSettings.showComponentDebug));
			c->Render(rc);
		}
	}

	OnRender(rc);
}

void Object::DrawGUI()
{
	if (ImGui::TreeNode(ICON_FA_INFO_CIRCLE " " "オブジェクト"))
	{
		ImGui::Checkbox("有効", &active);
		ImGui::Text("名前: %s、タグ: %s", name.c_str(), tag.c_str());
		if (ImGui::Button(ICON_FA_TRASH)) Destroy();
		ImGui::SameLine();
		ImGui::Text("削除タイマー: %s", destroyTimer.has_value() ? std::to_string(destroyTimer->Get_remaining()).c_str() : "なし");
		ImGui::TreePop();
	}

	for (auto& c : components)
	{
		if (dynamic_cast<Terrain*>(c.get())) continue;
		ImGui::PushID((void*)((uintptr_t)c.get() ^ (uintptr_t)this));
		if (ImGui::TreeNode(c->GetDebugName()))
		{
			c->DrawGUI();
			ImGui::TreePop();
		}
		ImGui::PopID();
	}

	ImBynder::Manager::DrawOwner(dynamic_cast<const void*>(this));
	OnDrawGUI();
}

void Object::DrawBasicInspector()
{
	ImGui::Checkbox("有効", &active);
	ImGui::SameLine();
	if (ImGui::Button(ICON_FA_TRASH, {120.0f, 0.0f})) Destroy();

	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted("名前：");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(-1.0f);
	ImGui::InputText("##ObjectName", &name);
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted("タグ：");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(-1.0f);
	ImGui::InputText("##ObjectTag", &tag);
}

void Object::DrawComponentInspector()
{
	ImGui::SeparatorText("コンポーネント");

	const float clearWidth = ImGui::CalcTextSize(ICON_FA_TIMES).x + ImGui::GetStyle().FramePadding.x * 2.0f;
	ImGui::SetNextItemWidth(-clearWidth - ImGui::GetStyle().ItemSpacing.x);

	const bool searchChanged = ImGui::InputTextWithHint("##ComponentSearch",
		"コンポーネント名で検索…", &componentSearch);
	ImGui::SameLine();
	if (ImGui::Button(ICON_FA_TIMES "##ClearComponentSearch")) componentSearch.clear();
	if (ImGui::IsItemHovered()) ImGui::SetTooltip("検索をクリア");

	const ImGuiTextFilter filter(componentSearch.c_str());
	std::unordered_set<Component*> visibleComponents;
	for (const auto& component : components)
	{
		if (dynamic_cast<Terrain*>(component.get())) continue;
		if (!filter.PassFilter(component->GetDebugName())) continue;
		for (auto* current = component.get(); current; current = current->Get_inspectorParent())
			if (!visibleComponents.insert(current).second) break;
	}

	const auto drawComponents = [&](auto&& self, Component* parent) -> void {
		for (const auto& component : components)
		{
			if (component->Get_inspectorParent() != parent || !visibleComponents.contains(component.get())) continue;
			ImGui::PushID(component.get());
			if (searchChanged && filter.IsActive()) ImGui::SetNextItemOpen(true);
			if (ImGui::CollapsingHeader(component->GetDebugName()))
			{
				bool active = component->Is_active();
				if (ImGui::Checkbox("有効##Component", &active)) component->Set_active(active);
				component->DrawGUI();
				ImGui::Indent();
				self(self, component.get());
				ImGui::Unindent();
			}
			ImGui::PopID();
		}
	};
	drawComponents(drawComponents, nullptr);
	if (visibleComponents.empty()) ImGui::TextDisabled("表示するコンポーネントがありません");
}

void Object::SortComponentsByUpdateOrder()
{
    if (!updateOrderDirty) return;

    std::stable_sort(
        components.begin(),
        components.end(),
        [](const std::unique_ptr<Component>& a, const std::unique_ptr<Component>& b)
    {
        return a->GetUpdateOrder() < b->GetUpdateOrder();
    });

    updateOrderDirty = false;
}
