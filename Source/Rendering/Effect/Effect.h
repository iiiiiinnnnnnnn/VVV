#pragma once

#include "Core/Foundation/Property.h"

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

	bool Is_valid() const { return effekseerEffect != nullptr; }

	// 再生と停止
	Effekseer::Handle Play(const Vector3& position, float scale = 1.0f);
	void Stop(Effekseer::Handle handle);
	void StopRoot(Effekseer::Handle handle);

	// 再生中の設定
	void SetTransform(Effekseer::Handle handle, const Matrix& transform);
	void SetPosition(Effekseer::Handle handle, const Vector3& position);
	void SetScale(Effekseer::Handle handle, const Vector3& scale);
	void Set_alpha(Effekseer::Handle handle, float alpha);

	// ビルボード
	void SetBillboard(bool value);
	IS(billboard)

private:
	friend class EffectManager;
	Effect(const void* data, size_t size);

	Effekseer::EffectRef effekseerEffect = nullptr;
	bool billboard = false;
};
