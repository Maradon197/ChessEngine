#include "AnalysisSidebar.hpp"

#include <algorithm>
#include <cmath>

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QSettings>
#include <QVBoxLayout>
#include <QVariantAnimation>

#include "EvalCriteriaWidget.hpp"
#include "EvalScoreWidget.hpp"
#include "MoveExplanationWidget.hpp"
#include "SearchSettingsWidget.hpp"
#include "SearchStatusLine.hpp"
#include "KeyBindings.hpp"

namespace {

constexpr int SIDEBAR_WIDTH = 316;
constexpr int GAP_TO_BOARD = 12;
constexpr int SLIDE_DURATION = 240;
const char* const SHOWN_KEY = "layout/analysisSidebarShown";
const char* const ARROW_KEY = "engine/showArrow";
const char* const CONTROL_KEY = "analysis/controlDepth";

int controlDepthToSlider(int depth) {
	return depth >= CONTROL_TRACK_DEPTH ? MAX_CONTROL_DEPTH + 1 : std::clamp(depth, 0, MAX_CONTROL_DEPTH);
}

int sliderToControlDepth(int position) {
	return position > MAX_CONTROL_DEPTH ? CONTROL_TRACK_DEPTH : position;
}

} // !namespace

AnalysisSidebar::AnalysisSidebar(Doorman& doorman, KeyBindings& keyBindings, QWidget* parent)
	: QWidget(parent) {
	setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);

	auto* column = new QWidget;
	column->setAutoFillBackground(false);
	auto* layout = new QVBoxLayout(column);
	layout->setContentsMargins(GAP_TO_BOARD, 0, 0, 0);
	layout->setSpacing(10);
	//how deep the engine analyses, like the play view's setting but its own
	auto* depthSettings = new QWidget(column);
	auto* depthLayout = new QVBoxLayout(depthSettings);
	depthLayout->setContentsMargins(0, 0, 0, 0);
	depthLayout->setSpacing(4);
	searchSettings = new SearchSettingsWidget(
		tr("How many half-moves the engine searches for the score and its arrow. Deeper is more exact, but slower."),
		tr("How long the engine may think about every position for the score and its arrow. It looks one half-move deeper "
			"after the other and shows the deepest result it finished in time. With both limits off it keeps going "
			"until the position changes."),
		QStringLiteral("engine/analysis"), DEFAULT_ANALYSIS_DEPTH, true, depthSettings);
	depthLayout->addWidget(searchSettings);
	connect(searchSettings, &SearchSettingsWidget::limitChanged, this, &AnalysisSidebar::searchLimitChanged);
	connect(searchSettings, &SearchSettingsWidget::quiescenceDepthChanged, this, &AnalysisSidebar::quiescenceDepthChanged);
	connect(searchSettings, &SearchSettingsWidget::moveNowRequested, this, &AnalysisSidebar::moveNowRequested);
	searchSettings->setMoveNowText(tr("The engine stops analysing this position: its arrow and score show the best move "
		"it has found so far. It analyses again when the position changes."));

	engineArrow = new QCheckBox(tr("Show the engine's arrow"), depthSettings);
	engineArrow->setFocusPolicy(Qt::NoFocus);
	engineArrow->setCursor(Qt::PointingHandCursor);
	QFont smallFont = engineArrow->font();
	smallFont.setPointSizeF(smallFont.pointSizeF() * 0.9);
	engineArrow->setFont(smallFont);
	engineArrow->setChecked(QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).value(ARROW_KEY, true).toBool());
	connect(engineArrow, &QCheckBox::toggled, this, [this](bool shown) {
		QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).setValue(ARROW_KEY, shown);
		emit engineArrowShownChanged(shown);
	});
	depthLayout->addWidget(engineArrow);

	searchStatus = new SearchStatusLine(depthSettings);
	depthLayout->addSpacing(2);
	depthLayout->addWidget(searchStatus);

	//board control: the tint on the board, from a position further down the engine's best line
	auto* controlSettings = new QWidget(column);
	auto* controlLayout = new QVBoxLayout(controlSettings);
	controlLayout->setContentsMargins(0, 0, 0, 0);
	controlLayout->setSpacing(4);
	const QString controlTip = tr("Tints the board by who controls which area: brighter belongs to white, darker to black. "
		"The slider picks how many half-moves down the engine's best line the board is looked at, so you see where the "
		"line is heading. Off leaves the board as it is; at the right end it follows the line as far as the engine has looked.");
	auto* controlRow = new QHBoxLayout;
	auto* controlCaption = new QLabel(tr("Board control"), controlSettings);
	QFont captionFont = controlCaption->font();
	captionFont.setBold(true);
	controlCaption->setFont(captionFont);
	controlValue = new QLabel(controlSettings);
	controlRow->addWidget(controlCaption);
	controlRow->addStretch(1);
	controlRow->addWidget(controlValue);
	controlLayout->addLayout(controlRow);
	controlSlider = new QSlider(Qt::Horizontal, controlSettings);
	controlSlider->setRange(0, MAX_CONTROL_DEPTH + 1);
	controlSlider->setPageStep(1);
	controlSlider->setTickPosition(QSlider::TicksBelow);
	controlSlider->setTickInterval(1);
	controlSlider->setFocusPolicy(Qt::NoFocus);	//the arrow keys stay with the key bindings
	controlSlider->setCursor(Qt::PointingHandCursor);
	for (QWidget* widget : std::initializer_list<QWidget*>{controlSlider, controlCaption, controlValue}) {
		widget->setToolTip(controlTip);
	}
	controlLayout->addWidget(controlSlider);
	controlDepth = QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).value(CONTROL_KEY, DEFAULT_CONTROL_DEPTH).toInt();
	{
		const QSignalBlocker blocker(controlSlider);
		controlSlider->setValue(controlDepthToSlider(controlDepth));
	}
	const auto updateControlLabel = [this] {
		controlValue->setText(controlDepth == 0 ? tr("Off")
			: controlDepth >= CONTROL_TRACK_DEPTH ? tr("Track current depth")
			: controlDepth == 1 ? tr("1 ply ahead") : tr("%1 plies ahead").arg(controlDepth));
	};
	updateControlLabel();
	connect(controlSlider, &QSlider::valueChanged, this, [this, updateControlLabel](int position) {
		controlDepth = sliderToControlDepth(position);
		QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).setValue(CONTROL_KEY, controlDepth);
		updateControlLabel();
		emit controlDepthChanged(controlDepth);
	});

	//the score first, then why, the board tint, the engine settings, and at the bottom why the arrow's move:
	//it changes size while the engine searches, down there it doesn't push anything else around
	layout->addWidget(new EvalScoreWidget(doorman, column));
	layout->addWidget(new EvalCriteriaWidget(doorman, column));
	layout->addWidget(controlSettings);
	layout->addWidget(depthSettings);
	layout->addWidget(new MoveExplanationWidget(doorman, column));
	layout->addStretch(1);

	content = new QScrollArea(this);
	content->setFrameShape(QFrame::NoFrame);
	content->setFocusPolicy(Qt::NoFocus);
	content->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	content->setWidgetResizable(true);
	content->viewport()->setAutoFillBackground(false);
	content->setWidget(column);

	slide = new QVariantAnimation(this);
	connect(slide, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
		progress = value.toReal();
		applyProgress();
	});

	//held: hidden until the key goes down; toggled: as the user left it
	const bool startShown = keyBindings.getMode(KeyAction::TOGGLE_SIDEBAR) == KeyMode::TOGGLE
		&& QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).value(SHOWN_KEY, true).toBool();
	shown = startShown;
	progress = startShown ? 1 : 0;
	applyProgress();

	keyBindings.bindVisibility(KeyAction::TOGGLE_SIDEBAR, *this, [this] { return isShown(); },
		[this, &keyBindings](bool show) {
			setShown(show);
			if (keyBindings.getMode(KeyAction::TOGGLE_SIDEBAR) == KeyMode::TOGGLE) {
				QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).setValue(SHOWN_KEY, show);
			}
		});
}

void AnalysisSidebar::setShown(bool show) {
	if (shown == show) {
		return;
	}
	shown = show;
	const qreal target = show ? 1 : 0;
	slide->stop();
	slide->setEasingCurve(show ? QEasingCurve::OutCubic : QEasingCurve::InOutCubic);
	slide->setStartValue(progress);
	slide->setEndValue(target);
	slide->setDuration(std::max(1, static_cast<int>(SLIDE_DURATION * std::abs(target - progress))));
	slide->start();
}

bool AnalysisSidebar::isShown() const {
	return shown;
}

EngineSearchLimit AnalysisSidebar::getSearchLimit() const {
	return searchSettings->getLimit();
}

int AnalysisSidebar::getQuiescenceDepth() const {
	return searchSettings->getQuiescenceDepth();
}

int AnalysisSidebar::getControlDepth() const {
	return controlDepth;
}

bool AnalysisSidebar::isEngineArrowShown() const {
	return engineArrow->isChecked();
}

void AnalysisSidebar::setSearchRecorder(SearchRecorder& recorder) {
	searchStatus->setRecorder(recorder);
}

void AnalysisSidebar::setEngineThinking(bool thinking) {
	searchSettings->setEngineThinking(thinking);
}

void AnalysisSidebar::setSearchStatusShown(bool shown) {
	searchStatus->setVisible(shown);
}

void AnalysisSidebar::resizeEvent(QResizeEvent* event) {
	QWidget::resizeEvent(event);
	content->setGeometry(width() - SIDEBAR_WIDTH, 0, SIDEBAR_WIDTH, height());	//anchored right: slides out over the window edge
}

void AnalysisSidebar::applyProgress() {
	const int visibleWidth = static_cast<int>(std::lround(SIDEBAR_WIDTH * progress));
	setFixedWidth(visibleWidth);
	setVisible(visibleWidth > 0);
	content->setGeometry(visibleWidth - SIDEBAR_WIDTH, 0, SIDEBAR_WIDTH, height());
}
