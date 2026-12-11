#include "GameLibrary.hpp"

#include <algorithm>
#include <string>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QLocale>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>

#include "PgnWriter.hpp"

namespace {

const char* const FILE_NAME_FORMAT = "yyyy-MM-dd_HH-mm-ss";
const char* const INDEX_FILE = "library.ini";

QString getResultString(GameResult result) {
	switch (result) {
	case GameResult::WHITE_WIN: return "1-0";
	case GameResult::BLACK_WIN: return "0-1";
	case GameResult::DRAW: return "1/2-1/2";
	default: return "*";
	}
}

QString getTagOr(const PgnReader::Game& game, const char* name, const QString& fallback) {
	const QString value = QString::fromStdString(game.getTag(name)).trimmed();
	return value.isEmpty() || value == "?" ? fallback : value;
}

} // !namespace

GameLibrary::GameLibrary(QObject* parent)
	: QObject(parent) {
	QDir().mkpath(getFolder());
	watcher = new QFileSystemWatcher(this);
	watcher->addPath(getFolder());
	refreshDelay = new QTimer(this);
	refreshDelay->setSingleShot(true);
	refreshDelay->setInterval(250);
	connect(watcher, &QFileSystemWatcher::directoryChanged, refreshDelay, qOverload<>(&QTimer::start));
	connect(refreshDelay, &QTimer::timeout, this, &GameLibrary::refresh);
	refresh();
}

//the application name is set in main(), before anything asks for the folder
QString GameLibrary::getFolder() {
	return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/games";
}

const std::vector<GameEntry>& GameLibrary::getEntries() const {
	return entries;
}

void GameLibrary::refresh() {
	const QDir folder(getFolder());
	const QSettings index(folder.filePath(INDEX_FILE), QSettings::IniFormat);
	std::vector<GameEntry> found;
	for (const QFileInfo& info : folder.entryInfoList({"*.pgn"}, QDir::Files)) {
		GameEntry entry;
		entry.path = info.absoluteFilePath();
		entry.fileName = info.fileName();
		entry.saved = QDateTime::fromString(info.completeBaseName().left(QString(FILE_NAME_FORMAT).size()), FILE_NAME_FORMAT);
		if (!entry.saved.isValid()) {
			entry.saved = info.lastModified();
		}
		const QString key = entry.fileName + "/";
		entry.starred = index.value(key + "starred", false).toBool();
		entry.title = index.value(key + "title").toString();
		if (entry.title.isEmpty()) {
			entry.title = getDefaultTitle(entry.saved);
		}
		const PgnReader::Game game = loadGame(entry.path);
		entry.readable = game.ok();
		entry.white = getTagOr(game, "White", tr("?"));
		entry.black = getTagOr(game, "Black", tr("?"));
		entry.result = game.ok() ? getResultString(game.status.result) : QString("*");
		entry.plies = static_cast<int>(game.moves.size());
		found.push_back(entry);
	}
	std::sort(found.begin(), found.end(), [](const GameEntry& a, const GameEntry& b) {
		return a.saved != b.saved ? a.saved > b.saved : a.fileName > b.fileName;
	});
	entries = std::move(found);
	emit changed();
}

void GameLibrary::setStarred(const QString& fileName, bool starred) {
	QSettings index(QDir(getFolder()).filePath(INDEX_FILE), QSettings::IniFormat);
	index.setValue(fileName + "/starred", starred);
	index.sync();
	for (GameEntry& entry : entries) {
		if (entry.fileName == fileName) entry.starred = starred;
	}
	emit changed();
}

void GameLibrary::setTitle(const QString& fileName, const QString& title) {
	QSettings index(QDir(getFolder()).filePath(INDEX_FILE), QSettings::IniFormat);
	const QString trimmed = title.trimmed();
	if (trimmed.isEmpty()) {
		index.remove(fileName + "/title");
	} else {
		index.setValue(fileName + "/title", trimmed);
	}
	index.sync();
	for (GameEntry& entry : entries) {
		if (entry.fileName == fileName) entry.title = trimmed.isEmpty() ? getDefaultTitle(entry.saved) : trimmed;
	}
	emit changed();
}

QString GameLibrary::saveGame(const std::vector<Move>& moves, GameStatus status, const QString& white, const QString& black, QString& error) {
	PgnWriter::Headers headers;
	headers.date = QDateTime::currentDateTime().toString("yyyy.MM.dd").toStdString();
	headers.white = white.toStdString();
	headers.black = black.toStdString();
	const std::string pgn = PgnWriter::buildPgn(moves, status, headers);
	const QString path = writeNewFile(QByteArray::fromStdString(pgn), error);
	if (!path.isEmpty()) {
		refresh();
	}
	return path;
}

QString GameLibrary::importPgn(const QString& pgn, QString& error) {
	const PgnReader::Game game = PgnReader::read(pgn.toStdString());
	if (!game.ok()) {
		error = QString::fromStdString(game.error);
		return {};
	}
	QString content = pgn.trimmed();
	content.replace("\r\n", "\n");
	content += "\n\n";
	const QString path = writeNewFile(content.toUtf8(), error);
	if (!path.isEmpty()) {
		refresh();
	}
	return path;
}

PgnReader::Game GameLibrary::loadGame(const QString& path) const {
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
		PgnReader::Game game;
		game.error = "The file can't be opened.";
		return game;
	}
	return PgnReader::read(file.readAll().toStdString());
}

QString GameLibrary::writeNewFile(const QByteArray& content, QString& error) {
	const QDir folder(getFolder());
	if (!QDir().mkpath(folder.path())) {
		error = tr("The games folder %1 can't be created.").arg(folder.path());
		return {};
	}
	//two games in the same second get a number
	const QString base = QDateTime::currentDateTime().toString(FILE_NAME_FORMAT);
	QString path = folder.filePath(base + ".pgn");
	for (int number = 2; QFileInfo::exists(path); ++number) {
		path = folder.filePath(QString("%1_%2.pgn").arg(base).arg(number));
	}
	QFile file(path);
	if (!file.open(QIODevice::WriteOnly | QIODevice::Text) || file.write(content) != content.size()) {
		error = tr("The game can't be written to %1.").arg(path);
		return {};
	}
	return path;
}

QString GameLibrary::getDefaultTitle(const QDateTime& saved) const {
	return QLocale().toString(saved, "d MMM yyyy, HH:mm");
}
