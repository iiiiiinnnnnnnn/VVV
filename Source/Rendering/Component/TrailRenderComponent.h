#pragma once

#include "Core/Foundation/Property.h"

#include <deque>

#include "Application/Time/Clock.h"
#include "Core/Object/Component.h"
#include "Resource/VMDLModel.h"

class TrailRenderComponent : public Component
{
public:
    TrailRenderComponent(
        Object* owner,
        VMDLModel* model,
        int   nodeIndex,
        Color color = {1.0f, 0.9f, 0.3f, 1.0f},
        float rootOffset = 0.0f,
        float tipOffset = -1.0f,
        float tipRatio = 1.0f,
        float lifeTime   = 0.5f,
        int   maxPoints  = 40,
        Vector3 offsetAngle = {0, 0, 0});
	TrailRenderComponent(
		Object* owner,
		VMDLModel* model,
		int nodeIndex,
		const Vector3& rootOffset,
		const Vector3& tipOffset,
		Color color,
		float tipRatio = 1.0f,
		float lifeTime = 0.5f,
		int maxPoints = 40,
		Vector3 offsetAngle = {0, 0, 0},
		const Matrix& componentTransform = Matrix::Identity);

    void LateUpdate() override;
    void Render(const RenderContext& rc);
    void RenderTrail(const RenderContext& rc);
	const char* GetDebugName() const override { return ICON_FA_MAGIC " 軌跡描画"; }

    struct TrailPoint
    {
        Vector3 root;
        Vector3 tip;
        Vector3 tipFull;
        Stopwatch age;
    };
    GETTER(points)
    GETTER(lifeTime)

    void StartTrail() { stopping = false; }
	void StopTrail() { stopping = true; }
	void ResetTrail();
	GETTER(useUnscaledTime)

private:
    void BuildTrailVertices();

    VMDLModel* model;
    int   nodeIndex;
	Vector3 rootOffset;
	Vector3 tipOffset;
    float tipRatio;
    float lifeTime;
    int   maxPoints;

	Vector3 offsetAngle;
	Matrix componentTransform = Matrix::Identity;

    // trail cbuffer data
    Color color;

    bool stopping = false;
	bool useUnscaledTime = false;

    std::deque<TrailPoint> points;

    static constexpr float SAMPLE_INTERVAL = 0.01f;
    Countdown sampleTimer{SAMPLE_INTERVAL};

	// インスペクタ
	ImGui::bynder_view<Color> colorView{this, "Color", color, true, ImGui::FlagType::standard};
	ImGui::bynder_text nodeText{this, "Node Index", [this] { return std::format("{}", nodeIndex); }};
	ImGui::bynder_text lifeText{this, "Life Time", [this] { return lifeTime; }, ImGui::FlagType::seconds};
	ImGui::bynder_text maxPointsText{this, "Max Points", [this] { return std::format("{}", maxPoints); }};
	ImGui::bynder_text pointsText{this, "Points", [this] { return std::format("{}", points.size()); }};
	ImGui::bynder_text rootOffsetText{this, "Root Offset", [this] { return std::format("{:.3f}, {:.3f}, {:.3f}", rootOffset.x, rootOffset.y, rootOffset.z); }};
	ImGui::bynder_text tipOffsetText{this, "Tip Offset", [this] { return std::format("{:.3f}, {:.3f}, {:.3f}", tipOffset.x, tipOffset.y, tipOffset.z); }};
	ImGui::bynder_text tipRatioText{this, "Tip Ratio", [this] { return std::format("{:.2f}", tipRatio); }};
	ImGui::bynder_text angleText{this, "Offset Angle", [this] { return std::format("{:.3f}, {:.3f}, {:.3f}", offsetAngle.x, offsetAngle.y, offsetAngle.z); }};

public:
	SETTER(useUnscaledTime)
};
