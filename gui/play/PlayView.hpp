#ifndef PLAYVIEW_HPP
#define PLAYVIEW_HPP

#include <QWidget>

#include "DataTypes.hpp"
#include "GuiTypes.hpp"

class BoardWidget;
class Doorman;
class KeyBindings;
class PlayGameOverlay;
class QHBoxLayout;
class QPushButton;
class QToolButton;
class SearchRecorder;
class SearchSettingsWidget;
class SearchStatusLine;

//the "play the engine" page: the shared board and nothing that evaluates
//a game starts from the setup card (the user picks a side) and ends with the game-over card; between those it is running
//and survives trips to the analysis: the window brings its moves back when the view is shown again
class PlayView : public QWidget {
	Q_OBJECT

public:
	PlayView(Doorman& doorman, KeyBindings& keyBindings, QWidget* parent = nullptr);
	~PlayView() override;

	//the window owns the one board and hands it over when the view changes
	void placeBoard(BoardWidget& board);
	void releaseBoard(BoardWidget& board);
	void placeGameList(QWidget& gameList);	//the saved games sit left of the board in both views
	void releaseGameList(QWidget& gameList);

	void setActive(bool active);	//shown or not: the engine is only asked to move while playing here
	void setFocusMode(bool focus);	//the window goes fullscreen, this view hides its extras

	QWidget* getEngineSettings() const;	//the tutorial points at it
	QWidget* getNewGameButton() const;	//this one too
	EngineSearchLimit getSearchLimit() const;	//how deep or how long the engine thinks about its moves
	int getQuiescenceDepth() const;	//plies of captures behind the horizon, 0 = off

	void setSearchRecorder(SearchRecorder& recorder);	//for the small search status under the settings
	void setSearchStatusShown(bool shown);	//hidden while the search window is open, it shows the same
	void setEngineThinking(bool thinking);	//the engine thinks about its move: "Move now" works

	enum class GameState {NONE, RUNNING, OVER};
	GameState getGameState() const;
	Color getUserColor() const;
	void showGameOver(GameStatus status);	//the running game just ended (it is saved already)
	void setDialogsSuppressed(bool suppressed);	//no cards popping up, e.g. during the tutorial

signals:
	void engineMoveRequested(const Position& position);	//the engine's side is to move and the game isn't over
	void searchSettingsChanged();	//limit or captures: a search that is running starts over with them
	void moveNowRequested();	//the engine should play the best move it has right now
	void focusModeRequested(bool focus);	//the focus button was clicked
	void newGameRequested(Color userColor);	//the board has to go back to the start, the game is running already
	void analysisRequested();	//after a game: look at it in the analysis

protected:
	void changeEvent(QEvent* event) override;

private:
	void checkPosition();	//after every move: ask the engine when it's its turn
	void rememberPosition(const Position& position);
	void updateFocusButton();
	void showDialogIfDue();	//setup when no game runs, the result when the last one is over and wasn't dismissed

	Doorman& doorman;
	KeyBindings& keyBindings;
	BoardWidget* board = nullptr;
	QHBoxLayout* boardRow = nullptr;
	QToolButton* focusButton = nullptr;
	QPushButton* newGameButton = nullptr;
	PlayGameOverlay* overlay = nullptr;
	QWidget* engineSettings = nullptr;
	SearchSettingsWidget* searchSettings = nullptr;
	SearchStatusLine* searchStatus = nullptr;

	bool active = false;
	bool focusMode = false;
	bool dialogsSuppressed = false;
	bool resultSeen = false;	//the game-over card was closed or answered, it doesn't come back on its own
	GameState gameState = GameState::NONE;
	Color userColor = WHITE;
	GameStatus lastStatus{};
	Color seenSide = WHITE;
	Bitboard seenOccupancy = 0;
};

#endif
