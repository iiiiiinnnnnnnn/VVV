#pragma once

#include <ImBynder/ImBynder.h>

#include "Core/Foundation/Property.h"

struct RenderContext;
class Object;

class Component {
public:
    Component(Object* owner) : owner(owner) {}
    virtual ~Component() = default;

    virtual void OnAwake() {}
    virtual void OnStart() {}
    virtual void OnUpdate() {}
    virtual void OnLateUpdate() {}
    virtual void OnEnabled() {}
    virtual void OnDisabled() {}
	virtual void OnRender(const RenderContext& rc) {}
    virtual void OnDrawGUI() {}

	virtual void Awake()
	{
		if (isAwake) return;

		OnAwake();

		isAwake = true;
	}

	virtual void Start()
	{
		if (!isAwake) return;

		OnStart();
	}

    virtual void Update() { OnUpdate(); }
    virtual void LateUpdate() { OnLateUpdate(); }
    virtual void Render(const RenderContext& rc) { OnRender(rc); }
    // bynderに登録した変数は自動で表示
    virtual void DrawGUI()
    {
    	ImBynder::Manager::DrawOwner(dynamic_cast<const void*>(this));
    	OnDrawGUI();
    }

	// 事前読込を設定
	bool SetPreloadResourceFiles(std::vector<std::string> files);
	GETTER(preloadResourceFiles)

private:
	Component* inspectorParent = nullptr;

public:
	GETTER(inspectorParent)

	virtual bool RunsWhenOwnerSuspended() const { return false; }

    IS(active)
    void Set_active(bool active)
    {
        if (this->active == active)
            return;

        this->active = active;

        if (active)
            OnEnabled();
        else
            OnDisabled();
    }

public:
    virtual const char* GetDebugName() const = 0;

protected:
    friend class Object;
    virtual int GetUpdateOrder() const { return 0; }

protected:
    Object* owner;
    bool active = true;
	bool isAwake = false;
	bool showDebug = false;

	// 事前読込一覧
	std::vector<std::string> preloadResourceFiles;

public:
	SETTER(inspectorParent)
	SETTER(showDebug)
};
