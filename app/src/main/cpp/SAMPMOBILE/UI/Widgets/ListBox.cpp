#include "../UI.h"
#include <cmath>

extern uint32_t GetTickCount();

/* ListBox */

ListBox::ListBox()
{
	m_panel = new Panel();
	this->addChild(m_panel);
	this->setScrollableX(false);
}

void ListBox::draw(ImGuiRenderer* renderer)
{
	const ImVec2 absPos = absolutePosition();
	const ImVec2 absEnd = absPos + size();
	renderer->drawRect(absPos, absEnd, ImColor(8, 8, 8, 180), true);
	renderer->drawRect(absPos, absEnd, ImColor(80, 80, 80, 140), false, 1.0f);
	ScrollPanel::draw(renderer);
}

void ListBox::setItemSize(const ImVec2& size)
{
	m_panel->setItemSize(size);
}

void ListBox::addItem(ListBoxItem* item)
{
	m_panel->addItem(item);
}

void ListBox::removeItem(int index)
{
	m_panel->removeItem(index);
}

/* ListBox::Panel */

ListBox::Panel::Panel()
{
	m_itemSize = ImVec2(0.0f, 0.0f);
	m_activeItemIndex = -1;
	m_itemsCount = 0;
}

void ListBox::Panel::performLayout()
{
	for (auto c : children()) {
		c->setFixedSize(m_itemSize);
		c->performLayout();
	}

	ImVec2 item_pos = ImVec2(0.0f, 0.0f);

	for (auto c : children()) {
		c->setPosition(item_pos);
		item_pos += ImVec2(0.0f, c->height());
	}

	this->setSize(ImVec2(m_itemSize.x, item_pos.y));
}

void ListBox::Panel::draw(ImGuiRenderer* renderer)
{
	float boxPosY1 = parent()->absolutePosition().y - m_itemSize.y;
	float boxPosY2 = parent()->absolutePosition().y + parent()->height();

	for (auto item : children()) {
		float posY = item->absolutePosition().y;
		if (posY >= boxPosY1 && posY <= boxPosY2) {
			item->draw(renderer);
		}
	}
}

void ListBox::Panel::setItemSize(const ImVec2& size)
{
	m_itemSize = size;
}

void ListBox::Panel::addItem(ListBoxItem* item)
{
	if (item->selectable()) {
		item->setIndex(m_itemsCount++);
	}

	this->addChild(item);
	this->performLayout();
}

void ListBox::Panel::removeItem(int index)
{
	this->removeChild(index);
	this->performLayout();
}

/* ListBoxItem */

ListBoxItem::ListBoxItem(bool selectable)
{
	m_index = -1;
	m_selectable = selectable;
	m_dragDistance = 0.0f;
	m_lastTapMs = 0;
}

void ListBoxItem::touchPushEvent()
{
	m_dragDistance = 0.0f;
}

void ListBoxItem::touchMoveEvent(const ImVec2& delta)
{
	m_dragDistance += std::fabs(delta.x) + std::fabs(delta.y);
}

void ListBoxItem::touchPopEvent()
{
	if (!m_selectable) return;
	if (m_dragDistance >= UISettings::dialogListItemHeight() * 0.45f) return;

	auto* panel = dynamic_cast<ListBox::Panel*>(parent());
	if (!panel) return;

	const uint32_t nowMs = GetTickCount();
	const bool wasSelected = (panel->activeItemIndex() == m_index);
	panel->setActiveItemIndex(m_index);

	if (wasSelected && m_lastTapMs != 0 && (nowMs - m_lastTapMs) <= 380u) {
		m_lastTapMs = 0;
		panel->submit();
		return;
	}
	m_lastTapMs = nowMs;
}

void ListBoxItem::activateEvent(bool active)
{
	(void)active;
}

bool ListBoxItem::selected()
{
	if (!m_selectable) return false;
	return dynamic_cast<ListBox::Panel*>(parent())->activeItemIndex() == m_index;
}
