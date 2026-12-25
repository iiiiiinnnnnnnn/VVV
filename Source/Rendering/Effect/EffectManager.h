#pragma once

#include "Core/Foundation/Property.h"

#pragma push_macro("Log")
#undef Log
#include <Effekseer.h>
#include <EffekseerRendererDX11.h>
#pragma pop_macro("Log")

struct RenderContext;
class Effect;
class Camera;
class Object;

// エフェクトマネージャー
class EffectManager
{
private:
	EffectManager() {}
	~EffectManager() {}

public:
	static EffectManager& Instance()
	{
		static EffectManager instance;
		return instance;
	}

	// 全体
	void Initialize();
	void Finalize();
	void Update(const Camera* camera = nullptr);
	void Render(const RenderContext& rc);
	void Render2D(const RenderContext& rc);

	// 読み込み
	std::shared_ptr<Effect> LoadEffect(std::string_view path);
	static std::vector<std::string> GetEffectPaths();

	// 再生
	// 呼び出し元が消えても残る
	Effekseer::Handle PlayDetached(const std::shared_ptr<Effect>& effect, const Matrix& transform, bool billboard = false);
	Effekseer::Handle Play2D(const std::shared_ptr<Effect>& effect, const Vector2& screenPosition,
		float scale = 1.0f);
	static Matrix CreateBillboardTransform(const Matrix& source, const Matrix& view);

	GETTER(effekseerManager)
	GETTER(effekseerRenderer)

private:
	friend class Effect;

	struct EffectPlayback
	{
		const Effect* effect = nullptr;
		Effekseer::Handle handle = -1;
		Matrix transform = Matrix::Identity;
		bool billboard = false;
		int layer = 0; // 0 は 3D、1 は 2D
	};

	struct FogConstants
	{
		Matrix inverseViewProjection;
		Vector4 cameraPosition;
		Vector4 viewport;
		Vector4 parameters;
	};

	void InitializeFog();

	// 再生中の管理
	EffectPlayback* FindPlayback(const Effect* effect, Effekseer::Handle handle);
	void RegisterPlayback(const Effect* effect, Effekseer::Handle handle, bool billboard);
	void SetPlaybackTransform(const Effect* effect, Effekseer::Handle handle, const Matrix& transform);
	void SetPlaybackPosition(const Effect* effect, Effekseer::Handle handle, const Vector3& position);
	void SetPlaybackScale(const Effect* effect, Effekseer::Handle handle, const Vector3& scale);
	void SetBillboard(const Effect* effect, bool value);
	void StopPlayback(const Effect* effect, Effekseer::Handle handle);
	void ReleaseEffect(const Effect* effect);

	// Effekseer 本体
	Effekseer::ManagerRef effekseerManager = nullptr;
	EffekseerRenderer::RendererRef effekseerRenderer = nullptr;

	// 読み込んだファイル
	std::unordered_map<std::string, std::vector<uint8_t>> effectData;

	// 再生中
	std::vector<std::shared_ptr<Object>> playbackObjects;
	std::vector<EffectPlayback> effectPlaybacks;

	// フォグ
	std::unique_ptr<Gpu::ConstantBuffer> fogConstantBuffer;
};
