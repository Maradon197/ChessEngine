#include "SearchSettingsWidget.hpp"

#include <algorithm>
#include <cstdlib>

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QVBoxLayout>

namespace {

const QColor SLOW_COLOR(225, 70, 60);	//the depth slider's red end and its value beyond SLOW_SEARCH_DEPTH
constexpr int SLOW_BAND_ALPHA = 55;

//the slider position past the last real step means "no limit"
constexpr int UNLIMITED_DEPTH_POSITION = MAX_SEARCH_DEPTH + 1;
constexpr int UNLIMITED_TIME_POSITION = static_cast<int>(SEARCH_TIME_STEPS_MS.size());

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

QString getNoLimitText() {
	return QObject::tr("no limit");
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

int depthToPosition(int depth) {
	return depth == UNLIMITED_SEARCH_DEPTH ? UNLIMITED_DEPTH_POSITION : depth;
}

int positionToDepth(int position) {
	return position >= UNLIMITED_DEPTH_POSITION ? UNLIMITED_SEARCH_DEPTH : position;
}

int timeToPosition(int ms) {
	return ms == UNLIMITED_SEARCH_TIME ? UNLIMITED_TIME_POSITION : getTimeStep(ms);
}

int positionToTime(int position) {
	return position >= UNLIMITED_TIME_POSITION ? UNLIMITED_SEARCH_TIME : SEARCH_TIME_STEPS_MS[static_cast<std::size_t>(position)];
}

//a slider that tints the part of its range from slowFrom on red, behind the groove and the handle
class LimitSlider : public QSlider {
public:
	LimitSlider(int slowFrom, QWidget* parent)
		: QSlider(Qt::Horizontal, parent)
		, slowFrom(slowFrom) {}

protected:
	void paintEvent(QPaintEvent* event) override {
		if (slowFrom <= maximum()) {
			QStyleOptionSlider option;
			initStyleOption(&option);
			const int handle = style()->pixelMetric(QStyle::PM_SliderLength, &option, this);
			const int span = width() - handle;
			const auto centerOf = [&](int value) {
				return style()->sliderPositionFromValue(minimum(), maximum(), value, span) + handle / 2.0;
			};
			//from halfway between the last normal value and the first slow one to the right end
			const qreal left = slowFrom > minimum() ? (centerOf(slowFrom - 1) + centerOf(slowFrom)) / 2 : 0;
			QPainter painter(this);
			painter.setRenderHint(QPainter::Antialiasing);
			painter.setPen(Qt::NoPen);
			QColor band = SLOW_COLOR;
			band.setAlpha(SLOW_BAND_ALPHA);
			painter.setBrush(band);
			painter.drawRoundedRect(QRectF(left, 1, width() - left - 1, height() - 2), 4, 4);
		}
		QSlider::paintEvent(event);
	}

private:
	int slowFrom;
};

} // !namespace

SearchSettingsWidget::SearchSettingsWidget(const QString& depthTip, const QString& timeTip, const QString& prefix,
	int defaultDepth, bool bothUnlimitedAllowed, QWidget* parent)
	: QWidget(parent)
	, settingsPrefix(prefix)
	, allowBothUnlimited(bothUnlimitedAllowed) {
	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(4);

	QSettings settings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION);
	//new defaults: what was saved under the old ones starts over from them, once
	if (settings.value(settingsPrefix + "/defaultsVersion", 1).toInt() < SEARCH_DEFAULTS_VERSION) {
		for (const char* key : {"/limit", "/depth", "/time", "/quiescence"}) {
			settings.remove(settingsPrefix + key);
		}
		settings.setValue(settingsPrefix + "/defaultsVersion", SEARCH_DEFAULTS_VERSION);
	}
	const int storedDepth = settings.value(settingsPrefix + "/depth", defaultDepth).toInt();
	limit.depth = storedDepth == UNLIMITED_SEARCH_DEPTH ? UNLIMITED_SEARCH_DEPTH : std::clamp(storedDepth, MIN_SEARCH_DEPTH, MAX_SEARCH_DEPTH);
	const int storedTime = settings.value(settingsPrefix + "/time", DEFAULT_SEARCH_TIME_MS).toInt();
	limit.timeMs = storedTime == UNLIMITED_SEARCH_TIME ? UNLIMITED_SEARCH_TIME : positionToTime(getTimeStep(storedTime));
	//settings from before both limits worked together: only the one that was picked applies, the other is lifted
	if (settings.contains(settingsPrefix + "/limit")) {
		if (settings.value(settingsPrefix + "/limit").toString() == "time") {
			limit.depth = UNLIMITED_SEARCH_DEPTH;
		} else {
			limit.timeMs = UNLIMITED_SEARCH_TIME;
		}
		settings.remove(settingsPrefix + "/limit");
	}
	if (!allowBothUnlimited && !limit.hasDepth() && !limit.hasTime()) {
		limit.depth = defaultDepth;
	}
	quiescenceDepth = std::clamp(settings.value(settingsPrefix + "/quiescence", DEFAULT_QUIESCENCE_DEPTH).toInt(),
		MIN_QUIESCENCE_DEPTH, MAX_QUIESCENCE_DEPTH);

	const QString both = tr("The engine stops at whichever limit it reaches first. All the way to the right means no limit.");
	const QString oneLimit = allowBothUnlimited ? QString()
		: "\n\n" + tr("While playing, only one of the two can be unlimited: the engine has to move eventually.");

	//depth, red where it gets slow, the far right is no limit
	depthSlider = addSlider(new LimitSlider(SLOW_SEARCH_DEPTH + 1, this), tr("Depth"),
		depthTip + "\n\n" + both + "\n" + tr("Red: past %1 plies the search can take very long.").arg(SLOW_SEARCH_DEPTH) + oneLimit,
		MIN_SEARCH_DEPTH, UNLIMITED_DEPTH_POSITION, depthValue);
	depthSlider->setValue(depthToPosition(limit.depth));
	connect(depthSlider, &QSlider::valueChanged, this, [this](int position) {
		if (!allowBothUnlimited && position == UNLIMITED_DEPTH_POSITION && !limit.hasTime()) {
			depthSlider->setValue(MAX_SEARCH_DEPTH);	//handled by the call this makes
			return;
		}
		limit.depth = positionToDepth(position);
		updateLabels();
		saveLimit();
		emit limitChanged(limit);
	});

	//time, the far right is no limit
	layout->addSpacing(2);
	timeSlider = addSlider(new LimitSlider(UNLIMITED_TIME_POSITION + 1, this), tr("Time"),
		timeTip + "\n\n" + both + oneLimit, 0, UNLIMITED_TIME_POSITION, timeValue);
	timeSlider->setValue(timeToPosition(limit.timeMs));
	connect(timeSlider, &QSlider::valueChanged, this, [this](int position) {
		if (!allowBothUnlimited && position == UNLIMITED_TIME_POSITION && !limit.hasDepth()) {
			timeSlider->setValue(UNLIMITED_TIME_POSITION - 1);
			return;
		}
		limit.timeMs = positionToTime(position);
		updateLabels();
		saveLimit();
		emit limitChanged(limit);
	});

	//captures behind the horizon
	layout->addSpacing(6);
	auto* quiescenceSlider = addSlider(new QSlider(Qt::Horizontal, this), tr("Captures after that"),
		tr("Behind the horizon the engine keeps playing out captures for up to this many half-moves, so it doesn't stop "
			"counting in the middle of an exchange (quiescence search). 0 switches it off."),
		MIN_QUIESCENCE_DEPTH, MAX_QUIESCENCE_DEPTH, quiescenceValue);
	quiescenceSlider->setValue(quiescenceDepth);
	connect(quiescenceSlider, &QSlider::valueChanged, this, [this](int value) {
		quiescenceDepth = value;
		quiescenceValue->setText(getQuiescenceText(value));
		QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).setValue(settingsPrefix + "/quiescence", value);
		emit quiescenceDepthChanged(value);
	});
	quiescenceValue->setText(getQuiescenceText(quiescenceDepth));
	updateLabels();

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
QSlider* SearchSettingsWidget::addSlider(QSlider* slider, const QString& captionText, const QString& tip, int minimum,
	int maximum, QLabel*& value) {
	auto* layout = static_cast<QVBoxLayout*>(this->layout());
	auto* row = new QHBoxLayout;
	auto* caption = new QLabel(captionText, this);
	QFont captionFont = caption->font();
	captionFont.setBold(true);
	caption->setFont(captionFont);
	value = new QLabel(this);
	row->addWidget(caption);
	row->addStretch(1);
	row->addWidget(value);
	layout->addLayout(row);

	const QSignalBlocker blocker(slider);	//the range and the first value aren't changes
	slider->setRange(minimum, maximum);
	slider->setPageStep(1);
	slider->setTickPosition(QSlider::TicksBelow);
	slider->setTickInterval(1);
	slider->setFocusPolicy(Qt::NoFocus);	//the arrow keys stay with the key bindings
	slider->setCursor(Qt::PointingHandCursor);
	slider->setToolTip(tip);
	caption->setToolTip(tip);
	value->setToolTip(tip);
	layout->addWidget(slider);
	return slider;
}

void SearchSettingsWidget::updateLabels() {
	depthValue->setText(limit.hasDepth() ? getPlyText(limit.depth) : getNoLimitText());
	const bool slow = !limit.hasDepth() || limit.depth > SLOW_SEARCH_DEPTH;
	depthValue->setStyleSheet(slow ? QString("color: %1;").arg(SLOW_COLOR.name()) : QString());
	timeValue->setText(limit.hasTime() ? getTimeText(limit.timeMs) : getNoLimitText());
}

void SearchSettingsWidget::saveLimit() const {
	QSettings settings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION);
	settings.setValue(settingsPrefix + "/depth", limit.depth);
	settings.setValue(settingsPrefix + "/time", limit.timeMs);
}
