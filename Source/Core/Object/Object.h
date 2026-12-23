#pragma once

#include "Core/Foundation/Property.h"

#include "Application/Time/Clock.h"
#include "Component.h"

struct RenderContext;

class Object
{
public:
	Object(const std::string& name = "", const std::string& tag = "", bool active = true)
		: name(name), tag(tag), active(active) { }
	virtual ~Object();

	virtual void Awake();
	virtual void Start();
	virtual void Update();
	virtual void LateUpdate();
	virtual void Render(const RenderContext& rc);
	virtual void DrawGUI();

	void DrawBasicInspector();
	void DrawComponentInspector();

	// 自動で流れるUpdate/LateUpdate/Render関数を切断する

	IS(cutOffAutoUpdateFunction)
	IS(cutOffAutoLateUpdateFunction)
	IS(cutOffAutoRenderFunction)

	IS(active)
	GETTER(name)
	GETTER(tag)

	bool CompareTag(const std::string& otherTag) const { return tag == otherTag; }

	virtual void Destroy(float delay = 0.0f) { destroyTimer.emplace(delay); }
	bool IsPendingDestroy() const { return destroyTimer.has_value() && !destroyTimer->Is_running(); }

	template<typename T, typename... Args>
	T* AddComponent(Args&&... args)
	{
		auto component = std::make_unique<T>(this, std::forward<Args>(args)...);
		auto* result = component.get();
		components.push_back(std::move(component));
		updateOrderDirty = true;

		if (isAwake) result->Awake();

		return result;
	}

	template<typename T>
	T* GetComponent() const;

	template<typename T>
	std::vector<T*> GetComponents() const;

protected:
	virtual bool IsUpdateSuspended() const { return false; }
	virtual void OnAwake() {}
	virtual void OnStart() {}
	virtual void OnUpdate() {}
	virtual void OnLateUpdate() {}
	virtual void OnRender(const RenderContext& rc) {}
	virtual void OnDrawGUI() {}

protected:
	std::string name, tag;
	bool active;
	std::optional<Countdown> destroyTimer;
	std::vector<std::unique_ptr<Component>> components;
	bool isAwake = false;
	bool componentDebugVisible = false;

private:
	void SortComponentsByUpdateOrder();
	bool updateOrderDirty = false;
	std::string componentSearch;
	bool cutOffAutoUpdateFunction = false;
	bool cutOffAutoLateUpdateFunction = false;
	bool cutOffAutoRenderFunction = false;

public:
	SETTER(cutOffAutoUpdateFunction)
	SETTER(cutOffAutoLateUpdateFunction)
	SETTER(cutOffAutoRenderFunction)
	SETTER(componentDebugVisible)
	SETTER(name)
	SETTER(tag)
	SETTER(active)
};

#include "Object.inl"
