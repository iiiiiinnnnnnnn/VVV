#include "ResourcePage.h"
#include "BackButtonWidget.h"

#include <algorithm>
#include <imgui.h>
#include <utility>
#include "Resource/ResourceManager.h"

ResourcePage::ResourcePage(const std::string& name, std::function<void()> onBack,
	std::shared_ptr<ButtonBarWidget> buttonBar)
	: WidgetGroup(name), onBack(std::move(onBack)), buttonBar(std::move(buttonBar))
{
}

void ResourcePage::OnAwake()
{
	AddChild(std::make_shared<BackButtonWidget>("ResourceBack", onBack, buttonBar));
#if defined(_DEBUG) || defined(VVV_DEVELOPMENT)
	ResourceManager::Instance().ReloadResourceList();
#endif
}

void ResourcePage::DrawWindow()
{
#if defined(_DEBUG) || defined(VVV_DEVELOPMENT)
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(
		{viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
		 viewport->WorkPos.y + viewport->WorkSize.y * 0.47f},
		ImGuiCond_Appearing, {0.5f, 0.5f});
	ImGui::SetNextWindowSize(
		{std::min(1000.0f, viewport->WorkSize.x * 0.76f),
		 std::min(640.0f, viewport->WorkSize.y * 0.65f)}, ImGuiCond_Appearing);
	if (ImGui::Begin("リソース設定", nullptr, ImGuiWindowFlags_NoCollapse))
	{
		if (ResourceManager::Instance().DrawGUI())
		{
			ResourceManager::Instance().ReloadResourceList();
		}
	}
	ImGui::End();
#endif
}
