#include "Material.h"
#include "Core/Foundation/Console.h"

#include "MaterialManager.h"
#include "CommonBufferSlots.h"
#include "Application/Tools/Dialog.h"
#include "Rendering/Core/Graphics.h"
#include "Resource/ResourceManager.h"
#include "Resource/ResourcePath.h"

namespace
{
	bool DrawMaterialValue(const char* label, MaterialMap::Value& value, bool readOnly = false)
	{
		if (readOnly)
			if (const auto* matrix = std::get_if<Matrix>(&value))
			{
				if (ImGui::TreeNode(label))
				{
					for (const auto& row : matrix->m)
						ImGui::Text("%.4f  %.4f  %.4f  %.4f", row[0], row[1], row[2], row[3]);
					ImGui::TreePop();
				}
				return false;
			}
		if (readOnly) ImGui::BeginDisabled();
		const bool changed = std::visit(
			[&](auto& stored) -> bool {
				using T = std::decay_t<decltype(stored)>;
				if constexpr (std::is_same_v<T, bool>) return ImGui::Checkbox(label, &stored);
				else if constexpr (std::is_same_v<T, int>) return ImGui::InputInt(label, &stored);
				else if constexpr (std::is_same_v<T, uint32_t>) return ImGui::InputScalar(label, ImGuiDataType_U32, &stored);
				else if constexpr (std::is_same_v<T, float>) return ImGui::DragFloat(label, &stored, 0.01f);
				else if constexpr (std::is_same_v<T, Vector2>) return ImGui::DragFloat2(label, &stored.x, 0.01f);
				else if constexpr (std::is_same_v<T, Vector3>) return ImGui::DragFloat3(label, &stored.x, 0.01f);
				else if constexpr (std::is_same_v<T, Color>)
					return ImGui::ColorEdit4(label, &stored.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);
				else if constexpr (std::is_same_v<T, Vector4>)
				{
					const std::string name = label;
					if (name.find("color") != std::string::npos || name.find("Color") != std::string::npos)
						return ImGui::ColorEdit4(label, &stored.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);
					return ImGui::DragFloat4(label, &stored.x, 0.01f);
				}
				else if constexpr (std::is_same_v<T, MaterialSampler>)
				{
					int selected = static_cast<int>(stored);
					if (!ImGui::Combo(label, &selected, MaterialSamplerNames.data(), static_cast<int>(MaterialSamplerNames.size())))
						return false;
					stored = static_cast<MaterialSampler>(selected);

					return true;
				}
				else if constexpr (std::is_same_v<T, std::string>) return ImGui::InputText(label, &stored);
				else if constexpr (std::is_same_v<T, Matrix>)
				{
					bool changed = false;
					if (ImGui::TreeNode(label))
					{
						for (int row = 0; row < 4; ++row)
						{
							ImGui::PushID(row);
							changed |= ImGui::InputFloat4("##row", stored.m[row]);
							ImGui::PopID();
						}
						ImGui::TreePop();
					}
					return changed;
				}
				else
				{
					bool changed = false;
					ImGui::PushID(label);
					struct PopTextureId
					{
						~PopTextureId()
						{
							ImGui::PopID();
						}
					} popTextureId;
					ImGui::TextUnformatted(label);
					ImGui::TextDisabled("%s", stored.fileName.empty() ? (stored.assigned ? "埋め込み" : "なし") : stored.fileName.c_str());
					if (stored.view) ImGui::Image(reinterpret_cast<ImTextureID>(stored.view.Get()), ImVec2(64, 64));
					if (ImGui::Button("テクスチャを選択"))
					{
						std::string path;
						if (Dialog::OpenFileName(path, "Texture\0*.dds;*.png;*.jpg;*.jpeg;*.tga;*.bmp;*.hdr\0\0", "Material Texture") ==
							DialogResult::OK)
						{
							MaterialTexture replacement(std::make_shared<Texture>(Game::Graphics::Instance().GetDevice(), path.c_str(), true));
							replacement.fileName = ResourceManager::PortableResourcePath(ResourcePath::Path(path));
							stored = std::move(replacement);
							changed = true;
						}
					}
					ImGui::SameLine();
					if (ImGui::Button("解除"))
					{
						stored = MaterialTexture{};
						changed = true;
					}
					if (stored.assigned && stored.view)
					{
						ImGui::SameLine();
						if (ImGui::Button("DDSを書き出し"))
						{
							std::string path;
							if (Dialog::SaveFileName(path, "DDS Texture\0*.dds\0\0", "Export Material Texture", "dds") == DialogResult::OK)
							{
								const auto bytes = stored.CaptureDDS();
								std::ofstream output(ResourcePath::Path(path), std::ios::binary | std::ios::trunc);
								output.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
								output.close();
								if (!output) Console::LogThrow("マテリアルテクスチャの書き出しに失敗しました");
							}
						}
					}
					return changed;
				}
			},
			value);
		if (readOnly) ImGui::EndDisabled();
		return !readOnly && changed;
	}
}

bool Material::DrawGUI(const char* domain)
{
	auto& manager = MaterialManager::Instance();
	const auto previousCount = parameters.Get_values().size();
	const auto previousPath = shaderPath;
	manager.InitializeMaterial(*this);

	bool changed = previousCount != parameters.Get_values().size() || previousPath != shaderPath;
	ImGui::PushID(this);
	if (ImGui::BeginCombo("シェーダー", shaderPath.empty() ? "未割り当て" : shaderPath.c_str()))
	{
		for (const auto& [key, program] : manager.Get_shaders())
		{
			if (!program->IsDrawable() || (domain && program->domain != domain)) continue;
			const bool selected = shader == program;
			if (ImGui::Selectable(program->path.c_str(), selected))
			{
				shaderPath = program->path;
				manager.InitializeMaterial(*this);
				changed = true;
			}
			if (selected) ImGui::SetItemDefaultFocus();
		}
		ImGui::EndCombo();
	}
	if (!shader) ImGui::TextDisabled("対象フラグ付きCSOのリフレクションを取得できません");
	else if (!shader->IsDrawable()) ImGui::TextWrapped("描画設定: %s", shader->pipelineError.c_str());
	else if (domain && shader->domain != domain) ImGui::TextDisabled("このマテリアルの用途は描画対象と一致しません");

	if (ImGui::BeginCombo("マテリアルを読み込み", assetPath.empty() ? "選択" : assetPath.c_str()))
	{
		for (const auto& [path, material] : manager.Get_materials())
		{
			if (domain && (!material->shader || material->shader->domain != domain)) continue;
			if (ImGui::Selectable(path.c_str(), assetPath == path))
			{
				const auto slotName = name;
				*this = *material;
				name = slotName;
				changed = true;
			}
		}
		ImGui::EndCombo();
	}
	if (assetPath.empty())
	{
		assetPath = name.empty() ? "Material" : name;
		for (char& character : assetPath)
			if (std::string_view("<>:\"/\\|?*").find(character) != std::string_view::npos) character = '_';
		assetPath += ".vmat";
	}
	changed |= ImGui::InputText("保存先 (.vmat)", &assetPath);
	if (ImGui::Button("マテリアルを保存"))
	{
		try
		{
			manager.Save(*this, assetPath);
			editorError.clear();
		}
		catch (const std::exception& error)
		{
			editorError = error.what();
		}
	}
	if (!editorError.empty()) ImGui::TextWrapped("%s", editorError.c_str());

	int mode = static_cast<int>(alphaMode);
	const char* modes[] = {"不透明", "マスク", "ブレンド"};
	if (ImGui::Combo("アルファモード", &mode, modes, IM_ARRAYSIZE(modes)))
	{
		alphaMode = static_cast<AlphaMode>(mode);
		changed = true;
	}
	if (alphaMode == AlphaMode::Mask) changed |= ImGui::SliderFloat("アルファしきい値", &alphaCutoff, 0.0f, 1.0f);

	if (shader)
	{
		for (const auto* stage : shader->GetStages())
		{
			if (!stage) continue;
			ImGui::PushID(stage);
			ImGui::SeparatorText(stage->path.c_str());
			for (const auto& buffer : stage->reflection.Get_buffers())
			{
				if (buffer.readOnly) continue;
				if (!ImGui::TreeNodeEx(buffer.name.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) continue;
				std::unordered_set<std::string> readOnlyNames;
				for (const auto& parameter : buffer.parameters)
				{
					if (parameter.hidden) continue;
					if (parameter.readOnly)
					{
						const auto name = parameter.name.substr(0, parameter.name.find('['));
						if (readOnlyNames.insert(name).second) ImGui::TextDisabled("%s: エンジンから設定", name.c_str());
						continue;
					}
					auto* value = parameters.FindValue(parameter.name);
					if (!value || !parameter.Accepts(*value))
					{
						ImGui::TextDisabled("%s (%s): %s", parameter.name.c_str(), parameter.typeName.c_str(),
											parameter.defaultValue ? "保存値の型が一致しません" : "この型の編集には未対応です");
						continue;
					}
					changed |= DrawMaterialValue(parameter.name.c_str(), *value);
				}
				ImGui::TreePop();
			}
			if (!stage->reflection.Get_resources().empty() && ImGui::TreeNodeEx("テクスチャ・サンプラー", ImGuiTreeNodeFlags_DefaultOpen))
			{
				for (const auto& parameter : stage->reflection.Get_resources())
				{
					if (parameter.typeName == "Sampler" && parameter.readOnly) continue;
					if (parameter.readOnly)
					{
						ImGui::TextDisabled("%s (%s): エンジンから設定", parameter.name.c_str(), parameter.typeName.c_str());
						continue;
					}
					auto* value = parameters.FindValue(parameter.name);
					if (value && parameter.Accepts(*value))
					{
						try
						{
							changed |= DrawMaterialValue(parameter.name.c_str(), *value);
						}
						catch (const std::exception& error)
						{
							editorError = error.what();
						}
					}
					else ImGui::TextDisabled("%s: 保存値の型が一致しません", parameter.name.c_str());
				}
				ImGui::TreePop();
			}
			ImGui::PopID();
		}

		if (ImGui::TreeNode("共通コンスタントバッファ（読み取り専用）"))
		{
			for (const auto& buffer : manager.Get_sharedBuffers())
			{
				if (!ImGui::TreeNode(buffer.name.c_str())) continue;
				for (const auto& parameter : buffer.parameters)
				{
					if (parameter.hidden) continue;
					auto value = manager.ReadCommonParameter(parameter);
					if (value) DrawMaterialValue(parameter.name.c_str(), *value, true);
					else ImGui::TextDisabled("%s (%s): 値を取得できません", parameter.name.c_str(), parameter.typeName.c_str());
				}
				ImGui::TreePop();
			}
			for (const auto& buffer : shader->reflection.Get_buffers())
				if (buffer.readOnly && (buffer.slot < COMMON_CAMERA_SLOT || buffer.slot > COMMON_SHADOW_SLOT))
					ImGui::TextDisabled("%s: エンジンから設定", buffer.name.c_str());
			ImGui::TreePop();
		}
		if (ImGui::Button("無効なパラメーターを削除")) changed |= manager.RemoveInvalidParameters(*this) != 0;
	}
	ImGui::PopID();

	return changed;
}
