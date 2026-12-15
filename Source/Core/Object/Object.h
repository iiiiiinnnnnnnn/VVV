#pragma once

#include "Application/Time/Timer.h"

#include "Component.h"
#include "Transform.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

struct RenderContext;
class RectTransform;

class Object
{
public:
	Object(const std::string& name = "", const std::string& tag = "", bool isActive = true)
		: name(name), tag(tag), isActive(isActive) { }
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
	// 高圧交流負荷開閉器(LBS)のようなもの

	void CutOffAutoUpdateFunction(bool cutOff)
	{
		cutOffAutoUpdateFunction = cutOff;
	}
	bool IsAutoUpdateFunctionCutOff() const
	{
		return cutOffAutoUpdateFunction;
	}

	void CutOffAutoLateUpdateFunction(bool cutOff)
	{
		cutOffAutoLateUpdateFunction = cutOff;
	}
	bool IsAutoLateUpdateFunctionCutOff() const
	{
		return cutOffAutoLateUpdateFunction;
	}

	void CutOffAutoRenderFunction(bool cutOff)
	{
		cutOffAutoRenderFunction = cutOff;
	}
	bool IsAutoRenderFunctionCutOff() const
	{
		return cutOffAutoRenderFunction;
	}

	virtual void Destroy(float delay = 0.0f) { destroyTimer.emplace(delay); }
	bool IsPendingDestroy() const { return destroyTimer.has_value() && !destroyTimer->IsRunning(); }
	void SetComponentDebugVisible(bool visible) { componentDebugVisible = visible; }

	template<typename T, typename... Args>
	T* AddComponent(Args&&... args)
	{
		auto component = std::make_unique<T>(this, std::forward<Args>(args)...);
		auto* result = component.get();
		components.push_back(std::move(component));
		updateOrderDirty = true;

		if (isAwake) result->Awake();
		if (isStarted && isActive && result->IsActive()) result->Start();

		return result;
	}

	template<typename T>
	T* GetComponent() const;

	template<typename T>
	std::vector<T*> GetComponents() const;

	// Name
	const std::string& GetName() const { return name; }
	void SetName(const std::string& name) { this->name = name; }

	// Tag
	const std::string& GetTag() const { return tag; }
	void SetTag(const std::string& tag) { this->tag = tag; }
	bool CompareTag(const std::string& otherTag) const { return tag == otherTag; }

	// Active
	bool IsActive() const { return isActive; }
	void SetActive(bool active) { isActive = active; }
	virtual Transform* GetTransform() { return nullptr; }
	virtual const Transform* GetTransform() const { return nullptr; }
	virtual RectTransform* GetRectTransform() { return nullptr; }
	virtual const RectTransform* GetRectTransform() const { return nullptr; }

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
	bool isActive;
	std::optional<Game::Timer> destroyTimer;
	std::vector<std::unique_ptr<Component>> components;
	bool isAwake = false;
	bool isAwaking = false;
	bool isStarted = false;
	bool componentDebugVisible = false;

private:
	void SortComponentsByUpdateOrder();
	bool updateOrderDirty = false;
	std::string componentSearch;
	bool cutOffAutoUpdateFunction = false;
	bool cutOffAutoLateUpdateFunction = false;
	bool cutOffAutoRenderFunction = false;
};

#include "Object.inl"
