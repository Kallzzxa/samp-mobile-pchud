#pragma once

#include <functional>

class ListBoxItem : public Widget {
public:
	ListBoxItem(bool selectable = true);

	void setIndex(int index) { m_index = index; }
	int index() const { return m_index; }
	virtual void touchPushEvent() override;
	virtual void touchMoveEvent(const ImVec2& delta) override;
	virtual void touchPopEvent() override;
	virtual void activateEvent(bool active) override;
	bool selected();

	bool selectable() { return m_selectable; }

private:
	int m_index;
	bool m_selectable;
	float m_dragDistance;
	uint32_t m_lastTapMs;
};

class ListBox : public ScrollPanel {
public:
	ListBox();

	void setItemSize(const ImVec2& size);
	const ImVec2& itemSize() { return m_panel->itemSize(); }

	void addItem(ListBoxItem* item);
	void removeItem(int index);

	int itemsCount() { return m_panel->itemsCount(); }
	int activeItemIndex() const { return m_panel->activeItemIndex(); }
	void setActiveItemIndex(int index) { m_panel->setActiveItemIndex(index); }
	void setSubmitCallback(const std::function<void()>& callback) { m_panel->setSubmitCallback(callback); }

	virtual void draw(ImGuiRenderer* renderer) override;

public:
	class Panel : public Widget {
	public:
		Panel();

		void setItemSize(const ImVec2& size);
		const ImVec2& itemSize() { return m_itemSize; }

		void addItem(ListBoxItem* item);
		void removeItem(int index);

		int itemsCount() { return children().size(); }

		int activeItemIndex() const { return m_activeItemIndex; }
		void setActiveItemIndex(int index) { m_activeItemIndex = index; }
		void setSubmitCallback(const std::function<void()>& callback) { m_submitCallback = callback; }
		void submit() { if (m_submitCallback) m_submitCallback(); }

		virtual void performLayout() override;
		virtual void draw(ImGuiRenderer* renderer) override;

	private:
		ImVec2 m_itemSize;
		int m_activeItemIndex;
		int m_itemsCount;
		std::function<void()> m_submitCallback;
	};

private:
	Panel* m_panel;
};