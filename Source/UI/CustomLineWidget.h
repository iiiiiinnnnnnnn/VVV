#pragma once

#include "Widget.h"

#include "Core/Foundation/Property.h"
#include "Resource/Texture.h"

class CustomLineWidget : public Widget
{
public:
	CustomLineWidget(const std::string& name = "", const std::vector<Vector2>& points = {},
		const Color& color = Color(1, 1, 1, 1), float lineWidth = 2.0f);
	void OnAwake() override;

	GETTER(points)
	void AddPoint(const Vector2& point) { points.push_back(point); }
	void ClearPoints() { points.clear(); }
	GETTER(color)
	GETTER(lineWidth)

protected:
	void OnRender(const RenderContext& rc) override;

private:
	void DrawLine(const Vector2& start, const Vector2& end);

	std::vector<Vector2> points;
	Color color;
	float lineWidth;
	std::shared_ptr<Texture> texture;

public:
	SETTER(color)
	SETTER(points)
	SETTER_VALUE(lineWidth, std::max(value, 0.0f))

private:
	// インスペクタ
	ImGui::bynder_view<Color> colorView{this, "線の色", color, true, ImGui::FlagType::standard};
	ImGui::bynder_view<float> widthView{this, "線の太さ", lineWidth, true, ImGui::FlagType::standard, {.speed = 0.1f, .min = 0.0f, .max = FLT_MAX}};
	void DrawPointList();
	ImGui::bynder_custom pointList{this, "点", [this] { DrawPointList(); }};
};
