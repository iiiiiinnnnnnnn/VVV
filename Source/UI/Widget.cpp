#include <ImBynder/ImBynder.h>
#include "Widget.h"

#include "WidgetManager.h"
#include "Core/Foundation/Console.h"

#include <ProfileKit/ProfileKit.h>

#include "WidgetAlpha.h"
#include "WidgetGroup.h"
#include "Rendering/Core/Graphics.h"

Widget::Widget(const std::string& name, const std::string& tag, bool active, const RectTransform& transform)
	: Object(name, tag, active), rect(transform)
{
}

Widget::~Widget()
{
	Uninit();
}

void Widget::Awake()
{
	Object::Awake();
}

void Widget::Uninit()
{
	Object::Destroy();
	active = false;
	while (!components.empty()) components.pop_back();
}

void Widget::Destroy(float delay)
{
	Object::Destroy(delay);
}

void Widget::Update()
{
	PROFILE_FUNCTION();

	if (!active) return;

	Object::Update();
}

void Widget::DrawGUI()
{
	ImGui::PushID(this);

	DrawBasicInspector();

	if (ImGui::CollapsingHeader("2Dトランスフォーム", ImGuiTreeNodeFlags_DefaultOpen))
	{

		ImGuiToolKit::DragPosFloat2("位置", &rect.position.x);
		ImGuiToolKit::DragRotFloat("角度", &rect.angle);
		ImGuiToolKit::DragSizeFloat2("サイズ", &rect.size.x);
		ImGuiToolKit::DragSizeFloat2("スケール", &rect.scale.x, 0.01f);
		ImGui::DragFloat2("アンカー", &rect.anchor.x, 0.01f, 0.0f, 1.0f);
	}

	if (ImGui::CollapsingHeader("ユーザー定義", ImGuiTreeNodeFlags_DefaultOpen))
	{
		ImBynder::Manager::DrawOwner(dynamic_cast<const void*>(this));
		OnDrawGUI();
	}

	DrawComponentInspector();

	ImGui::PopID();
}

void Widget::Render(const RenderContext& rc)
{
	if (!Is_active() || IsPendingDestroy()) return;

	auto* renderer = Game::Graphics::Instance().GetSpriteRenderer();
	const Matrix previous = renderer->Get_transform();

	const float previousAlpha = renderer->Get_alpha();

	renderer->Set_transform(Get_worldTransform());
	renderer->Set_alpha(GetWorldAlpha());

	try
	{
		Object::Render(rc);
	}
	catch (...)
	{
		renderer->Set_transform(previous);
		renderer->Set_alpha(previousAlpha);
		throw;
	}

	renderer->Set_transform(previous);
	renderer->Set_alpha(previousAlpha);
}

float Widget::GetWorldAlpha() const
{
	const auto* component = GetComponent<WidgetAlpha>();
	const float alpha = component && component->Is_active() ? component->Get_alpha() : 1.0f;

	return parent ? alpha * parent->GetWorldAlpha() : alpha;
}

Matrix Widget::Get_worldTransform() const
{
	return parent ? rect.GetMatrix() * parent->Get_worldTransform() : rect.GetMatrix();
}

Vector2 Widget::GetWorldCenter() const
{
	return Vector2::Transform(rect.size * 0.5f, Get_worldTransform());
}

bool Widget::ScreenToLocal(const Vector2& screen, Vector2& local) const
{
	const Matrix world = Get_worldTransform();
	if (std::abs(world.Determinant()) < 0.000001f) return false;

	local = Vector2::Transform(screen, world.Invert());

	return true;
}

bool Widget::SetScreenPosition(const Vector2& screen)
{
	if (!parent)
	{
		rect.position = screen;

		return true;
	}
	return parent->ScreenToLocal(screen, rect.position);
}

bool Widget::ContainsPoint(const Vector2& point) const
{
	if (!Is_active() || IsPendingDestroy() || rect.size.x <= 0 || rect.size.y <= 0) return false;

	Vector2 local;

	return ScreenToLocal(point, local) && local.x >= 0 && local.x <= rect.size.x && local.y >= 0 &&
		   local.y <= rect.size.y;
}

void Widget::Register(std::shared_ptr<Widget> object)
{
	auto* manager = WidgetManager::GetActive();
	if (!manager) Console::LogThrow("Widgetの登録先がありません");

	manager->Register(std::move(object));
}
