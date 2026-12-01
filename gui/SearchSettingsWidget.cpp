#include "SearchSettingsWidget.hpp"

#include <algorithm>
#include <cstdlib>

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>

#include "PillSwitch.hpp"

namespace {

QString getPlyText(int plies) {
	return plies == 1 ? QObject::tr("1 ply") : QObject::tr("%1 plies").arg(plies);
}

QString getQuiescenceText(int plies) {
	return plies == 0 ? QObject::tr("off") : QObject::tr("+%1").arg(getPlyText(plies));
}

QString getTimeText(int ms) {
	if (ms >= 60000 && ms % 60000 == 0) {
		return QObject::tr("%1 min").arg(ms / 60000);
	}
	return QObject::tr("%1 s").arg(ms / 1000.0, 0, 'g', 3);
}

//the slider position of the time step closest to ms
int getTimeStep(int ms) {
	int best = 0;
	for (int step = 1; step < static_cast<int>(SEARCH_TIME_STEPS_MS.size()); ++step) {
		if (std::abs(SEARCH_TIME_STEPS_MS[static_cast<std::size_t>(step)] - ms) < std::abs(SEARCH_TIME_STEPS_MS[static_cast<std::size_t>(best)] - ms)) {
			best = step;
		}
	}
	return best;
}

} // !namespace

SearchSettingsWidget::SearchSettingsWidget(const QString& depthTip, const QString& timeTip, const QString& prefix,
	int defaultDepth, QWidget* parent)
	: QWidget(parent)
	, settingsPrefix(prefix)
	, depthTip(depthTip)
	, timeTip(timeTip) {
	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(4);

	const QSettings settings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION);
	limit.mode = settings.value(settingsPrefix + "/limit").toString() == "time" ? SearchLimitMode::TIME : SearchLimitMode::DEPTH;
	limit.depth = std::clamp(settings.value(settingsPrefix + "/depth", defaultDepth).toInt(), MIN_SEARCH_DEPTH, MAX_SEARCH_DEPTH);
	limit.timeMs = SEARCH_TIME_STEPS_MS[static_cast<std::size_t>(getTimeStep(settings.value(settingsPrefix + "/time", DEFAULT_SEARCH_TIME_MS).toInt()))];
	quiescenceDepth = std::clamp(settings.value(settingsPrefix + "/quiescence", DEFAULT_QUIESCENCE_DEPTH).toInt(),
		MIN_QUIESCENCE_DEPTH, MAX_QUIESCENCE_DEPTH);

	//the limit: the pill is the caption, the slider below it switches between plies and seconds
	limitSwitch = new PillSwitch(tr("Depth"), tr("Time"), this, 12, 3);
	limitSwitch->setIndex(limit.isTimed() ? 1 : 0, false);
	limitSlider = addSlider(limitSwitch, {}, 0, 0, limitValue);
	applyMode();
	connect(limitSwitch, &PillSwitch::indexRequested, this, [this](int index) {
		const SearchLimitMode mode = index == 1 ? SearchLimitMode::TIME : SearchLimitMode::DEPTH;
		if (mode == limit.mode) {
			return;
		}
		limit.mode = mode;
		limitSwitch->setIndex(index);
		applyMode();
		saveLimit();
		emit limitChanged(limit);
	});
	connect(limitSlider, &QSlider::valueChanged, this, [this](int value) {
		if (limit.isTimed()) {
			limit.timeMs = SEARCH_TIME_STEPS_MS[static_cast<std::size_t>(value)];
			limitValue->setText(getTimeText(limit.timeMs));
		} else {
			limit.depth = value;
			limitValue->setText(getPlyText(value));
		}
		saveLimit();
		emit limitChanged(limit);
	});

	//captures behind the horizon: only with a fixed depth, a timed search keeps the value it had
	quiescenceBox = new QWidget(this);
	auto* quiescenceLayout = new QVBoxLayout(quiescenceBox);
	quiescenceLayout->setContentsMargins(0, 6, 0, 0);
	quiescenceLayout->setSpacing(4);
	layout->addWidget(quiescenceBox);
	auto* quiescenceCaption = new QLabel(tr("Captures after that"), quiescenceBox);
	QFont captionFont = quiescenceCaption->font();
	captionFont.setBold(true);
	quiescenceCaption->setFont(captionFont);
	QSlider* quiescenceSlider = addSlider(quiescenceCaption,
		tr("Behind the horizon the engine keeps playing out captures for up to this many half-moves, so it doesn't stop "
			"counting in the middle of an exchange (quiescence search). 0 switches it off."),
		MIN_QUIESCENCE_DEPTH, MAX_QUIESCENCE_DEPTH, quiescenceValue, quiescenceBox);
	quiescenceSlider->setValue(quiescenceDepth);
	quiescenceValue->setText(getQuiescenceText(quiescenceDepth));
	connect(quiescenceSlider, &QSlider::valueChanged, this, [this](int value) {
		quiescenceDepth = value;
		quiescenceValue->setText(getQuiescenceText(value));
		QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).setValue(settingsPrefix + "/quiescence", value);
		emit quiescenceDepthChanged(value);
	});
	quiescenceBox->setVisible(!limit.isTimed());

	//the engine stops thinking and answers with the best move it has so far; only while it thinks for this view
	moveNowButton = new QPushButton(tr("Move now"), this);
	moveNowButton->setFocusPolicy(Qt::NoFocus);
	moveNowButton->setCursor(Qt::PointingHandCursor);
	moveNowButton->setEnabled(false);
	layout->addSpacing(4);
	layout->addWidget(moveNowButton);
	connect(moveNowButton, &QPushButton::clicked, this, &SearchSettingsWidget::moveNowRequested);
}

void SearchSettingsWidget::setMoveNowText(const QString& tip) {
	moveNowButton->setToolTip(tip);
}

void SearchSettingsWidget::setEngineThinking(bool thinking) {
	moveNowButton->setEnabled(thinking);
}

//caption and value in one row, the slider below; the value label is handed back
QSlider* SearchSettingsWidget::addSlider(QWidget* caption, const QString& tip, int minimum, int maximum, QLabel*& value,
	QWidget* box) {
	if (box == nullptr) {
		box = this;
	}
	auto* layout = static_cast<QVBoxLayout*>(box->layout());
	auto* row = new QHBoxLayout;
	value = new QLabel(box);
	row->addWidget(caption);
	row->addStretch(1);
	row->addWidget(value);
	layout->addLayout(row);

	auto* slider = new QSlider(Qt::Horizontal, box);
	slider->setRange(minimum, maximum);
	slider->setPageStep(1);
	slider->setTickPosition(QSlider::TicksBelow);
	slider->setTickInterval(1);
	slider->setFocusPolicy(Qt::NoFocus);	//the arrow keys stay with the key bindings
	slider->setCursor(Qt::PointingHandCursor);
	slider->setToolTip(tip);
	caption->setToolTip(tip);
	layout->addWidget(slider);
	return slider;
}

void SearchSettingsWidget::applyMode() {
	const QSignalBlocker blocker(limitSlider);	//setRange/setValue would report a change that isn't one
	const QString& tip = limit.isTimed() ? timeTip : depthTip;
	if (limit.isTimed()) {
		limitSlider->setRange(0, static_cast<int>(SEARCH_TIME_STEPS_MS.size()) - 1);
		limitSlider->setValue(getTimeStep(limit.timeMs));
		limitValue->setText(getTimeText(limit.timeMs));
	} else {
		limitSlider->setRange(MIN_SEARCH_DEPTH, MAX_SEARCH_DEPTH);
		limitSlider->setValue(limit.depth);
		limitValue->setText(getPlyText(limit.depth));
	}
	limitSlider->setToolTip(tip);
	if (quiescenceBox != nullptr) {
		quiescenceBox->setVisible(!limit.isTimed());
	}
	limitSwitch->setToolTip(tr("Limit the engine by depth (plies) or by thinking time.") + "\n\n" + tip);
}

void SearchSettingsWidget::saveLimit() const {
	QSettings settings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION);
	settings.setValue(settingsPrefix + "/limit", limit.isTimed() ? "time" : "depth");
	settings.setValue(settingsPrefix + "/depth", limit.depth);
	settings.setValue(settingsPrefix + "/time", limit.timeMs);
}
