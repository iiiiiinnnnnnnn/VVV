#include "LightManager.h"

#include <ProfileKit/ProfileKit.h>

#include "IconsFontAwesome5.h"
#include "../Shader/LightData.h"
#include "Rendering/Core/Graphics.h"
#include "Rendering/Renderer/ShapeRenderer.h"
#include "Rendering/Renderer/PrimitiveRenderer.h"

LightManager::LightManager()
{
	ClearLights();
}

int LightManager::GetLightCount() const
{
	const auto count = [](const auto& lights) {
		return static_cast<int>(std::count_if(lights.begin(), lights.end(),
			[](const auto& light) { return !light.IsPendingDestroy(); }));
	};

	int total = count(directionalLights) + count(pointLights) + count(spotLights) + count(areaLights);
	for (const auto& weakLight : attachedPointLights)
		if (const auto light = weakLight.lock(); light && !light->IsPendingDestroy()) ++total;
	return total;
}

void LightManager::ClearLights()
{
	directionalLights.clear();
	pointLights.clear();
	spotLights.clear();
	areaLights.clear();
	attachedPointLights.clear();

	AddDirectionalLight();
}

DirectionalLight* LightManager::AddDirectionalLight()
{
	if (!CanAddLight()) return nullptr;

	directionalLights.emplace_back();
	directionalLights.back().Awake();
	directionalLights.back().Start();

	return &directionalLights.back();
}

PointLight* LightManager::AddPointLight()
{
	if (!CanAddLight()) return nullptr;

	pointLights.emplace_back();
	pointLights.back().Awake();
	pointLights.back().Start();

	return &pointLights.back();
}

bool LightManager::RegisterAttachedPointLight(const std::shared_ptr<PointLight>& light)
{
	if (!light || light->IsPendingDestroy()) return false;

	for (const auto& existing : attachedPointLights)
		if (existing.lock() == light) return true;
	if (!CanAddLight()) return false;

	light->Awake();
	light->Start();
	attachedPointLights.emplace_back(light);

	return true;
}

SpotLight* LightManager::AddSpotLight()
{
	if (!CanAddLight()) return nullptr;

	spotLights.emplace_back();
	spotLights.back().Awake();
	spotLights.back().Start();

	return &spotLights.back();
}

AreaLight* LightManager::AddAreaLight()
{
	if (!CanAddLight()) return nullptr;

	areaLights.emplace_back();
	areaLights.back().Awake();
	areaLights.back().Start();

	return &areaLights.back();
}

void LightManager::Update()
{
	PROFILE_FUNCTION();
	std::erase_if(attachedPointLights, [](const auto& light) { return light.expired(); });
	for (auto& light : directionalLights)
		if (!light.IsPendingDestroy()) light.Update();

	for (PointLight& pointLight : pointLights)
	{
		if (!pointLight.IsPendingDestroy()) pointLight.Update();
	}
	for (const auto& weakLight : attachedPointLights)
	{
		if (const auto light = weakLight.lock(); light && !light->IsPendingDestroy()) light->Update();
	}

	for (SpotLight& spotLight : spotLights)
	{
		if (!spotLight.IsPendingDestroy()) spotLight.Update();
	}

	for (AreaLight& areaLight : areaLights)
	{
		if (!areaLight.IsPendingDestroy()) areaLight.Update();
	}
}

void LightManager::Render(const RenderContext& rc)
{
	PROFILE_FUNCTION();
	for (auto& light : directionalLights)
		if (!light.IsPendingDestroy()) light.Render(rc);

	for (PointLight& pointLight : pointLights)
	{
		if (!pointLight.IsPendingDestroy()) pointLight.Render(rc);
	}
	for (const auto& weakLight : attachedPointLights)
	{
		if (const auto light = weakLight.lock(); light && !light->IsPendingDestroy()) light->Render(rc);
	}
	for (SpotLight& spotLight : spotLights)
	{
		if (!spotLight.IsPendingDestroy()) spotLight.Render(rc);
	}
	for (AreaLight& areaLight : areaLights)
	{
		if (!areaLight.IsPendingDestroy()) areaLight.Render(rc);
	}
}

void LightManager::DrawDebug() const
{
	PROFILE_FUNCTION();
	ShapeRenderer* renderer = Game::Graphics::Instance().GetShapeRenderer();
	PrimitiveRenderer* primitiveRenderer = Game::Graphics::Instance().GetPrimitiveRenderer();
	if (!renderer || !primitiveRenderer) return;

	for (const PointLight& pointLight : pointLights)
	{
		if (!pointLight.Is_active() || pointLight.IsPendingDestroy()) continue;

		Color color = pointLight.Get_color();
		color.w = 1.0f;
		renderer->DrawSphere(pointLight.transform.position, 0.15f, color);
		renderer->DrawSphere(pointLight.transform.position, pointLight.Get_range(), color);
	}
	for (const auto& weakLight : attachedPointLights)
	{
		const auto pointLight = weakLight.lock();
		if (!pointLight || !pointLight->Is_active() || pointLight->IsPendingDestroy()) continue;

		Color color = pointLight->Get_color();
		color.w = 1.0f;
		renderer->DrawSphere(pointLight->transform.position, 0.15f, color);
		renderer->DrawSphere(pointLight->transform.position, pointLight->Get_range(), color);
	}

	for (const AreaLight& areaLight : areaLights)
	{
		if (!areaLight.Is_active() || areaLight.IsPendingDestroy()) continue;

		const Color color(1.0f, 0.55f, 0.05f, 1.0f);
		const Vector3 angle = areaLight.transform.rotation.ToEuler();

		const float halfWidth = std::max(areaLight.Get_width(), 0.0f) * 0.5f;
		const float halfHeight = std::max(areaLight.Get_height(), 0.0f) * 0.5f;
		const float range = std::max(areaLight.Get_range(), 0.0f);

		renderer->DrawBox(
			areaLight.transform.position, angle, Vector3(halfWidth, halfHeight, 0.025f), color);

		Color rangeColor = color;
		rangeColor.w = 0.45f;
		const Vector3 rangeEnd = areaLight.transform.position - areaLight.transform.GetForward() * range;
		primitiveRenderer->DrawLine(areaLight.transform.position, rangeEnd, color, rangeColor);
		renderer->DrawSphere(rangeEnd, 0.1f, color);
	}
}

void LightManager::DrawGUI()
{
	const auto visibleLightCount = [](const auto& lights) {
		return static_cast<int>(std::count_if(lights.begin(), lights.end(),
			[](const auto& light) { return !light.IsPendingDestroy(); }));
	};

	ImGui::Text("Lights: %d / %d", GetLightCount(), LightData::MaxLights);
	// 環境光
	if (ImGui::CollapsingHeader(ICON_FA_SUN " " "環境光", ImGuiTreeNodeFlags_DefaultOpen))
	{
		ImGuiToolKit::ColorEdit4("環境光の色", &ambientColor.x, ImGuiColorEditFlags_Float);
	}

	// ディレクショナルライト
	if (ImGui::CollapsingHeader(ICON_FA_SUN " " "ディレクショナルライト", ImGuiTreeNodeFlags_DefaultOpen))
	{
		ImGui::BeginDisabled(!CanAddLight());
		if (ImGui::Button("Add Directional Light")) AddDirectionalLight();
		ImGui::EndDisabled();
		for (auto& directionalLight : directionalLights)
		{
			if (directionalLight.IsPendingDestroy()) continue;
			ImGui::PushID(&directionalLight);
			directionalLight.DrawGUI();
			ImGui::PopID();
		}
	}

	// ポイントライト一覧
	if (ImGui::CollapsingHeader(ICON_FA_LIGHTBULB " " "ポイントライト", ImGuiTreeNodeFlags_DefaultOpen))
	{
		ImGui::Text("個数: %d / %d", visibleLightCount(pointLights),
			LightData::MaxPointLights);
		const int attachedCount = static_cast<int>(std::count_if(attachedPointLights.begin(),
			attachedPointLights.end(), [](const auto& light) { return !light.expired(); }));
		if (attachedCount > 0) ImGui::Text("VMDL付属: %d", attachedCount);

		for (int i = 0; i < static_cast<int>(pointLights.size()); ++i)
		{
			if (pointLights[i].IsPendingDestroy()) continue;

			ImGui::PushID(&pointLights[i]);
			const std::string label = std::string(ICON_FA_LIGHTBULB " ") + pointLights[i].Get_name() + "###PointLight";
			if (ImGui::TreeNodeEx(label.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth))
			{
				pointLights[i].DrawGUI();
				ImGui::TreePop();
			}
			ImGui::PopID();
		}
	}

	// スポットライト一覧
	if (ImGui::CollapsingHeader(ICON_FA_LIGHTBULB " " "スポットライト", ImGuiTreeNodeFlags_DefaultOpen))
	{
		ImGui::Text("個数: %d / %d", visibleLightCount(spotLights),
			LightData::MaxSpotLights);

		for (int i = 0; i < static_cast<int>(spotLights.size()); ++i)
		{
			if (spotLights[i].IsPendingDestroy()) continue;

			ImGui::PushID(&spotLights[i]);
			const std::string label = std::string(ICON_FA_LIGHTBULB " ") + spotLights[i].Get_name() + "###SpotLight";
			if (ImGui::TreeNodeEx(label.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth))
			{
				spotLights[i].DrawGUI();
				ImGui::TreePop();
			}
			ImGui::PopID();
		}
	}

	// エリアライト一覧
	if (ImGui::CollapsingHeader(ICON_FA_LIGHTBULB " " "エリアライト", ImGuiTreeNodeFlags_DefaultOpen))
	{
		ImGui::Text("個数: %d / %d", visibleLightCount(areaLights),
			LightData::MaxAreaLights);

		for (int i = 0; i < static_cast<int>(areaLights.size()); ++i)
		{
			if (areaLights[i].IsPendingDestroy()) continue;

			ImGui::PushID(&areaLights[i]);
			const std::string label = std::string(ICON_FA_LIGHTBULB " ") + areaLights[i].Get_name() + "###AreaLight";
			if (ImGui::TreeNodeEx(label.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth))
			{
				areaLights[i].DrawGUI();
				ImGui::TreePop();
			}
			ImGui::PopID();
		}
	}
}

// コンスタントバッファで使うLightDataに変換
LightData LightManager::Convert() const
{
	LightData cbLightData{};

	cbLightData.ambientColor = ambientColor;

	int remainingLights = LightData::MaxLights;
	for (const auto& directionalLight : directionalLights)
	{
		if (!directionalLight.Is_active() || directionalLight.IsPendingDestroy()) continue;
		if (remainingLights <= 0) break;
		Vector3 direction = Vector3::TransformNormal(
			Vector3::UnitZ, Matrix::CreateFromQuaternion(directionalLight.transform.rotation));
		if (direction.LengthSquared() > 0.000001f) direction.Normalize();
		else direction = Vector3::UnitZ;
		auto& light = cbLightData.directionalLights[cbLightData.directionalLightCount++];
		light.direction = direction;
		light.color = directionalLight.Get_color();
		light.color.w = directionalLight.Get_intensity();
		--remainingLights;
	}

	// Point Lights
	for (const PointLight& pointLight : pointLights)
	{
		if (!pointLight.Is_active() || pointLight.IsPendingDestroy())
		{
			continue;
		}

		if (remainingLights <= 0)
		{
			break;
		}

		LightData::PointLight& cbPointLight =
			cbLightData.pointLights[cbLightData.pointLightCount];

		cbPointLight.position = pointLight.transform.position;

		cbPointLight.color = pointLight.Get_color();

		cbPointLight.color.w = pointLight.Get_intensity();

		cbPointLight.range = pointLight.Get_range();

		++cbLightData.pointLightCount;
		--remainingLights;
	}
	for (const auto& weakLight : attachedPointLights)
	{
		const auto pointLight = weakLight.lock();
		if (!pointLight || !pointLight->Is_active() || pointLight->IsPendingDestroy()) continue;
		if (remainingLights <= 0) break;

		LightData::PointLight& cbPointLight =
			cbLightData.pointLights[cbLightData.pointLightCount];
		cbPointLight.position = pointLight->transform.position;
		cbPointLight.color = pointLight->Get_color();
		cbPointLight.color.w = pointLight->Get_intensity();
		cbPointLight.range = pointLight->Get_range();
		++cbLightData.pointLightCount;
		--remainingLights;
	}

	// Spot Lights
	for (const SpotLight& spotLight : spotLights)
	{
		if (!spotLight.Is_active() || spotLight.IsPendingDestroy())
		{
			continue;
		}

		if (remainingLights <= 0)
		{
			break;
		}

		LightData::SpotLight& cbSpotLight = cbLightData.spotLights[cbLightData.spotLightCount];

		Vector3 direction = Vector3::TransformNormal(
			Vector3::UnitZ, Matrix::CreateFromQuaternion(spotLight.transform.rotation));

		if (direction.LengthSquared() > 0.000001f)
		{
			direction.Normalize();
		}
		else
		{
			direction = Vector3::UnitZ;
		}

		cbSpotLight.position = spotLight.transform.position;

		cbSpotLight.direction = direction;

		cbSpotLight.color = spotLight.Get_color();

		cbSpotLight.color.w = spotLight.Get_intensity();

		cbSpotLight.range = spotLight.Get_range();

		cbSpotLight.innerConeAngle = spotLight.Get_innerConeAngle();

		cbSpotLight.outerConeAngle = spotLight.Get_outerConeAngle();

		++cbLightData.spotLightCount;
		--remainingLights;
	}

	// Area Lights
	for (const AreaLight& areaLight : areaLights)
	{
		if (!areaLight.Is_active() || areaLight.IsPendingDestroy())
		{
			continue;
		}

		if (remainingLights <= 0)
		{
			break;
		}

		LightData::AreaLight& cbAreaLight = cbLightData.areaLights[cbLightData.areaLightCount];

		Matrix rotationMatrix = Matrix::CreateFromQuaternion(areaLight.transform.rotation);

		Vector3 direction = Vector3::TransformNormal(Vector3::UnitZ, rotationMatrix);

		Vector3 right = Vector3::TransformNormal(Vector3::UnitX, rotationMatrix);

		if (direction.LengthSquared() > 0.000001f)
		{
			direction.Normalize();
		}
		else
		{
			direction = Vector3::UnitZ;
		}

		if (right.LengthSquared() > 0.000001f)
		{
			right.Normalize();
		}
		else
		{
			right = Vector3::UnitX;
		}

		cbAreaLight.position = areaLight.transform.position;

		cbAreaLight.direction = direction;

		cbAreaLight.right = right;

		cbAreaLight.width = areaLight.Get_width();

		cbAreaLight.height = areaLight.Get_height();

		cbAreaLight.range = areaLight.Get_range();

		cbAreaLight.color = areaLight.Get_color();

		cbAreaLight.color.w = areaLight.Get_intensity();

		++cbLightData.areaLightCount;
		--remainingLights;
	}

	return cbLightData;
}
