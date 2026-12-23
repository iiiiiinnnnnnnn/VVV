#pragma once

#include "Core/Foundation/Property.h"

#include "Widget.h"
#include "UIEventSystem.h"

class WidgetManager
{
  public:
	static WidgetManager* GetActive();

	void Register(std::shared_ptr<Widget> widget);

	void Update();

	void Render(const RenderContext& rc);

	bool DrawGUI(const char* search = "");

	std::shared_ptr<Widget> GetSelectedWidget() const;

	GETTER_MUTABLE(data)

  private:
	void DrawWidgetNode(const std::shared_ptr<Widget>& widget, const char* search);

	bool selectionChanged = false;

	UIEventSystem eventSystem;

	std::vector<std::shared_ptr<Widget>> data;
	std::weak_ptr<Widget> selectedWidget;
};
