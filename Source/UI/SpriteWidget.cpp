#include "SpriteWidget.h"

#include "Resource/ResourceManager.h"
#include "Rendering/Core/Graphics.h"

SpriteWidget::SpriteWidget(const std::string& name, std::filesystem::path spritePath,
	WidgetShaderId shaderId, const Color& color, WidgetRenderParams renderParams)
	: Widget(name), spritePath(std::move(spritePath)),
	shaderId(shaderId), color(color), renderParams(std::move(renderParams))
{
}

SpriteWidget::SpriteWidget(const std::string& name, std::shared_ptr<Texture> texture,
	WidgetShaderId shaderId, const Color& color, WidgetRenderParams renderParams)
	: Widget(name), texture(std::move(texture)), shaderId(shaderId),
	color(color), renderParams(std::move(renderParams))
{
}

void SpriteWidget::OnAwake()
{
	if (!texture && !spritePath.empty())
		texture = ResourceManager::Instance().LoadTexture(spritePath.generic_string());
}

void SpriteWidget::OnRender(const RenderContext&)
{
	DrawSprite(Vector2::Zero, color, shaderId, &renderParams);
}

void SpriteWidget::DrawShadow(const RenderContext&, const Vector2& offset, const Color& shadowColor)
{
	Color tint = shadowColor;
	tint.w *= color.w;
	DrawSprite(offset, tint, WidgetShaderId::Base, nullptr);
}

void SpriteWidget::DrawSprite(const Vector2& offset, const Color& drawColor,
	WidgetShaderId drawShader, const WidgetRenderParams* params)
{
	if (!texture || drawColor.w <= 0.0f) return;

	const float fill = std::clamp(horizontalFill, 0.0f, 1.0f);
	if (fill <= 0.0f) return;

	const Vector2 textureSize(
		static_cast<float>(texture->Get_width()),
		static_cast<float>(texture->Get_height()));
	Vector2 sourceTopLeft = useSourceRect ? sourcePosition : Vector2::Zero;
	Vector2 sourceExtent = useSourceRect ? sourceSize : textureSize;
	sourceTopLeft.x = std::clamp(sourceTopLeft.x, 0.0f, textureSize.x);
	sourceTopLeft.y = std::clamp(sourceTopLeft.y, 0.0f, textureSize.y);
	sourceExtent.x = std::clamp(sourceExtent.x, 0.0f, textureSize.x - sourceTopLeft.x);
	sourceExtent.y = std::clamp(sourceExtent.y, 0.0f, textureSize.y - sourceTopLeft.y);
	if (sourceExtent.x <= 0.0f || sourceExtent.y <= 0.0f) return;

	Game::Graphics::Instance().GetSpriteRenderer()->Draw(
		drawShader, texture,
		{offset.x, offset.y, 0.0f},
		{rect.size.x * fill, rect.size.y},
		sourceTopLeft,
		{sourceExtent.x * fill, sourceExtent.y},
		0.0f,
		drawColor,
		params);
}

void SpriteWidget::OnDrawGUI()
{
	if (texture)
		ImGui::Text("テクスチャ: %s", texture->Get_shaderResourceView() ? "読み込み済み" : "未読み込み");
	else
		ImGui::Text("テクスチャ: なし");

	ImGuiToolKit::ColorEdit4("色", &color.x);

	static constexpr const char* shaderNames[] = {
		"標準", "ガウスぼかし", "ビネット", "ディゾルブ", "波"
	};
	int selectedShader = static_cast<int>(shaderId);
	if (ImGui::Combo("シェーダー", &selectedShader, shaderNames, IM_ARRAYSIZE(shaderNames)))
		shaderId = static_cast<WidgetShaderId>(selectedShader);

	switch (shaderId)
	{
	case WidgetShaderId::Vignette:
		ImGui::DragFloat2("中心位置", &renderParams.vignette.center.x, 0.01f, 0.0f, 1.0f);
		ImGui::SliderFloat("暗くする強さ", &renderParams.vignette.intensity, 0.0f, 5.0f);
		ImGui::SliderFloat("境界のなだらかさ", &renderParams.vignette.smoothness, 0.01f, 10.0f);
		ImGui::Checkbox("角を丸くする", &renderParams.vignette.rounded);
		ImGui::SliderFloat("丸み", &renderParams.vignette.roundness, 0.1f, 8.0f);
		break;

	case WidgetShaderId::Dissolve:
		ImGui::SliderFloat("消える割合", &renderParams.dissolve.amount, 0.0f, 1.0f);
		ImGui::DragFloat("マスクの大きさ", &renderParams.dissolve.maskScale, 0.01f, 0.01f, 10.0f);
		ImGui::SliderFloat("境界の柔らかさ", &renderParams.dissolve.softness, 0.0f, 0.5f);
		ImGui::Checkbox("テクスチャの透明度を使う", &renderParams.dissolve.useTextureAlpha);
		ImGui::TextDisabled(renderParams.dissolve.mask ? "マスク: 設定済み" : "マスク: 未設定");
		break;

	case WidgetShaderId::Wave:
		ImGui::DragFloat("波の速度", &renderParams.wave.speed, 0.1f, -20.0f, 20.0f);
		ImGui::DragFloat("波の細かさ", &renderParams.wave.frequency, 0.001f, 0.0f, 1.0f, "%.3f");
		ImGui::SliderFloat("透明度の下限", &renderParams.wave.minAlpha, 0.0f, 1.0f);
		break;

	case WidgetShaderId::Base:
	case WidgetShaderId::GaussianFilter:
		ImGui::TextDisabled("調整項目はありません");
		break;

	case WidgetShaderId::EnumCount:
		break;
	}

	ImGui::SliderFloat("横方向の表示割合", &horizontalFill, 0.0f, 1.0f);
}
