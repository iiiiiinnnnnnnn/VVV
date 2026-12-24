#include "EventTrigger.h"

#include "Application/Time/GameTime.h"

void EventTrigger::AddListener(EventTriggerType type, Callback callback)
{
	const size_t index = static_cast<size_t>(type);

	if (index >= listeners.size() || !callback) return;

	listeners[index].push_back(std::move(callback));
}

// 左クリックと決定入力で実行する
void EventTrigger::AddActivationListener(std::function<void()> action)
{
	if (!action) return;

	AddListener(EventTriggerType::PointerClick, [action](UIEventData& data)
	{
		if (data.button == UIPointerButton::Left) action();
	});

	AddListener(EventTriggerType::Submit, [action](UIEventData&) { action(); });
}

void EventTrigger::RemoveListeners(EventTriggerType type)
{
	const size_t index = static_cast<size_t>(type);

	if (index < listeners.size()) listeners[index].clear();
}

bool EventTrigger::HasListener(EventTriggerType type) const
{
	const size_t index = static_cast<size_t>(type);

	return index < listeners.size() && !listeners[index].empty();
}

void EventTrigger::Execute(EventTriggerType type, UIEventData& data)
{
	const size_t index = static_cast<size_t>(type);

	if (!Is_active() || index >= listeners.size()) return;

	// 実行中に登録が変わってもよいようにコピーする
	const auto callbacks = listeners[index];

	for (const auto& callback : callbacks)
	{
		if (!Is_active()) break;

		callback(data);
	}
}

void EventTrigger::OnUpdate()
{
	inputDelay.Update(Game::Time::unscaledDeltaTime);
}

void EventTrigger::OnDisabled()
{
	selected = pointerInside = selectionRequested = false;
	pressedCount = 0;
}
