#pragma once

class EditBox : public Widget {
public:
	EditBox();

	void setPasswordMode(bool password);
	bool passwordMode() const { return m_passwordMode; }

	virtual void performLayout() override;
	virtual void touchPopEvent() override;
	virtual void draw(ImGuiRenderer* renderer) override;
	virtual void keyboardEvent(const std::string& input) override;

	const std::string& text() const { return m_input; }

private:
	Label* m_label;
	std::string m_input;
	bool m_passwordMode;
};