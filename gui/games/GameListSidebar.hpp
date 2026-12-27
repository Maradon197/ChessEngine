#ifndef GAMELISTSIDEBAR_HPP
#define GAMELISTSIDEBAR_HPP

#include <QString>
#include <QWidget>

class GameLibrary;
class KeyBindings;
class QLabel;
class QPushButton;
class QScrollArea;
class QToolButton;
class QVBoxLayout;
class QVariantAnimation;
struct GameEntry;

//saved games on the left of the board, in both views; a slim rail when collapsed
//every game is a card: its title (the date by default), the players and the result; cards can be starred
//a click on a card asks for the game to be loaded, the window decides what that means for the view
class GameListSidebar : public QWidget {
	Q_OBJECT

public:
	GameListSidebar(GameLibrary& library, KeyBindings& keyBindings, QWidget* parent = nullptr);

	void setExpanded(bool expanded);
	bool isExpanded() const;

	void setSaveShown(bool shown);	//"save this game" only makes sense in the analysis
	void setSaveEnabled(bool enabled);	//off for a board set up from a FEN
	void setCurrentGame(const QString& path);	//the loaded game's card is marked, empty for none
	void setSuppressed(bool suppressed);	//focus mode: not even the rail

signals:
	void gameChosen(const QString& path);
	void saveRequested();

protected:
	void resizeEvent(QResizeEvent* event) override;

private:
	void rebuild();
	void applyProgress();
	void showTab(bool starredOnly);
	void openImportDialog();
	void renameGame(const GameEntry& entry);

	GameLibrary& library;
	QWidget* rail = nullptr;	//shown collapsed: just the button to expand
	QWidget* panel = nullptr;	//shown expanded
	QToolButton* allTab = nullptr;
	QToolButton* starredTab = nullptr;
	QPushButton* saveButton = nullptr;
	QScrollArea* scroll = nullptr;
	QWidget* cardColumn = nullptr;
	QVBoxLayout* cardLayout = nullptr;
	QVariantAnimation* slide = nullptr;
	qreal progress = 1;
	bool expanded = true;
	bool starredOnly = false;
	bool suppressed = false;
	QString currentGame;
};

#endif
