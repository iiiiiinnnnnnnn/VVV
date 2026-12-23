#pragma once

#include <memory>
#include <type_traits>
#include <utility>

#include "Core/Foundation/Property.h"

#include "Core/Object/Object.h"
#include "Core/Object/RectTransform.h"

class WidgetManager;
class WidgetGroup;

class Widget : public Object
{
  public:
	Widget(const std::string& name = "", const std::string& tag = "", bool active = true,
		const RectTransform& transform = {});
	~Widget() override;

	static void Register(std::shared_ptr<Widget> object);

	template <typename T = Widget, typename... Args> static std::shared_ptr<T> Create(Args&&... args)
	{
		static_assert(std::is_base_of_v<Widget, T>, "TはWidgetを継承してください");

		auto object = std::make_shared<T>(std::forward<Args>(args)...);
		Register(object);

		return object;
	}

	void Awake() override;
	void Uninit();
	void Destroy(float delay = 0.0f) override;

	RectTransform rect;

	// テクスチャの有無に依存しない、回転を考慮した矩形の当たり判定。
	bool ContainsPoint(const Vector2& point) const;

	// オーバーライドする必要があるやつだけ(rect transform割り込み)
	void Render(const RenderContext& rc) override;
	Matrix Get_worldTransform() const;
	float GetWorldAlpha() const;
	Vector2 GetWorldCenter() const;
	bool ScreenToLocal(const Vector2& screen, Vector2& local) const;
	bool SetScreenPosition(const Vector2& screen);
	GETTER(parent)

	void Update() override;
	void DrawGUI() override;
	RectTransform* GetRectTransform()
	{
		return &rect;
	}
	const RectTransform* GetRectTransform() const
	{
		return &rect;
	}

	virtual void DrawShadow(const RenderContext& rc, const Vector2& offset, const Color& color)
	{
	}

  protected:
	friend class WidgetManager;
	friend class WidgetGroup;
	WidgetManager* widgetManager = nullptr;

  private:
	WidgetGroup* parent = nullptr;

};
