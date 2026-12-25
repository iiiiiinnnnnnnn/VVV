#pragma once

#include "Application/Time/Clock.h"
#include "Resource/Texture.h"
#include "Core/Object/Component.h"
#include "Rendering/Core/RenderContext.h"

// ジオメトリシェーダーで板にするパーティクル
class ParticleSystem
{
public:
	ParticleSystem(ID3D11Device* device, Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> shaderResourceView,
		int komax = 1, int komay = 1, int num = 1000);

	void Update();
	void Render(const RenderContext& rc);

	// 空いている枠に 1 つ出す
	void Set(
		int type,
		float timer,
		Vector3 p,
		Vector3 v = Vector3(0.0f, 0.0f, 0.0f),
		Vector3 f = Vector3(0.0f, 0.0f, 0.0f),
		Vector2 size = Vector2(1.0f, 1.0f),
		bool anime = false,
		float animeSpeed = 24.0f,
		Color color = Color(0.35f, 0.9f, 1.0f, 1.0f),
		float fadeInDuration = 0.0f,
		float fadeOutDuration = 0.0f);

private:
	struct Vertex
	{
		Vector3 position;
		Vector2 texcoord; // 大きさを入れている
		Color color;
		Vector4 param;    // y コマ番号、z 横コマ数、w 縦コマ数
	};

	struct ParticleData
	{
		float type; // コマ番号、負なら空き

		// 動き
		Vector3 position;
		Vector3 velocity;
		Vector3 acceleration;

		// 見た目
		Vector2 size;
		Color color;
		float alpha;

		// 寿命とフェード
		Countdown lifetime{0.0f};
		float fadeInDuration;
		float fadeOutDuration;

		// コマアニメ
		bool anime;
		float animeSpeed;
	};

	struct Constants
	{
		Matrix viewProjection;
		Vector3 cameraRight;
		float dummy0;
		Vector3 cameraUp;
		float dummy1;
	};

	// パーティクル
	std::vector<ParticleData> particles;
	std::vector<Vertex> vertices; // 頂点バッファへの転送用

	// テクスチャの分割数
	int komax;
	int komay;

	// 描画
	std::unique_ptr<Gpu::VertexBuffer> vertexBuffer;
	std::unique_ptr<Gpu::ConstantBuffer> constantBuffer;
	std::unique_ptr<Gpu::VertexShader> vertexShader;
	std::unique_ptr<Gpu::GeometryShader> geometryShader;
	std::unique_ptr<Gpu::PixelShader> pixelShader;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> shaderResourceView;
};
