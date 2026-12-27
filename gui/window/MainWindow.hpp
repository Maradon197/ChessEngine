#ifndef MAINWINDOW_HPP
#define MAINWINDOW_HPP

#include <vector>

#include <QString>

#include <QMainWindow>

#include "DataTypes.hpp"
#include "GuiTypes.hpp"
#include "PlayView.hpp"

class AnalysisSidebar;
class FlightSchoolDialog;
class GameLibrary;
class GameListSidebar;
class BoardWidget;
class Doorman;
class KeyBindings;
class ModeSwitch;
class MoveTreeOverlay;
class PrincipleDrawer;
class QBoxLayout;
class QLabel;
class QPropertyAnimation;
class QStackedWidget;
class QToolButton;
class SearchRecorder;
class SearchWindow;
class ToolBarWidget;
class TutorialOverlay;
enum class TutorialTarget;
struct TutorialLesson;

//two views over the same board: Analysis (evaluation, principles, move tree) and Play (board only)
//Ctrl+Tab or the switch in the toolbar changes between them; the one BoardWidget moves to the shown view
class MainWindow : public QMainWindow {
	Q_OBJECT

public:
	explicit MainWindow(Doorman& doorman, QWidget* parent = nullptr);

	void setViewMode(ViewMode mode);
	ViewMode getViewMode() const;

	void setFocusMode(bool focus);	//play view only: fullscreen without the toolbar
	bool isFocusMode() const;

	void startTutorial();	//on the first start and from the toolbar button

	void setSearchRecorder(SearchRecorder& recorder);	//what the search window (W) shows
	void setEngineThinking(bool thinking, ViewMode view);	//the engine searches for this view ("Move now" there), false: idle
	EngineSearchLimit getPlaySearchLimit() const;	//how deep or how long the engine thinks in the play view
	EngineSearchLimit getAnalysisSearchLimit() const;	//and in the analysis
	int getPlayQuiescenceDepth() const;	//plies of captures behind the horizon, 0 = off
	int getAnalysisQuiescenceDepth() const;
	bool isEngineArrowShown() const;	//analysis: the engine draws its best move
	int getControlDepth() const;	//analysis: board control tint, plies down the best line, 0 = off

	//saved games and the play view's game
	GameLibrary& getGameLibrary() const;
	void setSaveEnabled(bool enabled);	//"Save this game", off for a board set up from a FEN
	void setCurrentGame(const QString& path);	//marked in the game list, empty for none
	PlayView::GameState getPlayGameState() const;
	Color getPlayUserColor() const;
	void showPlayGameOver(GameStatus status);

signals:
	void viewModeChanged(ViewMode mode);
	void analysisSearchLimitChanged(const EngineSearchLimit& limit);
	void analysisQuiescenceDepthChanged(int depth);
	void playSearchSettingsChanged();	//play view: limit or captures changed
	void moveNowRequested();	//either view: the running search should answer now
	void engineArrowShownChanged(bool shown);
	void controlDepthChanged(int depth);
	void searchLineChosen(NodeId origin, const std::vector<Move>& moves);	//clicked in the search window: play these from origin
	void gameChosen(const QString& path);	//from the game list: load it into the analysis
	void positionSetupRequested(const Position& position);	//from a FEN: analyse this position
	void gameSaveRequested();	//analysis: store the moves up to the shown position
	void newGameRequested(Color userColor);	//play view: back to the start, the user plays this side

protected:
	void changeEvent(QEvent* event) override;
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	void updateKeyScope();	//the analysis keys do nothing while playing and the other way round
	void updateSwitchTip();
	void updateSidebarRoom();	//the analysis sidebar takes the width the board can't use
	void crossFade(const QPixmap& from);
	QWidget* getTutorialTarget(TutorialTarget target) const;
	void enterTutorialLesson(const TutorialLesson& lesson);
	void endTutorial();

	KeyBindings* keyBindings = nullptr;
	ToolBarWidget* toolBar = nullptr;
	ModeSwitch* modeSwitch = nullptr;
	QStackedWidget* views = nullptr;
	QWidget* analysisView = nullptr;
	QBoxLayout* analysisLayout = nullptr;
	PlayView* playView = nullptr;
	BoardWidget* board = nullptr;
	AnalysisSidebar* sidebar = nullptr;
	PrincipleDrawer* principleDrawer = nullptr;
	MoveTreeOverlay* moveTree = nullptr;
	QLabel* fadeCover = nullptr;	//snapshot of the old view, fades out over the new one
	QPropertyAnimation* fade = nullptr;
	QToolButton* fenButton = nullptr;
	QToolButton* flightSchoolButton = nullptr;
	FlightSchoolDialog* flightSchool = nullptr;	//created on first use
	QToolButton* tutorialButton = nullptr;
	TutorialOverlay* tutorial = nullptr;
	SearchWindow* searchWindow = nullptr;
	GameLibrary* gameLibrary = nullptr;
	GameListSidebar* gameList = nullptr;

	ViewMode viewMode = ViewMode::ANALYSIS;
	bool focusMode = false;
	bool maximizedBeforeFocus = false;
	ViewMode viewBeforeTutorial = ViewMode::ANALYSIS;	//the tutorial switches around, afterwards everything goes back
	bool sidebarBeforeTutorial = true;
	bool gameListBeforeTutorial = true;
};

#endif
