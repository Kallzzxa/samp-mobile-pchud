#include "../../UI.h"

MsgBoxWidget::MsgBoxWidget()
{
	const float fontSize = UISettings::fontSize() * 0.43f;
	m_label = new Label("", ImColor(222, 230, 240, 255), false, fontSize);
	m_label->setShadow(true);
	this->addChild(m_label);
	this->setScrollableX(false);
}