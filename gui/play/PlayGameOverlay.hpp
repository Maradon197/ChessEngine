#ifndef PLAYGAMEOVERLAY_HPP
#define PLAYGAMEOVERLAY_HPP

#include <QWidget>

#include "DataTypes.hpp"

class QLabel;
class QPushButton;
class QToolButton;
class QVBoxLayout;

//the play view's one dialog, a card over the dimmed board:
//	setup		pick white, black or random, then start
//	game over	who won and why; analyse the game or set up a new one (which turns the card into the setup)
class PlayGameOverlay : public QWidget {
	Q_OBJECT

public:
	enum class Choice {WHITE_SIDE, BLACK_SIDE, RANDOM};

	explicit PlayGameOverlay(QWidget* parent);

	void showSetup(bool cancellable);	//cancellable: a game is running and can go on
	void showGameOver(GameStatus status, Color userColor);

signals:
	void startRequested(Color userColor);	//random is already decided
	void analysisRequested();
	void dismissed();	//closed without a choice

protected:
	void paintEvent(QPaintEvent* event) override;
	void resizeEvent(QResizeEvent* event) override;
	void keyPressEvent(QKeyEvent* event) override;
	bool eventFilter(QObject* watched, QEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;

private:
	void setChoice(Choice choice);
	void start();
	void placeCard();

	QWidget* card = nullptr;
	QLabel* heading = nullptr;
	QLabel* detail = nullptr;
	QToolButton* closeButton = nullptr;
	QWidget* setupPart = nullptr;
	QWidget* overPart = nullptr;
	QToolButton* sideButtons[3] = {};
	QPushButton* primaryButton = nullptr;	//start, or analyse after a game
	QPushButton* newGameButton = nullptr;
	Choice choice = Choice::WHITE_SIDE;
	bool setupMode = true;
	bool cancellable = false;
};

#endif
