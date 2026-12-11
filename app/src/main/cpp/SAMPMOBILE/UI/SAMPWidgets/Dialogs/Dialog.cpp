#include "../../UI.h"
#include "../../../Game/Game.h"
#include "../../../Net/NetGame.h"

#include <algorithm>

extern NetGame* pNetGame;

/* Dialog */

Dialog::Dialog()
{
	m_title = new DialogTitle();
	this->addChild(m_title);

	m_content = new Content();
	m_content->setSubmitCallback([this]() {
		this->submit(1);
	});
	this->addChild(m_content);

	m_buttonPanel = new DialogButtonPanel();
	this->addChild(m_buttonPanel);

	m_dialogID = -1;
}

void Dialog::show(int16_t dialog_id, DialogStyle dialog_style, const std::string& title, const std::string& message, const std::string& button1, const std::string& button2)
{
	if (dialog_id >= 0) {
		this->setTitleCaption(title);
		this->setButton1Caption(button1);
		this->setButton2Caption(button2);

		m_content->setActive(dialog_style, message);

		m_dialogID = dialog_id;
		this->performLayout();
		this->setVisible(true);
	}
}

void Dialog::hide()
{
	this->setVisible(false);
}

void Dialog::submit(uint8_t response)
{
	if (pNetGame) {
		pNetGame->SendDialogResponse(m_dialogID, response, m_content->listItem(), m_content->inputString().c_str());
	}
	this->hide();
}

void Dialog::setTitleCaption(const std::string& caption)
{
	m_title->setTitle(caption);
}

void Dialog::setButton1Caption(const std::string& caption)
{
	m_buttonPanel->setButton1Caption(caption);
}

void Dialog::setButton2Caption(const std::string& caption)
{
	m_buttonPanel->setButton2Caption(caption);
}

void Dialog::performLayout()
{
	const float dialogFontSize = UISettings::fontSize() * 0.43f;
	const float padX = std::max(10.0f, dialogFontSize * 1.15f);
	const float padTop = std::max(6.0f, dialogFontSize * 0.65f);
	const float padMid = std::max(6.0f, dialogFontSize * 0.65f);
	const float titleH = std::max(UISettings::dialogTitleHeight(), dialogFontSize * 1.55f);

	m_buttonPanel->performLayout();

	const float btnPanelH = m_buttonPanel->height();
	const float contentMinW = std::max(0.0f, this->minSize().x - padX * 2.0f);
	const float contentMaxW = std::max(contentMinW, this->maxSize().x - padX * 2.0f);
	const float contentMinH = std::max(0.0f, this->minSize().y - (titleH + padTop + padMid + btnPanelH));
	const float contentMaxH = std::max(contentMinH, this->maxSize().y - (titleH + padTop + padMid + btnPanelH));

	m_content->setMinSize(ImVec2(contentMinW, contentMinH));
	m_content->setMaxSize(ImVec2(contentMaxW, contentMaxH));
	m_content->performLayout();

	float dialogW = std::max({
			this->minSize().x,
			m_content->width() + padX * 2.0f,
			m_title->desiredWidth() + padX * 2.0f,
			m_buttonPanel->width() + padX * 2.0f
	});
	dialogW = std::min(dialogW, this->maxSize().x);

	const float targetInnerW = std::max(0.0f, dialogW - padX * 2.0f);
	if (m_content->width() < targetInnerW &&
		(m_content->activeStyle() == DialogStyle::INPUT ||
		 m_content->activeStyle() == DialogStyle::PASSWORD ||
		 m_content->activeStyle() == DialogStyle::LIST ||
		 m_content->activeStyle() == DialogStyle::TABLIST ||
		 m_content->activeStyle() == DialogStyle::TABLIST_HEADERS)) {
		m_content->setMinSize(ImVec2(targetInnerW, contentMinH));
		m_content->performLayout();
	}

	const float dialogH = std::min(
			this->maxSize().y,
			titleH + padTop + m_content->height() + padMid + btnPanelH
	);

	this->setSize(ImVec2(dialogW, dialogH));

	m_title->setFixedSize(ImVec2(dialogW, titleH));
	m_title->performLayout();

	m_title->setPosition(ImVec2(0.0f, 0.0f));
	m_content->setPosition(ImVec2(padX, titleH + padTop));
	m_buttonPanel->setPosition(ImVec2(
			(dialogW - m_buttonPanel->width()) * 0.5f,
			dialogH - btnPanelH
	));

	if (parent()) {
		this->setPosition(ImVec2(
				(parent()->width() - width()) * 0.5f,
				(parent()->height() - height()) * 0.5f
		));
	}
}

void Dialog::draw(ImGuiRenderer* renderer)
{
	const ImVec2 posMin = absolutePosition();
	const ImVec2 posMax = posMin + size();
	const float titleH = m_title ? m_title->height() : 0.0f;

	// Non-overlapping title strip + body fill matching SA-MP PC 0.3.DL / R1 CDialog (0xdc050505 / 0xc80a0a0a)
	if (titleH > 0.0f && titleH < size().y) {
		const ImVec2 titleMax(posMax.x, posMin.y + titleH);
		renderer->drawRect(posMin, titleMax, UISettings::dialogTitleBackgroundColor(), true);
		renderer->drawRect(ImVec2(posMin.x, posMin.y + titleH), posMax, UISettings::dialogBackgroundColor(), true);
		renderer->drawLine(ImVec2(posMin.x, posMin.y + titleH), titleMax, ImColor(48, 48, 48, 170), 1.0f);
	}
	else {
		renderer->drawRect(posMin, posMax, UISettings::dialogBackgroundColor(), true);
	}

	// Crisp subtle outer window frame
	renderer->drawRect(posMin, posMax, ImColor(42, 42, 42, 195), false, 1.0f);

	Widget::draw(renderer);
}

void Dialog::touchEvent(const ImVec2& pos, TouchType type)
{
	Widget::touchEvent(pos, type);
}

/* DialogTitle */
DialogTitle::DialogTitle()
{
	const float fontSize = UISettings::fontSize() * 0.43f;
	m_label = new Label("Title", ImColor(210, 210, 210, 255), false, fontSize);
	m_label->setShadow(true);
	this->addChild(m_label);
}

void DialogTitle::setTitle(const std::string& caption)
{
	m_label->setText(caption);
	m_label->performLayout();
}

void DialogTitle::performLayout()
{
	const float fontSize = UISettings::fontSize() * 0.43f;
	const float padX = std::max(10.0f, fontSize * 1.15f);
	m_label->performLayout();
	m_label->setPosition(ImVec2(padX, (height() - m_label->height()) * 0.5f));
}

void DialogTitle::draw(ImGuiRenderer* renderer)
{
	Widget::draw(renderer);
}

/* DialogButtonPanel */
DialogButtonPanel::DialogButtonPanel()
{
	m_button1 = new DialogButton1();
	this->addChild(m_button1);

	m_button2 = new DialogButton2();
	this->addChild(m_button2);
}

void DialogButtonPanel::setButton1Caption(const std::string& caption)
{
	m_button1->setCaption(caption);
	m_button1->setVisible(!caption.empty());
}

void DialogButtonPanel::setButton2Caption(const std::string& caption)
{
	m_button2->setCaption(caption);
	m_button2->setVisible(!caption.empty());
}

void DialogButtonPanel::performLayout()
{
	const float dialogFontSize = UISettings::fontSize() * 0.43f;
	const float minBtnW = std::max(72.0f, dialogFontSize * 6.8f);
	const float btnH = std::max(24.0f, dialogFontSize * 2.05f);
	const float btnPadX = std::max(10.0f, dialogFontSize * 1.1f);
	const float gap = std::max(10.0f, dialogFontSize * 1.15f);
	const float bottomPad = std::max(6.0f, dialogFontSize * 0.70f);

	auto resetButtonBounds = [](Button* btn) {
		btn->setMinSize(ImVec2(0.0f, 0.0f));
		btn->setMaxSize(ImVec2(FLT_MAX, FLT_MAX));
		btn->setSize(ImVec2(0.0f, 0.0f));
		btn->performLayout();
	};

	resetButtonBounds(m_button1);
	const float w1 = m_button1->visible()
		? std::max(minBtnW, m_button1->captionWidth() + btnPadX * 1.5f)
		: 0.0f;

	resetButtonBounds(m_button2);
	const float w2 = m_button2->visible()
		? std::max(minBtnW, m_button2->captionWidth() + btnPadX * 1.5f)
		: 0.0f;

	const float uniformW = std::max(w1, w2);
	const int visCount = (m_button1->visible() ? 1 : 0) + (m_button2->visible() ? 1 : 0);
	const float panelW = (visCount == 2)
		? (uniformW * 2.0f + gap)
		: (visCount == 1 ? uniformW : 0.0f);
	const float panelH = (visCount > 0) ? (btnH + bottomPad) : bottomPad;

	this->setFixedSize(ImVec2(panelW, panelH));

	float curX = 0.0f;
	if (m_button1->visible()) {
		m_button1->setFixedSize(ImVec2(uniformW, btnH));
		m_button1->performLayout();
		m_button1->setPosition(ImVec2(curX, 0.0f));
		curX += uniformW + gap;
	}
	if (m_button2->visible()) {
		m_button2->setFixedSize(ImVec2(uniformW, btnH));
		m_button2->performLayout();
		m_button2->setPosition(ImVec2(curX, 0.0f));
	}
}

/* DialogButtonPanel::DialogButton1 */

DialogButtonPanel::DialogButton1::DialogButton1()
		: Button("", UISettings::fontSize() * 0.43f)
{
	this->setPcDialogStyle(true);
}

void DialogButtonPanel::DialogButton1::touchPopEvent()
{
	if (auto* dialog = dynamic_cast<Dialog*>(this->parent()->parent())) {
		dialog->submit(1);
	}
}

/* DialogButtonPanel::DialogButton2 */

DialogButtonPanel::DialogButton2::DialogButton2()
		: Button("", UISettings::fontSize() * 0.43f)
{
	this->setPcDialogStyle(true);
}

void DialogButtonPanel::DialogButton2::touchPopEvent()
{
	if (auto* dialog = dynamic_cast<Dialog*>(this->parent()->parent())) {
		dialog->submit(0);
	}
}
