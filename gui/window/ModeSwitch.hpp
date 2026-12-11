#ifndef MODESWITCH_HPP
#define MODESWITCH_HPP

#include "GuiTypes.hpp"
#include "PillSwitch.hpp"

//"Analysis | Play" pill in the toolbar; the raised highlight slides over to the current view
class ModeSwitch : public PillSwitch {
	Q_OBJECT

public:
	explicit ModeSwitch(QWidget* parent = nullptr);

	void setMode(ViewMode mode);	//animated, emits nothing
	ViewMode getMode() const;

signals:
	void modeRequested(ViewMode mode);	//a segment was clicked, the window switches and calls setMode()
};

#endif
