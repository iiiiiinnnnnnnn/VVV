#include "ResourceManager.h"

#if defined(_DEBUG) || defined(VVV_DEVELOPMENT)
#include "CacheBuilder.h"
#include <imgui.h>
#include <imgui_stdlib.h>

void ResourceManager::ReloadResourceList()
{
	resourceGUIInitialized = true;
	// リソース設定とキャッシュ対象を読み直す
	const auto source = ResourceManager::GetResourceRoot();
	if (source.empty())
	{
		resourceGUIMessage = "Source Resources was not found";
		return;
	}

	try
	{
		resourceGUISettings.Load(source / "ResourceSettings.ini");
		resourceGUIPaths = CacheBuilder::ListResources(source);
		resourceGUIMessage.clear();
	}
	catch (const std::exception& error)
	{
		resourceGUIMessage = error.what();
	}
}

void ResourceManager::AddResourceTreePath(ResourceTreeNode& root,
	const std::string& path)
{
	// パスをフォルダー単位へ分けてツリーへ追加
	std::vector<std::string> parts;
	for (const auto& part : std::filesystem::path(path))
	{
		parts.push_back(part.string());
	}
	if (!parts.empty() && ToLowerString(parts.front()) == "resources")
	{
		parts.erase(parts.begin());
	}
	if (parts.empty())
	{
		return;
	}

	ResourceTreeNode* parent = &root;
	for (size_t index = 0; index + 1 < parts.size(); ++index)
	{
		const std::string key = "0:" + parts[index];
		auto [item, inserted] = parent->children.try_emplace(key);
		if (inserted)
		{
			item->second.name = parts[index];
			item->second.path = parent->path + '/' + parts[index];
		}
		parent = &item->second;
	}

	const std::string key = "1:" + parts.back();
	auto item = parent->children.try_emplace(key).first;
	item->second.name = parts.back();
	item->second.path = path;
	item->second.file = true;
}

void ResourceManager::DrawTreeLabel(const ResourceTreeNode& node, int depth,
	const std::vector<bool>& guides, bool last)
{
	// リソースツリーの枝線。間隔・行高・中央位置・線幅はピクセル単位。
	const float step = 21.0f;
	const float rowHeight = 24.0f;
	const float centerRatio = 0.5f;
	const float branchOffset = 8.0f;
	const float branchLength = 10.0f;
	const float lineWidth = 1.0f;
	const float textOffset = 22.0f;

	// フォルダーアイコンの本体とタブの左上・右下座標、角丸。
	const Vector2 folderBodyStart = Vector2(1, 4);
	const Vector2 folderBodyEnd = Vector2(17, 15);
	const Vector2 folderTabStart = Vector2(2, 1);
	const Vector2 folderTabEnd = Vector2(9, 6);
	const float folderRounding = 2.0f;
	// ファイルアイコンの外枠と、内部の2本の横線。
	const Vector2 fileStart = Vector2(3, 1);
	const Vector2 fileEnd = Vector2(15, 16);
	const Vector2 fileLineStart = Vector2(6, 6);
	const Vector2 fileLineEnd = Vector2(12, 6);
	const float fileLineSpacing = 4.0f;
	const float fileRounding = 1.0f;

	const ImVec2 cursor = ImGui::GetCursorScreenPos();
	const ImGuiStyle& style = ImGui::GetStyle();
	ImDrawList* drawList = ImGui::GetWindowDrawList();
	const float rowTop = cursor.y - style.CellPadding.y;
	const float rowBottom = rowTop + rowHeight;
	const float centerY = cursor.y + ImGui::GetTextLineHeight() * centerRatio;
	const ImU32 lineColor = ImGui::GetColorU32(ImGuiCol_Border);
	for (size_t level = 0; level < guides.size(); ++level)
	{
		if (!guides[level]) continue;
		const float x = cursor.x + static_cast<float>(level) * step + branchOffset;
		drawList->AddLine(ImVec2(x, rowTop), ImVec2(x, rowBottom), lineColor, lineWidth);
	}
	if (depth > 0)
	{
		const float x = cursor.x + static_cast<float>(depth - 1) * step + branchOffset;
		drawList->AddLine(ImVec2(x, rowTop), ImVec2(x, last ? centerY : rowBottom), lineColor, lineWidth);
		drawList->AddLine(ImVec2(x, centerY), ImVec2(x + branchLength, centerY), lineColor, lineWidth);
	}

	const float iconX = cursor.x + static_cast<float>(depth) * step;
	if (!node.file)
	{
		const ImU32 color = IM_COL32(225, 178, 70, 255);
		drawList->AddRectFilled(ImVec2(iconX + folderBodyStart.x, cursor.y + folderBodyStart.y),
			ImVec2(iconX + folderBodyEnd.x, cursor.y + folderBodyEnd.y), color, folderRounding);
		drawList->AddRectFilled(ImVec2(iconX + folderTabStart.x, cursor.y + folderTabStart.y),
			ImVec2(iconX + folderTabEnd.x, cursor.y + folderTabEnd.y), color, folderRounding);
	}
	else
	{
		const ImU32 color = ImGui::GetColorU32(ImGuiCol_TextDisabled);
		drawList->AddRect(ImVec2(iconX + fileStart.x, cursor.y + fileStart.y),
			ImVec2(iconX + fileEnd.x, cursor.y + fileEnd.y), color, fileRounding, 0, lineWidth);
		drawList->AddLine(ImVec2(iconX + fileLineStart.x, cursor.y + fileLineStart.y),
			ImVec2(iconX + fileLineEnd.x, cursor.y + fileLineEnd.y), color, lineWidth);
		drawList->AddLine(ImVec2(iconX + fileLineStart.x, cursor.y + fileLineStart.y + fileLineSpacing),
			ImVec2(iconX + fileLineEnd.x, cursor.y + fileLineEnd.y + fileLineSpacing), color, lineWidth);
	}
	ImGui::SetCursorScreenPos(ImVec2(iconX + textOffset, cursor.y));
	ImGui::TextUnformatted(node.name.c_str());
}

bool ResourceManager::DrawCacheTreeNode(ResourceTreeNode& node, int depth,
	const std::vector<bool>& guides, bool last)
{
	bool res = false;

	ImGui::PushID(node.path.c_str());
	const float rowHeight = 24.0f;
	ImGui::TableNextRow(ImGuiTableRowFlags_None, rowHeight);
	if (!node.file)
	{
		ImU32 background = IM_COL32(39, 45, 54, 255);
		if (depth == 0)
		{
			background = IM_COL32(47, 61, 78, 255);
		}
		ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, background);
	}
	ImGui::TableNextColumn();
	DrawTreeLabel(node, depth, guides, last);

	if (!node.file && ImGui::IsItemClicked())
	{
		if (resourceGUIClosedFolders.contains(node.path)) resourceGUIClosedFolders.erase(node.path);
		else resourceGUIClosedFolders.insert(node.path);
	}

	ImGui::TableNextColumn();
	bool preload = resourceGUISettings.Get(node.path);
	if (node.file)
	{
		ImGui::TextDisabled("%s", preload ? "ON" : "OFF");
	}
	else if (ImGui::Checkbox("##Preload", &preload))
	{
		res = true;

		try
		{
			auto nextSettings = resourceGUISettings;
			nextSettings.Set(node.path, preload);
			const auto source = ResourceManager::GetResourceRoot();
			if (source.empty()) throw std::runtime_error("Source Resources was not found");
			SaveResourceFile(source / "ResourceSettings.ini", [&](const std::filesystem::path& destination) {
				nextSettings.Save(destination);
			});
			resourceGUISettings = std::move(nextSettings);
			resourceGUIMessage.clear();
		}
		catch (const std::exception& error)
		{
			resourceGUIMessage = error.what();
		}
	}

	if (resourceGUIClosedFolders.contains(node.path))
	{
		ImGui::PopID();
		return res;
	}

	size_t childIndex = 0;
	for (auto& childEntry : node.children)
	{
		ResourceTreeNode& child = childEntry.second;
		++childIndex;
		const bool childLast = childIndex == node.children.size();
		std::vector<bool> childGuides = guides;
		if (depth > 0)
		{
			childGuides.push_back(!last);
		}
		res = DrawCacheTreeNode(child, depth + 1, childGuides, childLast);
	}
	ImGui::PopID();

	return res;
}

bool ResourceManager::DrawGUI()
{
	bool res = false;

	if (!resourceGUIInitialized) ReloadResourceList();
	if (!resourceGUIMessage.empty())
	{
		ImGui::TextWrapped("%s", resourceGUIMessage.c_str());
	}
	constexpr auto flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
		ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY;
	if (!ImGui::BeginTable("ResourceList", 2, flags, {0, -1})) return res;
	ImGui::TableSetupColumn("名前", ImGuiTableColumnFlags_WidthStretch);
	ImGui::TableSetupColumn("事前読み込み", ImGuiTableColumnFlags_WidthFixed, 125.0f);
	ImGui::TableSetupScrollFreeze(0, 1);
	ImGui::TableHeadersRow();

	ResourceTreeNode root{"Resources", "Resources"};
	for (const auto& path : resourceGUIPaths)
	{
		AddResourceTreePath(root, path);
	}
	for (auto& [key, child] : root.children)
		res = DrawCacheTreeNode(child, 0, {}, true);
	ImGui::EndTable();
	return res;
}
#endif
