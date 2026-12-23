#include "VmdlComponentEditor.h"
#include "Gameplay/Scene/VmdlEditorScene.h"

bool VmdlCameraShakeEditor::DrawGUI(VmdlEditorScene& scene, int nodeIndex, bool openSelectedComponent)
{
	using AttachedComponentType = VmdlEditorScene::AttachedComponentType;

	bool duplicatePending = false;
	auto& presentation = scene.model->Get_vmdlPresentationData();
	int deleteCameraShake = -1;

	for (int i = 0; i < VmdlComponentEditor::Count(presentation.cameraShakes); ++i)
	{
		auto& value = presentation.cameraShakes[i];
		if (value.nodeIndex != nodeIndex || scene.selectedComponentType != AttachedComponentType::CameraShake ||
			scene.selectedComponentIndex != i)
			continue;
		ImGui::PushID(7000 + i);

		const bool selected =
			scene.selectedComponentType == AttachedComponentType::CameraShake && scene.selectedComponentIndex == i;
		if (selected && openSelectedComponent) ImGui::SetNextItemOpen(true, ImGuiCond_Always);
		if (ImGui::TreeNodeEx(ICON_FA_CAMERA " "
											 "カメラシェイク",
				selected ? ImGuiTreeNodeFlags_Selected : 0))
		{
			bool changed = ImGui::InputText("名前", &value.name);
			if (changed) value.name = StringUtil::ToUpper(value.name);
			changed |= VmdlComponentEditor::DrawTransform(*scene.model, value.transform);
			changed |= ImGui::DragFloat("効果範囲", &value.range, 0.1f, 0.01f, 10000.0f);

			const bool oldMode = value.distanceAttenuation;
			VmdlComponentEditor::DrawDistanceMode(value.distanceAttenuation);
			changed |= oldMode != value.distanceAttenuation;
			changed |= ImGuiToolKit::DragDelayFloat("継続時間", &value.duration, 0.05f, 0.01f, 30.0f);
			changed |= ImGui::DragFloat("揺れの強さ", &value.intensity, 0.005f, 0.0f, 10.0f);
			value.range = std::max(0.01f, value.range);
			value.duration = std::max(0.01f, value.duration);
			value.intensity = std::max(0.0f, value.intensity);
			if (changed) scene.MarkDirty();
			if (ImGui::Button(ICON_FA_TRASH "##DeleteComponent")) deleteCameraShake = i;
			if (ImGui::IsItemHovered()) ImGui::SetTooltip("削除");
			ImGui::SameLine();
			if (ImGui::Button(ICON_FA_COPY "##DuplicateComponent")) duplicatePending = true;
			if (ImGui::IsItemHovered()) ImGui::SetTooltip("複製");
			ImGui::TreePop();
		}

		ImGui::PopID();
	}
	if (deleteCameraShake >= 0) scene.DeleteAttachedComponent(AttachedComponentType::CameraShake, deleteCameraShake);

	return duplicatePending;
}
