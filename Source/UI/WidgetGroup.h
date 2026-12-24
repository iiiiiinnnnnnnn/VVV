#pragma once

#include "Widget.h"
#include "Core/Foundation/Property.h"

// Widgetを用途ごとにまとめる階層コンテナ
class WidgetGroup : public Widget
{
public:
	WidgetGroup(const std::string& name);
	~WidgetGroup() override;
	void RemoveChild(Widget* child);

	template<class T>
	std::shared_ptr<T> AddChild(std::shared_ptr<T> child)
	{
		if (!child || child->IsPendingDestroy() || child->parent == this) return child;
		for (Widget* ancestor = this; ancestor; ancestor = ancestor->Get_parent())
			if (ancestor == child.get()) return child;

		child->Awake();
		if (child->parent) child->parent->RemoveChild(child.get());
		children.push_back(child);
		child->parent = this;
		child->Start();
		return child;
	}

	GETTER(children)
	void SetChildrenActive(bool active);

protected:
	void OnUpdate() override;
	void OnRender(const RenderContext& rc) override;

private:
	std::vector<std::shared_ptr<Widget>> children;

	// インスペクタ
	void DrawChildList();
	ImGui::bynder_custom childList{this, "子Widget", [this] { DrawChildList(); }};
};
