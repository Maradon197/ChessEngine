#ifndef GAMELIBRARY_HPP
#define GAMELIBRARY_HPP

#include <vector>

#include <QDateTime>
#include <QObject>
#include <QString>

#include "DataTypes.hpp"
#include "PgnReader.hpp"

class QFileSystemWatcher;
class QTimer;

//one saved game in the folder, as the game list shows it
struct GameEntry {
	QString path;
	QString fileName;	//key for the title and the star
	QString title;		//chosen by the user, by default the date the game was saved
	bool starred = false;
	QDateTime saved;	//from the file name, the file's time otherwise
	QString white;
	QString black;
	QString result;		//"1-0", "0-1", "1/2-1/2", "*"
	int plies = 0;
	bool readable = true;	//false: the file isn't a PGN the core can replay
};

//the games folder: every game is a PGN file there (%APPDATA%/ChessEngineGUI/games on Windows)
//titles and stars live next to them in library.ini, so the PGN files stay plain
class GameLibrary : public QObject {
	Q_OBJECT

public:
	explicit GameLibrary(QObject* parent = nullptr);

	static QString getFolder();

	const std::vector<GameEntry>& getEntries() const;	//newest first
	void refresh();

	void setStarred(const QString& fileName, bool starred);
	void setTitle(const QString& fileName, const QString& title);	//empty: back to the date

	//new files, named after the current time; return the path, empty on failure (error says why)
	QString saveGame(const std::vector<Move>& moves, GameStatus status, const QString& white, const QString& black, QString& error);
	QString importPgn(const QString& pgn, QString& error);	//the text is checked first, then stored as it is

	PgnReader::Game loadGame(const QString& path) const;

signals:
	void changed();

private:
	QString writeNewFile(const QByteArray& content, QString& error);
	QString getDefaultTitle(const QDateTime& saved) const;

	std::vector<GameEntry> entries;
	QFileSystemWatcher* watcher = nullptr;
	QTimer* refreshDelay = nullptr;	//files appear in bursts, one refresh for all of them
};

#endif
