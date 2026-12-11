#include "../../UI.h"
#include <algorithm>

InputWidget::InputWidget()
{
	m_msgbox = new MsgBoxWidget();
	this->addChild(m_msgbox);

	m_editbox = new EditBox();
	this->addChild(m_editbox);
}

void InputWidget::performLayout()
{
	const float dialogFontSize = UISettings::fontSize() * 0.43f;
	const float editBoxHeight = std::max(24.0f, dialogFontSize * 2.15f);
	const float gap = std::max(6.0f, dialogFontSize * 0.85f);

	m_msgbox->setMinSize(ImVec2(
			this->minSize().x,
			std::max(0.0f, this->minSize().y - editBoxHeight - gap)
	));
	m_msgbox->setMaxSize(ImVec2(
			this->maxSize().x,
			std::max(0.0f, this->maxSize().y - editBoxHeight - gap)
	));
	m_msgbox->performLayout();

	const float boxW = std::max(m_msgbox->width(), this->minSize().x);
	ImVec2 dialog_size = ImVec2(boxW, m_msgbox->height() + gap + editBoxHeight);

	this->setSize(dialog_size);

	m_editbox->setFixedSize(ImVec2(boxW, editBoxHeight));
	m_editbox->performLayout();

	m_msgbox->setPosition(ImVec2(0.0f, 0.0f));
	m_editbox->setPosition(ImVec2(0.0f, m_msgbox->position().y + m_msgbox->height() + gap));
}

void InputWidget::setMessage(const std::string& message)
{
	m_msgbox->setMessage(message);
}

void InputWidget::setPasswordMode(bool password)
{
	m_editbox->setPasswordMode(password);
}

const std::string& InputWidget::inputString() const
{
	return m_editbox->text();
}
