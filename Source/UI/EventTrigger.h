#pragma once

#include "Core/Foundation/Property.h"

#include "Application/Time/Clock.h"
#include "Core/Object/Component.h"

class Widget;
class UIEventSystem;

// UIの入力イベント
enum class EventTriggerType
{
	PointerEnter,
	PointerExit,
	PointerDown,
	PointerUp,
	PointerClick,
	Drag,
	Drop,
	Scroll,
	UpdateSelected,
	Select,
	Deselect,
	Move,
	InitializePotentialDrag,
	BeginDrag,
	EndDrag,
	Submit,
	Cancel,
	Count
};

enum class UIMoveDirection
{
	None,
	Left,
	Up,
	Right,
	Down
};
enum class UIPointerButton
{
	Left,
	Right,
	Middle
};
enum class UINavigation
{
	None,
	Horizontal,
	Vertical,
	Automatic
};

// インスペクタの選択肢
template<>
struct ImBynder::Draw::EnumItems<UINavigation>
{
	inline static constexpr std::array<std::pair<UINavigation, const char*>, 4> values{{
		{UINavigation::None, "None"},
		{UINavigation::Horizontal, "Horizontal"},
		{UINavigation::Vertical, "Vertical"},
		{UINavigation::Automatic, "Automatic"},
	}};
};

// イベントに渡す入力情報
struct UIEventData
{
	Widget* target = nullptr;
	Widget* relatedTarget = nullptr;

	Vector2 position = Vector2::Zero;
	Vector2 delta = Vector2::Zero;
	Vector2 pressPosition = Vector2::Zero;
	Vector2 scrollDelta = Vector2::Zero;
	Vector2 moveVector = Vector2::Zero;

	UIMoveDirection moveDirection = UIMoveDirection::None;
	UIPointerButton button = UIPointerButton::Left;

	bool dragging = false;
	bool used = false;

	void Use()
	{
		used = true;
	}
};

// Widgetのクリックや選択を受け取る
// 入力の判定と通知はUIEventSystemで行う
class EventTrigger final : public Component
{
public:
	using Callback = std::function<void(UIEventData&)>;

	EventTrigger(Object* owner) : Component(owner)
	{
	}

	const char* GetDebugName() const override
	{
		return ICON_FA_FINGERPRINT " イベントトリガー";
	}

	void AddListener(EventTriggerType type, Callback callback);
	void AddActivationListener(std::function<void()> action);
	void RemoveListeners(EventTriggerType type);
	bool HasListener(EventTriggerType type) const;
	void Execute(EventTriggerType type, UIEventData& data);

	void Select()
	{
		selectionRequested = true;
	}

	IS(selected)
	IS(pointerInside)

	bool IsPressed() const
	{
		return pressedCount > 0;
	}

	bool IsInteractable() const
	{
		return Is_active() && interactable && inputDelay.Get_remaining() <= 0.0f;
	}

	GETTER(navigation)

	void SetInputDelay(float seconds)
	{
		inputDelay.Reset(std::max(seconds, 0.0f));
	}

	void OnUpdate() override;
	void OnDisabled() override;

private:
	friend class UIEventSystem;

	std::array<std::vector<Callback>, static_cast<size_t>(EventTriggerType::Count)> listeners;

	UINavigation navigation = UINavigation::Automatic;
	bool wrapNavigation = false;
	bool interactable = true;
	bool selected = false;
	bool pointerInside = false;
	bool selectionRequested = false;
	int pressedCount = 0;

	Countdown inputDelay{0.0f};

public:
	SETTER(interactable)
	SETTER(navigation)
	SETTER(wrapNavigation)

private:
	// インスペクタ
	ImGui::bynder_view<bool> interactableView{this, "操作可能", interactable, true, ImGui::FlagType::onoff};
	ImGui::bynder_view<UINavigation> navigationView{this, "ナビゲーション", navigation, true, ImGui::FlagType::standard};
	ImGui::bynder_view<bool> wrapView{this, "Wrap Navigation", wrapNavigation, true, ImGui::FlagType::onoff};
	ImGui::bynder_text hoveredText{this, "Hovered", [this] { return pointerInside; }};
	ImGui::bynder_text selectedText{this, "Selected", [this] { return selected; }};
	ImGui::bynder_text pressedText{this, "Pressed", [this] { return IsPressed(); }};
	ImGui::bynder_custom listenerList{this, "リスナー", [this] {
		static const char* names[] =
		{
			"PointerEnter", "PointerExit", "PointerDown", "PointerUp", "PointerClick",
			"Drag", "Drop", "Scroll", "UpdateSelected", "Select", "Deselect", "Move",
			"InitializePotentialDrag", "BeginDrag", "EndDrag", "Submit", "Cancel"
		};

		for (size_t i = 0; i < listeners.size(); ++i)
			if (!listeners[i].empty()) ImGui::Text("%s: %zu", names[i], listeners[i].size());
	}};
};
