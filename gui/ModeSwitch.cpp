#include "ModeSwitch.hpp"

ModeSwitch::ModeSwitch(QWidget* parent)
	: PillSwitch(tr("Analysis"), tr("Play"), parent) {
	connect(this, &PillSwitch::indexRequested, this, [this](int index) {
		emit modeRequested(index == 0 ? ViewMode::ANALYSIS : ViewMode::PLAY);
	});
}

void ModeSwitch::setMode(ViewMode mode) {
	setIndex(mode == ViewMode::PLAY ? 1 : 0);
}

ViewMode ModeSwitch::getMode() const {
	return getIndex() == 1 ? ViewMode::PLAY : ViewMode::ANALYSIS;
}
