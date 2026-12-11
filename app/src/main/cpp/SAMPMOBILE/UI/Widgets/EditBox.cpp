#include "../UI.h"
#include <algorithm>

extern UI* pUI;

namespace {

size_t countUtf8Codepoints(const std::string& utf8)
{
	size_t count = 0;
	for (unsigned char c : utf8) {
		if ((c & 0xC0u) != 0x80u) {
			++count;
		}
	}
	return count;
}

} // namespace

EditBox::EditBox()
{
	const float fontSize = UISettings::fontSize() * 0.43f;
	m_label = new Label("", ImColor(235, 235, 235, 255), false, fontSize);
	m_label->setShadow(true);
	this->addChild(m_label);
	m_passwordMode = false;
}

void EditBox::setPasswordMode(bool password)
{
	m_passwordMode = password;
	m_label->setVisible(!password);
}

void EditBox::performLayout()
{
	m_label->performLayout();

	const float fontSize = UISettings::fontSize() * 0.43f;
	const float leftPad = std::max(8.0f, fontSize * 0.75f);
	m_label->setPosition(ImVec2(
			leftPad,
			(height() - m_label->height()) * 0.5f
	));
}

void EditBox::draw(ImGuiRenderer* renderer)
{
	const ImVec2 posMin = absolutePosition();
	const ImVec2 posMax = posMin + size();
	const float fontSize = UISettings::fontSize() * 0.43f;
	const float rounding = std::min(height() * 0.25f, std::max(4.0f, fontSize * 0.42f));
	const float borderW = std::max(1.25f, UISettings::outlineSize() * 0.7f);

	// SA-MP PC DXUT IMMEditBox styling: deep black fill (0xf0050505) + crisp light-grey rounded rim.
	renderer->drawRect(posMin, posMax, ImColor(5, 5, 5, 240), true, 1.0f, rounding);
	renderer->drawRect(posMin, posMax, ImColor(0, 0, 0, 235), false, borderW * 1.35f, rounding);
	renderer->drawRect(
			ImVec2(posMin.x + borderW * 0.55f, posMin.y + borderW * 0.55f),
			ImVec2(posMax.x - borderW * 0.55f, posMax.y - borderW * 0.55f),
			ImColor(210, 210, 210, 235), false, borderW, std::max(1.0f, rounding - borderW * 0.5f));

	const float leftPad = std::max(8.0f, fontSize * 0.75f);
	const ImVec2 clipMin(posMin.x + borderW * 1.5f, posMin.y + borderW * 1.5f);
	const ImVec2 clipMax(posMax.x - borderW * 1.5f, posMax.y - borderW * 1.5f);
	renderer->pushClipRect(clipMin, clipMax, true);

	if (m_passwordMode) {
		const size_t nDots = countUtf8Codepoints(Encoding::cp2utf(m_input));
		const float dotRadius = std::max(2.0f, fontSize * 0.20f);
		const float dotStep = dotRadius * 2.65f;
		const float cy = posMin.y + height() * 0.5f;
		float cx = posMin.x + leftPad + dotRadius;
		const float maxVisX = clipMax.x - leftPad;
		const size_t maxDots = dotStep > 0.0f ? static_cast<size_t>(std::max(1.0f, (maxVisX - (posMin.x + leftPad)) / dotStep)) : nDots;
		const size_t drawCount = std::min(nDots, maxDots);

		for (size_t i = 0; i < drawCount; ++i) {
			renderer->drawCircleFilled(ImVec2(cx, cy), dotRadius, ImColor(242, 242, 242, 255), 14);
			cx += dotStep;
		}
		// Subtle SA-MP PC caret bar after the password dots
		const float caretX = cx + dotRadius * 0.35f;
		const float caretHalfH = fontSize * 0.45f;
		renderer->drawRect(
				ImVec2(caretX, cy - caretHalfH),
				ImVec2(caretX + std::max(1.2f, fontSize * 0.08f), cy + caretHalfH),
				ImColor(215, 215, 215, 220), true);
	}
	else {
		Widget::draw(renderer);
	}

	renderer->popClipRect();
}

void EditBox::touchPopEvent()
{
	pUI->keyboard()->show(this, m_passwordMode);
}

void EditBox::keyboardEvent(const std::string& input)
{
	m_input = input;
	if (!m_passwordMode) {
		m_label->setText(Encoding::cp2utf(input));
		performLayout();
	}
}