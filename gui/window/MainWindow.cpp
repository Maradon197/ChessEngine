#include "MainWindow.hpp"

#include <optional>

#include <QAction>
#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QPropertyAnimation>
#include <QStackedWidget>
#include <QToolButton>

#include "AnalysisSidebar.hpp"
#include "BoardWidget.hpp"
#include "Doorman.hpp"
#include "FenDialog.hpp"
#include "FlightSchoolDialog.hpp"
#include "GameLibrary.hpp"
#include "GameListSidebar.hpp"
#include "KeyBindings.hpp"
#include "ModeSwitch.hpp"
#include "MoveTreeOverlay.hpp"
#include "PlayView.hpp"
#include "PrincipleDrawer.hpp"
#include "RheaVersion.hpp"
#include "SearchWindow.hpp"
#include "ToolBarWidget.hpp"
#include "TutorialOverlay.hpp"

namespace {

constexpr int FADE_DURATION = 170;

} // !namespace

MainWindow::MainWindow(Doorman& doorman, QWidget* parent)
	: QMainWindow(parent) {
	setWindowTitle(tr("Chess Engine GUI · %1").arg(QString::fromStdString(rhea::getFullName())));
	resize(1400, 900);

	keyBindings = new KeyBindings(*this);
	toolBar = new ToolBarWidget(doorman, *keyBindings, this);
	addToolBar(Qt::TopToolBarArea, toolBar);

	//view switch first in the toolbar
	modeSwitch = new ModeSwitch(toolBar);
	QAction* firstAction = toolBar->actions().value(0);
	toolBar->insertWidget(firstAction, modeSwitch);
	toolBar->insertSeparator(firstAction);

	toolBar->addSeparator();
	fenButton = new QToolButton(toolBar);
	fenButton->setText(QString::fromUtf8("Set up FEN…"));
	fenButton->setToolTip(tr("Analyse a position given in FEN notation"));
	fenButton->setFocusPolicy(Qt::NoFocus);
	toolBar->addWidget(fenButton);
	connect(fenButton, &QToolButton::clicked, this, [this] {
		if (const std::optional<Position> position = FenDialog::askForPosition(this)) {
			emit positionSetupRequested(*position);
		}
	});

	//tutorial, at the far right
	auto* toolBarSpacer = new QWidget(toolBar);
	toolBarSpacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
	toolBar->addWidget(toolBarSpacer);
	flightSchoolButton = new QToolButton(toolBar);
	flightSchoolButton->setText(tr("Flight School"));
	flightSchoolButton->setToolTip(tr("Launch the test suite: move generation, evaluation, search, tactics"));
	flightSchoolButton->setFocusPolicy(Qt::NoFocus);
	toolBar->addWidget(flightSchoolButton);
	tutorialButton = new QToolButton(toolBar);
	tutorialButton->setText(tr("Tutorial"));
	tutorialButton->setToolTip(tr("Show the tutorial again"));
	tutorialButton->setFocusPolicy(Qt::NoFocus);
	toolBar->addWidget(tutorialButton);

	views = new QStackedWidget(this);

	//analysis: board | evaluation, the sidebar slides away on its key and the board takes the room
	analysisView = new QWidget(views);
	analysisLayout = new QHBoxLayout(analysisView);
	analysisLayout->setContentsMargins(8, 8, 8, 8);
	analysisLayout->setSpacing(0);
	gameLibrary = new GameLibrary(this);
	gameList = new GameListSidebar(*gameLibrary, *keyBindings, analysisView);
	analysisLayout->addWidget(gameList);
	board = new BoardWidget(doorman, analysisView);
	analysisLayout->addWidget(board, 1);
	sidebar = new AnalysisSidebar(doorman, *keyBindings, analysisView);
	analysisLayout->addWidget(sidebar);
	views->addWidget(analysisView);
	analysisView->installEventFilter(this);	//both decide how much room is left next to the board
	gameList->installEventFilter(this);

	//play: the same board, it moves over when the view changes
	playView = new PlayView(doorman, *keyBindings, views);
	views->addWidget(playView);
	views->setCurrentWidget(analysisView);
	setCentralWidget(views);

	fadeCover = new QLabel(views);
	fadeCover->setAttribute(Qt::WA_TransparentForMouseEvents);
	fadeCover->hide();
	auto* fadeEffect = new QGraphicsOpacityEffect(fadeCover);
	fadeCover->setGraphicsEffect(fadeEffect);
	fade = new QPropertyAnimation(fadeEffect, "opacity", this);
	fade->setDuration(FADE_DURATION);
	fade->setEasingCurve(QEasingCurve::InOutQuad);
	connect(fade, &QPropertyAnimation::finished, fadeCover, [this] {
		fadeCover->hide();
		fadeCover->clear();	//frees the snapshot
	});

	//principles, slide up from the bottom (analysis only)
	principleDrawer = new PrincipleDrawer(doorman, *keyBindings, *this);

	//move tree, shown over everything (analysis only)
	moveTree = new MoveTreeOverlay(doorman, *keyBindings, *this);

	//what the engine is thinking, its own window (both views)
	searchWindow = new SearchWindow(*keyBindings, *this);
	connect(searchWindow, &SearchWindow::lineChosen, this, [this](NodeId origin, const std::vector<Move>& moves) {
		emit searchLineChosen(origin, moves);
		raise();
		activateWindow();
	});
	connect(sidebar, &AnalysisSidebar::searchLimitChanged, this, &MainWindow::analysisSearchLimitChanged);
	connect(sidebar, &AnalysisSidebar::quiescenceDepthChanged, this, &MainWindow::analysisQuiescenceDepthChanged);
	connect(sidebar, &AnalysisSidebar::moveNowRequested, this, &MainWindow::moveNowRequested);
	connect(playView, &PlayView::searchSettingsChanged, this, &MainWindow::playSearchSettingsChanged);
	connect(playView, &PlayView::moveNowRequested, this, &MainWindow::moveNowRequested);
	connect(sidebar, &AnalysisSidebar::engineArrowShownChanged, this, &MainWindow::engineArrowShownChanged);
	connect(sidebar, &AnalysisSidebar::controlDepthChanged, this, &MainWindow::controlDepthChanged);
	connect(searchWindow, &SearchWindow::shownChanged, sidebar, [this](bool shown) {
		sidebar->setSearchStatusShown(!shown);
		playView->setSearchStatusShown(!shown);
	});

	//tutorial, over everything else, so it is created last
	tutorial = new TutorialOverlay(*this, buildTutorialLessons(), [this](TutorialTarget target) { return getTutorialTarget(target); });
	tutorial->setKeyNames([this](KeyAction action) { return KeyBindings::getKeyName(keyBindings->getKey(action)); });
	connect(tutorial, &TutorialOverlay::lessonEntered, this, &MainWindow::enterTutorialLesson);
	connect(tutorial, &TutorialOverlay::finished, this, &MainWindow::endTutorial);
	connect(tutorialButton, &QToolButton::clicked, this, &MainWindow::startTutorial);
	connect(flightSchoolButton, &QToolButton::clicked, this, [this] {
		if (!flightSchool) flightSchool = new FlightSchoolDialog(getAnalysisQuiescenceDepth(), this);
		flightSchool->show();
		flightSchool->raise();
		flightSchool->activateWindow();
	});

	connect(modeSwitch, &ModeSwitch::modeRequested, this, &MainWindow::setViewMode);
	connect(playView, &PlayView::focusModeRequested, this, &MainWindow::setFocusMode);
	connect(playView, &PlayView::newGameRequested, this, &MainWindow::newGameRequested);
	connect(playView, &PlayView::analysisRequested, this, [this] { setViewMode(ViewMode::ANALYSIS); });
	connect(gameList, &GameListSidebar::gameChosen, this, &MainWindow::gameChosen);
	connect(gameList, &GameListSidebar::saveRequested, this, &MainWindow::gameSaveRequested);
	gameList->setSaveShown(true);
	connect(keyBindings, &KeyBindings::pressed, this, [this](KeyAction action) {
		switch (action) {
			case KeyAction::SWITCH_MODE:
				setViewMode(viewMode == ViewMode::ANALYSIS ? ViewMode::PLAY : ViewMode::ANALYSIS);
				break;
			case KeyAction::FOCUS_MODE:
				setFocusMode(!focusMode);
				break;
			case KeyAction::CLOSE_DRAWER:
				setFocusMode(false);
				break;
			case KeyAction::SEARCH_WINDOW:
				searchWindow->toggle();
				break;
			default:
				break;
		}
	});
	connect(keyBindings, &KeyBindings::changed, this, &MainWindow::updateSwitchTip);

	updateKeyScope();
	updateSwitchTip();
}

void MainWindow::setSearchRecorder(SearchRecorder& recorder) {
	searchWindow->setRecorder(recorder);
	sidebar->setSearchRecorder(recorder);
	playView->setSearchRecorder(recorder);
}

void MainWindow::setEngineThinking(bool thinking, ViewMode view) {
	sidebar->setEngineThinking(thinking && view == ViewMode::ANALYSIS);
	playView->setEngineThinking(thinking && view == ViewMode::PLAY);
}

EngineSearchLimit MainWindow::getPlaySearchLimit() const {
	return playView->getSearchLimit();
}

EngineSearchLimit MainWindow::getAnalysisSearchLimit() const {
	return sidebar->getSearchLimit();
}

int MainWindow::getPlayQuiescenceDepth() const {
	return playView->getQuiescenceDepth();
}

int MainWindow::getAnalysisQuiescenceDepth() const {
	return sidebar->getQuiescenceDepth();
}

int MainWindow::getControlDepth() const {
	return sidebar->getControlDepth();
}

bool MainWindow::isEngineArrowShown() const {
	return sidebar->isEngineArrowShown();
}

GameLibrary& MainWindow::getGameLibrary() const {
	return *gameLibrary;
}

void MainWindow::setSaveEnabled(bool enabled) {
	gameList->setSaveEnabled(enabled);
}

void MainWindow::setCurrentGame(const QString& path) {
	gameList->setCurrentGame(path);
}

PlayView::GameState MainWindow::getPlayGameState() const {
	return playView->getGameState();
}

Color MainWindow::getPlayUserColor() const {
	return playView->getUserColor();
}

void MainWindow::showPlayGameOver(GameStatus status) {
	playView->showGameOver(status);
}

void MainWindow::setViewMode(ViewMode mode) {
	if (mode == viewMode) {
		modeSwitch->setMode(mode);
		return;
	}
	const bool animate = isVisible() && !focusMode;	//leaving focus mode resizes the window, a snapshot wouldn't fit
	const QPixmap snapshot = animate ? views->grab() : QPixmap();
	setFocusMode(false);
	principleDrawer->setOpen(false);
	moveTree->endNavigation();

	viewMode = mode;
	updateKeyScope();
	if (mode == ViewMode::PLAY) {
		analysisLayout->removeWidget(board);
		analysisLayout->removeWidget(gameList);
		playView->placeBoard(*board);
		playView->placeGameList(*gameList);
		views->setCurrentWidget(playView);
	} else {
		playView->releaseBoard(*board);
		playView->releaseGameList(*gameList);
		analysisLayout->insertWidget(0, board, 1);
		analysisLayout->insertWidget(0, gameList);
		views->setCurrentWidget(analysisView);
	}
	board->show();	//reparenting hides it
	gameList->setSaveShown(mode == ViewMode::ANALYSIS);
	gameList->setSuppressed(false);	//reparenting hides it, and it shows itself again only through its own state
	emit viewModeChanged(mode);	//before the play view is activated: a running game is brought back on the board first
	playView->setActive(mode == ViewMode::PLAY);
	modeSwitch->setMode(mode);
	if (animate) {
		crossFade(snapshot);
	}
}

ViewMode MainWindow::getViewMode() const {
	return viewMode;
}

void MainWindow::setFocusMode(bool focus) {
	if (focus == focusMode || (focus && viewMode != ViewMode::PLAY)) {
		return;
	}
	focusMode = focus;
	toolBar->setVisible(!focus);
	playView->setFocusMode(focus);
	gameList->setSuppressed(focus);
	if (focus) {
		maximizedBeforeFocus = isMaximized();
		showFullScreen();
	} else if (maximizedBeforeFocus) {
		showMaximized();
	} else {
		showNormal();
	}
}

bool MainWindow::isFocusMode() const {
	return focusMode;
}

//the system can end fullscreen on its own (e.g. a window manager shortcut): leave focus mode with it
void MainWindow::changeEvent(QEvent* event) {
	QMainWindow::changeEvent(event);
	if (event->type() == QEvent::WindowStateChange && focusMode && !isFullScreen()) {
		focusMode = false;
		toolBar->show();
		playView->setFocusMode(false);
		gameList->setSuppressed(false);
	}
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
	const QEvent::Type type = event->type();
	if ((watched == analysisView || watched == gameList) && (type == QEvent::Resize || type == QEvent::Show || type == QEvent::Hide)) {
		updateSidebarRoom();
	}
	return QMainWindow::eventFilter(watched, event);
}

void MainWindow::updateSidebarRoom() {
	if (sidebar == nullptr || viewMode != ViewMode::ANALYSIS) {
		return;
	}
	const QMargins margins = analysisLayout->contentsMargins();
	const int height = analysisView->height() - margins.top() - margins.bottom();
	const int width = analysisView->width() - margins.left() - margins.right() - (gameList->isHidden() ? 0 : gameList->width());
	sidebar->setRoom(width - BoardWidget::getWidthForHeight(height));
}

void MainWindow::updateKeyScope() {
	if (tutorial != nullptr && tutorial->isRunning()) {	//no key does anything behind the tutorial
		for (std::size_t index = 0; index < KEY_ACTION_COUNT; ++index) {
			keyBindings->setActionEnabled(static_cast<KeyAction>(index), false);
		}
		return;
	}
	const bool analysis = viewMode == ViewMode::ANALYSIS;
	for (KeyAction action : {KeyAction::TOGGLE_SIDEBAR, KeyAction::PRINCIPLE_DRAWER}) {
		keyBindings->setActionEnabled(action, analysis);
	}
	for (KeyAction action : {KeyAction::MOVE_TREE, KeyAction::TREE_BACK, KeyAction::TREE_FORWARD, KeyAction::SEARCH_WINDOW,
		KeyAction::GAME_LIST}) {
		keyBindings->setActionEnabled(action, true);	//both views
	}
	keyBindings->setActionEnabled(KeyAction::FOCUS_MODE, !analysis);
}

void MainWindow::updateSwitchTip() {
	const QKeyCombination key = keyBindings->getKey(KeyAction::SWITCH_MODE);
	modeSwitch->setToolTip(KeyBindings::isBound(key) ? tr("Analysis or play against the engine (%1)").arg(KeyBindings::getKeyName(key))
		: tr("Analysis or play against the engine"));
}

void MainWindow::crossFade(const QPixmap& from) {
	fade->stop();
	fadeCover->setPixmap(from);
	fadeCover->setGeometry(views->rect());
	fadeCover->show();
	fadeCover->raise();
	fade->setStartValue(1.0);
	fade->setEndValue(0.0);
	fade->start();
}

void MainWindow::startTutorial() {
	if (tutorial->isRunning()) {
		return;
	}
	setFocusMode(false);
	moveTree->endNavigation();
	viewBeforeTutorial = viewMode;
	sidebarBeforeTutorial = sidebar->isShown();
	gameListBeforeTutorial = gameList->isExpanded();
	playView->setDialogsSuppressed(true);	//the setup card would cover what the tutorial points at
	tutorial->start();
	updateKeyScope();
}

QWidget* MainWindow::getTutorialTarget(TutorialTarget target) const {
	switch (target) {
		case TutorialTarget::BOARD: return board;
		case TutorialTarget::TOOLBAR: return toolBar;
		case TutorialTarget::MODE_SWITCH: return modeSwitch;
		case TutorialTarget::ENGINE_SETTINGS: return playView->getEngineSettings();
		case TutorialTarget::NEW_GAME_BUTTON: return playView->getNewGameButton();
		case TutorialTarget::GAME_LIST: return gameList;
		case TutorialTarget::EVAL_SIDEBAR: return sidebar;
		case TutorialTarget::SCORE_CARD: return sidebar->getScoreCard();
		case TutorialTarget::CRITERIA_CARD: return sidebar->getCriteriaCard();
		case TutorialTarget::DISPLAY_SETTINGS: return sidebar->getDisplaySettings();
		case TutorialTarget::ANALYSIS_ENGINE: return sidebar->getEngineSettings();
		case TutorialTarget::INSIGHTS_CARD: return sidebar->getInsightsCard();
		case TutorialTarget::PRINCIPLE_DRAWER: return principleDrawer;
		case TutorialTarget::TUTORIAL_BUTTON: return tutorialButton;
		default: return nullptr;
	}
}

//every lesson brings its view, and the drawer, the sidebar or the game list when it is about them
void MainWindow::enterTutorialLesson(const TutorialLesson& lesson) {
	setViewMode(lesson.view);	//closes the drawer when the view changes
	principleDrawer->setOpen(lesson.target == TutorialTarget::PRINCIPLE_DRAWER);
	const TutorialTarget target = lesson.target;
	const bool sidebarPart = target == TutorialTarget::SCORE_CARD || target == TutorialTarget::CRITERIA_CARD
		|| target == TutorialTarget::DISPLAY_SETTINGS || target == TutorialTarget::ANALYSIS_ENGINE
		|| target == TutorialTarget::INSIGHTS_CARD;
	sidebar->setShown(sidebarBeforeTutorial || target == TutorialTarget::EVAL_SIDEBAR || sidebarPart);
	if (sidebarPart) {
		sidebar->scrollTo(getTutorialTarget(target));
	}
	gameList->setExpanded(gameListBeforeTutorial || target == TutorialTarget::GAME_LIST);
	updateKeyScope();
}

void MainWindow::endTutorial() {
	principleDrawer->setOpen(false);
	sidebar->setShown(sidebarBeforeTutorial);
	gameList->setExpanded(gameListBeforeTutorial);
	setViewMode(viewBeforeTutorial);
	playView->setDialogsSuppressed(false);
	updateKeyScope();
	TutorialOverlay::writeMarker();
}
