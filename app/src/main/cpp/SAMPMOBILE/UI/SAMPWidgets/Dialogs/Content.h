#pragma once

#include <functional>

#include "MsgBoxWidget.h"
#include "InputWidget.h"
#include "ListWidget.h"
#include "TabListWidget.h"

enum class DialogStyle {
	MSGBOX = 0,
	INPUT = 1,
	LIST = 2,
	PASSWORD = 3,
	TABLIST = 4,
	TABLIST_HEADERS = 5,
	NONE = -1
};

class Content : public Widget {
public:
	Content();
	virtual void performLayout() override;

	void setActive(DialogStyle style, const std::string& data);
	void setSubmitCallback(const std::function<void()>& callback);

	DialogStyle activeStyle() const { return m_activeWidgetStyle; }
	const std::string& inputString() const;
	int listItem() const;

private:
	void removeActiveWidget();

private:
	Widget* m_activeWidget;
	DialogStyle m_activeWidgetStyle;
	std::function<void()> m_submitCallback;
};
