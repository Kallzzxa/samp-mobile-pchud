#include "../UI.h"
#include "Button.h"
#include <algorithm>

Button::Button(const std::string& caption, float font_size)
{
	m_callback = nullptr;
	m_pressCallback = nullptr;
	m_releaseCallback = nullptr;

	m_label = new Label(caption, ImColor(1.0f, 1.0f, 1.0f), false, font_size);
	this->addChild(m_label);

	m_color = UISettings::buttonColor();
	m_colorFocused = UISettings::buttonFocusedColor();
	m_pcDialogStyle = false;
}

void Button::setPcDialogStyle(bool enabled)
{
	m_pcDialogStyle = enabled;
	m_label->setShadow(enabled);
}

void Button::performLayout()
{
	float padding = UISettings::padding();

	m_label->performLayout();
	if (width() <= 0.0f && height() <= 0.0f) {
		this->setSize(m_label->size() + ImVec2(padding * 2, padding / 2 * 2));
	}

	m_label->setPosition((size() - m_label->size()) / 2);
}

void Button::draw(ImGuiRenderer* renderer)
{
	if (m_pcDialogStyle) {
		const ImVec2 posMin = absolutePosition();
		const ImVec2 posMax = posMin + size();
		const float rounding = std::min(height() * 0.28f, std::max(4.0f, UISettings::outlineSize() * 3.5f));
		const float borderW = std::max(1.25f, UISettings::outlineSize() * 0.7f);

		// Matches SA-MP PC DXUT sampgui.png capsule button: dark translucent center,
		// crimson press/focus fill (0xffb92228), and crisp light-silver beveled rim.
		const ImColor fillCol = focused()
			? ImColor(0xB9, 0x22, 0x28, 230)
			: ImColor(16, 16, 16, 225);
		const ImColor outerCol(0, 0, 0, 235);
		const ImColor rimCol = focused()
			? ImColor(240, 240, 240, 240)
			: ImColor(205, 205, 205, 225);

		m_label->setColor(focused() ? ImColor(255, 255, 255, 255) : ImColor(218, 218, 218, 255));

		renderer->drawRect(posMin, posMax, fillCol, true, 1.0f, rounding);
		renderer->drawRect(posMin, posMax, outerCol, false, borderW * 1.4f, rounding);
		renderer->drawRect(
			ImVec2(posMin.x + borderW * 0.55f, posMin.y + borderW * 0.55f),
			ImVec2(posMax.x - borderW * 0.55f, posMax.y - borderW * 0.55f),
			rimCol, false, borderW, std::max(1.0f, rounding - borderW * 0.5f));

		Widget::draw(renderer);
		return;
	}

	renderer->drawRect(absolutePosition(), absolutePosition() + size(),
			focused() ? m_colorFocused : m_color, true);

	// Outline
	renderer->drawRect(absolutePosition() + ImVec2(UISettings::outlineSize(), UISettings::outlineSize()),
			(absolutePosition() + size()) - ImVec2(UISettings::outlineSize(), UISettings::outlineSize()),
			ImColor(0x32, 0x91, 0xF5), false, UISettings::outlineSize());

	Widget::draw(renderer);
}

void Button::touchPushEvent()
{
	if (m_pressCallback) m_pressCallback();
}

void Button::touchPopEvent()
{
	if (m_callback) m_callback();
}

void Button::focuseEvent(bool focused)
{
	if (!focused && m_releaseCallback) m_releaseCallback();
}
