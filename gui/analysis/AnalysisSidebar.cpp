#include "AnalysisSidebar.hpp"

#include <algorithm>
#include <cmath>

#include <QCheckBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QSlider>
#include <QSettings>
#include <QVBoxLayout>
#include <QVariantAnimation>

#include "Doorman.hpp"
#include "EvalCriteriaWidget.hpp"
#include "EvalScoreWidget.hpp"
#include "PositionalInsightsWidget.hpp"
#include "SearchSettingsWidget.hpp"
#include "SearchStatusLine.hpp"
#include "KeyBindings.hpp"

namespace {

constexpr int MIN_SIDEBAR_WIDTH = 316;
constexpr int MAX_SIDEBAR_WIDTH = 660;
constexpr int TWO_COLUMNS_WIDTH = 560;	//from here on the parts are arranged in two columns
constexpr int GAP_TO_BOARD = 12;
constexpr int SLIDE_DURATION = 240;
const char* const SHOWN_KEY = "layout/analysisSidebarShown";
const char* const ARROW_KEY = "engine/showArrow";
const char* const CONTROL_KEY = "analysis/controlDepth";
const char* const TINT_KEY = "analysis/controlTintPercent";

int controlDepthToSlider(int depth) {
	return depth >= CONTROL_TRACK_DEPTH ? MAX_CONTROL_DEPTH + 1 : std::clamp(depth, 0, MAX_CONTROL_DEPTH);
}

int sliderToControlDepth(int position) {
	return position > MAX_CONTROL_DEPTH ? CONTROL_TRACK_DEPTH : position;
}

} // !namespace

AnalysisSidebar::AnalysisSidebar(Doorman& doorman, KeyBindings& keyBindings, QWidget* parent)
	: QWidget(parent)
	, fullWidth(MIN_SIDEBAR_WIDTH) {
	setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);

	auto* column = new QWidget;
	column->setAutoFillBackground(false);
	grid = new QGridLayout(column);
	grid->setContentsMargins(GAP_TO_BOARD, 0, 0, 0);
	grid->setHorizontalSpacing(16);
	grid->setVerticalSpacing(10);
	//the sidebar's settings come in two groups under a small header each: what the GUI shows (display) and how the
	//engine searches (engine), so it's clear which sliders cost thinking time and which only change the picture
	const auto addSectionHeader = [](QVBoxLayout* sectionLayout, QWidget* section, const QString& title) {
		auto* row = new QHBoxLayout;
		row->setSpacing(8);
		auto* label = new QLabel(title, section);
		QFont headerFont = label->font();
		headerFont.setBold(true);
		headerFont.setCapitalization(QFont::AllUppercase);
		headerFont.setLetterSpacing(QFont::PercentageSpacing, 108);
		headerFont.setPointSizeF(headerFont.pointSizeF() * 0.85);
		label->setFont(headerFont);
		label->setForegroundRole(QPalette::PlaceholderText);
		auto* line = new QFrame(section);
		line->setFrameShape(QFrame::HLine);
		line->setFrameShadow(QFrame::Plain);
		line->setForegroundRole(QPalette::Mid);
		row->addWidget(label);
		row->addWidget(line, 1);
		sectionLayout->addLayout(row);
		sectionLayout->addSpacing(2);
	};
	//caption and value in one row, the slider below, like the engine's sliders
	const auto addSlider = [](QVBoxLayout* sectionLayout, QWidget* section, const QString& caption, const QString& tip,
		int minimum, int maximum, QLabel*& value) {
		auto* row = new QHBoxLayout;
		auto* captionLabel = new QLabel(caption, section);
		QFont captionFont = captionLabel->font();
		captionFont.setBold(true);
		captionLabel->setFont(captionFont);
		value = new QLabel(section);
		row->addWidget(captionLabel);
		row->addStretch(1);
		row->addWidget(value);
		sectionLayout->addLayout(row);
		auto* slider = new QSlider(Qt::Horizontal, section);
		slider->setRange(minimum, maximum);
		slider->setPageStep(1);
		slider->setTickPosition(QSlider::TicksBelow);
		slider->setTickInterval(1);
		slider->setFocusPolicy(Qt::NoFocus);	//the arrow keys stay with the key bindings
		slider->setCursor(Qt::PointingHandCursor);
		for (QWidget* widget : std::initializer_list<QWidget*>{slider, captionLabel, value}) {
			widget->setToolTip(tip);
		}
		sectionLayout->addWidget(slider);
		return slider;
	};

	//display: the board control tint (how far down the engine's best line, how strong) and the engine's arrow
	displaySettings = new QWidget(column);
	auto* displayLayout = new QVBoxLayout(displaySettings);
	displayLayout->setContentsMargins(0, 0, 0, 0);
	displayLayout->setSpacing(4);
	addSectionHeader(displayLayout, displaySettings, tr("Display"));

	controlSlider = addSlider(displayLayout, displaySettings, tr("Board control"),
		tr("Tints the board by who controls which area: brighter belongs to white, darker to black. "
			"The slider picks how many half-moves down the engine's best line the board is looked at, so you see where the "
			"line is heading. Off leaves the board as it is; at the right end it follows the line as far as the engine has looked."),
		0, MAX_CONTROL_DEPTH + 1, controlValue);
	controlDepth = QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).value(CONTROL_KEY, DEFAULT_CONTROL_DEPTH).toInt();
	controlSlider->setValue(controlDepthToSlider(controlDepth));	//not connected yet: no change

	displayLayout->addSpacing(4);
	tintSlider = addSlider(displayLayout, displaySettings, tr("Tint strength"),
		tr("How strongly the board control shows on the squares."),
		MIN_CONTROL_TINT_PERCENT / CONTROL_TINT_STEP_PERCENT, 100 / CONTROL_TINT_STEP_PERCENT, tintValue);
	tintPercent = std::clamp(QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).value(TINT_KEY, DEFAULT_CONTROL_TINT_PERCENT).toInt(),
		MIN_CONTROL_TINT_PERCENT, 100);
	tintSlider->setValue(tintPercent / CONTROL_TINT_STEP_PERCENT);

	const auto updateControlLabels = [this] {
		controlValue->setText(controlDepth == 0 ? tr("Off")
			: controlDepth >= CONTROL_TRACK_DEPTH ? tr("Track current depth")
			: controlDepth == 1 ? tr("1 ply ahead") : tr("%1 plies ahead").arg(controlDepth));
		tintValue->setText(QString("%1 %").arg(tintPercent));
		tintSlider->setEnabled(controlDepth > 0);	//nothing to tint
	};
	updateControlLabels();
	connect(controlSlider, &QSlider::valueChanged, this, [this, updateControlLabels](int position) {
		controlDepth = sliderToControlDepth(position);
		QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).setValue(CONTROL_KEY, controlDepth);
		updateControlLabels();
		emit controlDepthChanged(controlDepth);
	});
	connect(tintSlider, &QSlider::valueChanged, this, [this, updateControlLabels, &doorman](int position) {
		tintPercent = position * CONTROL_TINT_STEP_PERCENT;
		QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).setValue(TINT_KEY, tintPercent);
		updateControlLabels();
		doorman.setControlTintStrength(tintPercent / 100.0);
	});
	doorman.setControlTintStrength(tintPercent / 100.0);

	engineArrow = new QCheckBox(tr("Show the engine's arrow"), displaySettings);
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
	displayLayout->addSpacing(4);
	displayLayout->addWidget(engineArrow);

	//engine: how deep the engine analyses, like the play view's setting but its own, and how far it has got
	engineSettings = new QWidget(column);
	auto* engineLayout = new QVBoxLayout(engineSettings);
	engineLayout->setContentsMargins(0, 0, 0, 0);
	engineLayout->setSpacing(4);
	addSectionHeader(engineLayout, engineSettings, tr("Engine"));
	searchSettings = new SearchSettingsWidget(
		tr("How many half-moves the engine searches for the score and its arrow. Deeper is more exact, but slower."),
		tr("How long the engine may think about every position for the score and its arrow. It looks one half-move deeper "
			"after the other and shows the deepest result it finished in time. With both limits off it keeps going "
			"until the position changes."),
		QStringLiteral("engine/analysis"), DEFAULT_ANALYSIS_DEPTH, true, engineSettings);
	engineLayout->addWidget(searchSettings);
	connect(searchSettings, &SearchSettingsWidget::limitChanged, this, &AnalysisSidebar::searchLimitChanged);
	connect(searchSettings, &SearchSettingsWidget::quiescenceDepthChanged, this, &AnalysisSidebar::quiescenceDepthChanged);
	connect(searchSettings, &SearchSettingsWidget::moveNowRequested, this, &AnalysisSidebar::moveNowRequested);
	searchSettings->setMoveNowText(tr("The engine stops analysing this position: its arrow and score show the best move "
		"it has found so far. It analyses again when the position changes."));
	searchStatus = new SearchStatusLine(engineSettings);
	engineLayout->addSpacing(4);
	engineLayout->addWidget(searchStatus);

	//the score first, then why, what the position is about, and the display and engine settings
	scoreCard = new EvalScoreWidget(doorman, column);
	criteriaCard = new EvalCriteriaWidget(doorman, column);
	insightsCard = new PositionalInsightsWidget(doorman, column);
	arrangeParts();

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
	content->setGeometry(width() - fullWidth, 0, fullWidth, height());	//anchored right: slides out over the window edge
}

void AnalysisSidebar::applyProgress() {
	const int visibleWidth = static_cast<int>(std::lround(fullWidth * progress));
	setFixedWidth(visibleWidth);
	setVisible(visibleWidth > 0);
	content->setGeometry(visibleWidth - fullWidth, 0, fullWidth, height());
}

void AnalysisSidebar::setRoom(int width) {
	const int newWidth = std::clamp(width, MIN_SIDEBAR_WIDTH, MAX_SIDEBAR_WIDTH);
	if (newWidth == fullWidth) {
		return;
	}
	const bool rearrange = (newWidth >= TWO_COLUMNS_WIDTH) != (fullWidth >= TWO_COLUMNS_WIDTH);
	fullWidth = newWidth;
	if (rearrange) {
		arrangeParts();
	}
	applyProgress();
}

void AnalysisSidebar::arrangeParts() {
	for (QWidget* part : {scoreCard, criteriaCard, insightsCard, displaySettings, engineSettings}) {
		grid->removeWidget(part);
	}
	const bool wide = fullWidth >= TWO_COLUMNS_WIDTH;
	if (wide) {
		grid->addWidget(scoreCard, 0, 0, Qt::AlignTop);
		grid->addWidget(criteriaCard, 0, 1);
		grid->addWidget(insightsCard, 1, 0, 1, 2);
		grid->addWidget(displaySettings, 2, 0, Qt::AlignTop);
		grid->addWidget(engineSettings, 2, 1, Qt::AlignTop);
	} else {
		int row = 0;
		for (QWidget* part : {scoreCard, criteriaCard, insightsCard, displaySettings, engineSettings}) {
			grid->addWidget(part, row++, 0);
		}
	}
	grid->setColumnStretch(0, 1);
	grid->setColumnStretch(1, wide ? 1 : 0);
	grid->setRowStretch(5, 1);	//everything at the top
}

QWidget* AnalysisSidebar::getScoreCard() const {
	return scoreCard;
}

QWidget* AnalysisSidebar::getCriteriaCard() const {
	return criteriaCard;
}

QWidget* AnalysisSidebar::getDisplaySettings() const {
	return displaySettings;
}

QWidget* AnalysisSidebar::getEngineSettings() const {
	return engineSettings;
}

QWidget* AnalysisSidebar::getInsightsCard() const {
	return insightsCard;
}

void AnalysisSidebar::scrollTo(QWidget* part) {
	if (part != nullptr) {
		content->ensureWidgetVisible(part, 0, 0);
	}
}
