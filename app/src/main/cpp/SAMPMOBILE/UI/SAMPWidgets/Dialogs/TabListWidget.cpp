#include "../../UI.h"

#include <algorithm>
#include <sstream>

/* TabListWidget */

TabListWidget::TabListWidget()
		: ListBox()
{
	const float rowH = std::max(UISettings::dialogListItemHeight(), UISettings::fontSize() * 0.43f * 1.75f);
	m_itemSize = {0.0f, rowH};
}

void TabListWidget::performLayout()
{
	m_itemSize.x = std::max(m_itemSize.x, this->minSize().x);
	this->setItemSize(m_itemSize);
	ListBox::performLayout();
}

void TabListWidget::assemble(const std::string& data)
{
	std::vector<std::vector<Label*>> vRows;
	const float fontSize = UISettings::fontSize() * 0.43f;

	std::stringstream ss_data(data);
	std::string s_row;
	while (std::getline(ss_data, s_row, '\n')) {
		if (s_row.length() == 0) continue;

		std::vector<Label*> vRowItems;
		const bool isHeaderRow = vRows.empty();
		const ImColor rowColor = isHeaderRow
			? ImColor(0xA9, 0xC4, 0xE4, 255)
			: ImColor(228, 232, 238, 255);

		std::stringstream ss_row(s_row);
		std::string s_item;
		while (std::getline(ss_row, s_item, '\t')) {
			Label* label = new Label(s_item, rowColor, false, fontSize);
			label->setShadow(true);
			label->performLayout();
			vRowItems.push_back(label);
		}

		vRows.push_back(vRowItems);
	}

	std::vector<float> vColumnsWidth;
	for (int r_idx = 0; r_idx < (int)vRows.size(); r_idx++) {
		for (int c_idx = 0; c_idx < (int)vRows[r_idx].size(); c_idx++) {
			if ((int)vColumnsWidth.size() < (c_idx + 1)) {
				vColumnsWidth.push_back(0.0f);
			}

			vColumnsWidth[c_idx] = std::max(vColumnsWidth[c_idx], vRows[r_idx][c_idx]->width());
		}
	}

	const float colGap = std::max(16.0f, fontSize * 2.2f);
	const float sidePad = std::max(8.0f, fontSize * 0.85f);
	float max_width = 0.0f;
	for (int r_idx = 0; r_idx < (int)vRows.size(); r_idx++) {
		ItemWidget* item = new ItemWidget(r_idx == 0 ? false : true);
		this->addItem(item);

		float pos_x = sidePad;
		for (int c_idx = 0; c_idx < (int)vRows[r_idx].size(); c_idx++) {
			Label* l = vRows[r_idx][c_idx];
			item->add(l, pos_x);
			pos_x += vColumnsWidth[c_idx] + colGap;
			max_width = std::max(max_width, pos_x);
		}
	}

	if (vRows.size() > 1) {
		this->setActiveItemIndex(0);
	}

	m_itemSize.x = max_width;
}

/* TabListWidget::ItemWidget */
TabListWidget::ItemWidget::ItemWidget(bool selectable)
		: ListBoxItem(selectable)
{

}

void TabListWidget::ItemWidget::performLayout()
{
	for (auto item : m_itemsData) {
		Label* l = item.label;
		l->setPosition(ImVec2(
				item.pos_x,
				(height() - l->height()) / 2)
		);
	}
}

void TabListWidget::ItemWidget::draw(ImGuiRenderer* renderer)
{
	if (!this->selectable()) {
		const ImVec2 p0 = absolutePosition();
		const ImVec2 p1 = p0 + size();
		renderer->drawRect(p0, p1, ImColor(18, 18, 18, 190), true);
		renderer->drawLine(ImVec2(p0.x, p1.y - 1.0f), ImVec2(p1.x, p1.y - 1.0f), ImColor(85, 85, 85, 160), 1.0f);
	}
	else if (this->selected()) {
		renderer->drawRect(absolutePosition(), absolutePosition() + size(), ImColor(0xB9, 0x22, 0x28, 225), true);
	}
	ListBoxItem::draw(renderer);
}

void TabListWidget::ItemWidget::add(Label* label, float pos_x)
{
	ItemData data;
	data.label = label;
	data.pos_x = pos_x;
	m_itemsData.push_back(data);

	this->addChild(label);
}
