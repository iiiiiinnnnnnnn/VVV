#pragma once

#include "Core/Foundation/Property.h"

#include <DirectXMath.h>

#pragma push_macro("Log")
#undef Log
#include <Effekseer.h>
#pragma pop_macro("Log")

class EffectManager;

// エフェクト
class Effect
{
public:
	~Effect();

	// 再生
	Effekseer::Handle Play(const Vector3& position, float scale = 1.0f);
	void SetBillboard(bool value);
	IS(billboard)

	// 停止
	void Stop(Effekseer::Handle handle);
	void StopRoot(Effekseer::Handle handle);

	// 座標設定
	void SetPosition(Effekseer::Handle handle, const Vector3& position);

	// スケール設定
	void SetScale(Effekseer::Handle handle, const Vector3& scale);
	void Set_alpha(Effekseer::Handle handle, float alpha);
	void SetTransform(Effekseer::Handle handle, const Matrix& transform);
	bool Is_valid() const { return effekseerEffect != nullptr; }

private:
	friend class EffectManager;
	Effect(const void* data, size_t size);

	Effekseer::EffectRef effekseerEffect = nullptr;
	bool billboard = false;
};
