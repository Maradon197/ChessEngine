#include "GameListSidebar.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QVariantAnimation>

#include "GameLibrary.hpp"
#include "GuiTypes.hpp"
#include "KeyBindings.hpp"

namespace {

constexpr int PANEL_WIDTH = 264;
constexpr int RAIL_WIDTH = 30;
constexpr int GAP_TO_BOARD = 12;
constexpr int CARD_HEIGHT = 100;	//roughly 3 cm on a usual desktop screen
constexpr int CARD_SPACING = 8;
constexpr int CARD_PADDING = 12;
constexpr int STAR_SIZE = 18;
constexpr int SLIDE_DURATION = 240;
const char* const EXPANDED_KEY = "layout/gameListExpanded";
const char* const TAB_KEY = "layout/gameListStarredTab";

QColor withAlpha(QColor color, int alpha) {
	color.setAlpha(alpha);
	return color;
}

QColor mix(const QColor& from, const QColor& to, qreal share) {
	const auto channel = [share](float a, float b) { return a + (b - a) * static_cast<float>(share); };
	return QColor::fromRgbF(channel(from.redF(), to.redF()), channel(from.greenF(), to.greenF()),
		channel(from.blueF(), to.blueF()), channel(from.alphaF(), to.alphaF()));
}

QPainterPath makeStar(const QRectF& box) {
	QPainterPath star;
	const QPointF center = box.center();
	const qreal outer = box.width() / 2;
	const qreal inner = outer * 0.45;
	for (int point = 0; point < 10; ++point) {
		const qreal angle = -std::numbers::pi / 2 + point * std::numbers::pi / 5;
		const qreal radius = point % 2 == 0 ? outer : inner;
		const QPointF corner(center.x() + radius * std::cos(angle), center.y() + radius * std::sin(angle));
		if (point == 0) star.moveTo(corner);
		else star.lineTo(corner);
	}
	star.closeSubpath();
	return star;
}

QString describeResult(const GameEntry& entry) {
	if (!entry.readable) {
		return QObject::tr("can't be read");
	}
	const int moves = (entry.plies + 1) / 2;
	const QString length = moves == 1 ? QObject::tr("1 move") : QObject::tr("%1 moves").arg(moves);
	const QString result = entry.result == "1/2-1/2" ? QString::fromUtf8("½–½") : entry.result == "*" ? QObject::tr("unfinished") : entry.result;
	return result + QString::fromUtf8("  ·  ") + length;
}

//one game, painted by hand: title, players, result; the star in the corner
class GameCard : public QWidget {
public:
	GameCard(const GameEntry& entry, bool current, QWidget* parent)
		: QWidget(parent)
		, entry(entry)
		, current(current) {
		setFixedHeight(CARD_HEIGHT);
		setCursor(Qt::PointingHandCursor);
		setMouseTracking(true);
		setAttribute(Qt::WA_Hover);
		setToolTip(QDir::toNativeSeparators(entry.path));
	}

	std::function<void()> onChosen;
	std::function<void(bool)> onStarred;
	std::function<void()> onRename;
	std::function<void()> onResetTitle;

protected:
	void paintEvent(QPaintEvent*) override {
		QPainter painter(this);
		painter.setRenderHint(QPainter::Antialiasing);
		const QPalette& colors = palette();
		const QColor text = colors.color(QPalette::Text);
		const QColor base = colors.color(QPalette::Window);
		const bool hovered = underMouse();

		//the card itself: a little lifted from the window, more under the mouse, an accent edge when loaded
		const QRectF card = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
		painter.setPen(current ? QPen(colors.color(QPalette::Highlight), 1.6) : QPen(withAlpha(text, 28), 1));
		painter.setBrush(mix(base, text, hovered ? 0.09 : 0.045));
		painter.drawRoundedRect(card, 10, 10);

		const QRectF star = getStarRect();
		painter.setPen(QPen(entry.starred ? QColor(0xE0, 0xA8, 0x2E) : withAlpha(text, hovered || starHovered ? 150 : 70), 1.3));
		painter.setBrush(entry.starred ? QColor(0xF2, 0xBE, 0x3E) : Qt::NoBrush);
		painter.drawPath(makeStar(star));

		const int textWidth = width() - 2 * CARD_PADDING - STAR_SIZE - 6;
		QFont titleFont = font();
		titleFont.setBold(true);
		titleFont.setPointSizeF(titleFont.pointSizeF() * 1.08);
		QFont smallFont = font();
		smallFont.setPointSizeF(smallFont.pointSizeF() * 0.92);

		int y = CARD_PADDING;
		const QFontMetrics titleMetrics(titleFont);
		painter.setFont(titleFont);
		painter.setPen(text);
		painter.drawText(QRect(CARD_PADDING, y, textWidth, titleMetrics.height()), Qt::AlignLeft | Qt::AlignVCenter,
			titleMetrics.elidedText(entry.title, Qt::ElideRight, textWidth));
		y += titleMetrics.height() + 6;

		const QFontMetrics smallMetrics(smallFont);
		painter.setFont(smallFont);
		painter.setPen(withAlpha(text, 185));
		const QString players = entry.white + QString::fromUtf8("  –  ") + entry.black;
		painter.drawText(QRect(CARD_PADDING, y, width() - 2 * CARD_PADDING, smallMetrics.height()), Qt::AlignLeft | Qt::AlignVCenter,
			smallMetrics.elidedText(players, Qt::ElideRight, width() - 2 * CARD_PADDING));
		y += smallMetrics.height() + 3;
		painter.setPen(withAlpha(text, 130));
		painter.drawText(QRect(CARD_PADDING, y, width() - 2 * CARD_PADDING, smallMetrics.height()), Qt::AlignLeft | Qt::AlignVCenter,
			describeResult(entry));
	}

	void mouseMoveEvent(QMouseEvent* event) override {
		const bool overStar = getStarRect().adjusted(-4, -4, 4, 4).contains(event->position());
		if (overStar != starHovered) {
			starHovered = overStar;
			update();
		}
		QWidget::mouseMoveEvent(event);
	}

	void leaveEvent(QEvent* event) override {
		starHovered = false;
		update();
		QWidget::leaveEvent(event);
	}

	void enterEvent(QEnterEvent* event) override {
		update();
		QWidget::enterEvent(event);
	}

	void mouseReleaseEvent(QMouseEvent* event) override {
		if (event->button() != Qt::LeftButton || !rect().contains(event->position().toPoint())) {
			return;
		}
		if (getStarRect().adjusted(-4, -4, 4, 4).contains(event->position())) {
			if (onStarred) onStarred(!entry.starred);
		} else if (onChosen) {
			onChosen();
		}
	}

	void contextMenuEvent(QContextMenuEvent* event) override {
		QMenu menu(this);
		menu.addAction(tr("Rename…"), this, [this] { if (onRename) onRename(); });
		menu.addAction(tr("Use the date as title"), this, [this] { if (onResetTitle) onResetTitle(); });
		menu.addAction(entry.starred ? tr("Remove star") : tr("Star"), this, [this] { if (onStarred) onStarred(!entry.starred); });
		menu.addSeparator();
		menu.addAction(tr("Open the games folder"), this, [] {
			QDesktopServices::openUrl(QUrl::fromLocalFile(GameLibrary::getFolder()));
		});
		menu.exec(event->globalPos());
	}

private:
	QRectF getStarRect() const {
		return QRectF(width() - CARD_PADDING - STAR_SIZE, CARD_PADDING, STAR_SIZE, STAR_SIZE);
	}

	GameEntry entry;
	bool current = false;
	bool starHovered = false;
};

QToolButton* makeFlatButton(const QString& text, QWidget* parent) {
	auto* button = new QToolButton(parent);
	button->setText(text);
	button->setAutoRaise(true);
	button->setFocusPolicy(Qt::NoFocus);
	button->setCursor(Qt::PointingHandCursor);
	return button;
}

} // !namespace

GameListSidebar::GameListSidebar(GameLibrary& library, KeyBindings& keyBindings, QWidget* parent)
	: QWidget(parent)
	, library(library) {
	setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);

	//collapsed: a slim rail with one button
	rail = new QWidget(this);
	auto* railLayout = new QVBoxLayout(rail);
	railLayout->setContentsMargins(0, 0, 0, 0);
	auto* expandButton = makeFlatButton(QString::fromUtf8("›"), rail);
	expandButton->setToolTip(tr("Saved games"));
	QFont arrowFont = expandButton->font();
	arrowFont.setPointSizeF(arrowFont.pointSizeF() * 1.6);
	expandButton->setFont(arrowFont);
	railLayout->addWidget(expandButton, 0, Qt::AlignTop | Qt::AlignHCenter);
	railLayout->addStretch(1);
	connect(expandButton, &QToolButton::clicked, this, [this] {
		setExpanded(true);
		QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).setValue(EXPANDED_KEY, true);
	});

	//expanded: header, tabs, the cards
	panel = new QWidget(this);
	auto* layout = new QVBoxLayout(panel);
	layout->setContentsMargins(0, 0, GAP_TO_BOARD, 0);
	layout->setSpacing(8);

	auto* header = new QHBoxLayout;
	header->setSpacing(4);
	auto* title = new QLabel(tr("Games"), panel);
	QFont titleFont = title->font();
	titleFont.setBold(true);
	titleFont.setPointSizeF(titleFont.pointSizeF() * 1.15);
	title->setFont(titleFont);
	auto* collapseButton = makeFlatButton(QString::fromUtf8("‹"), panel);
	collapseButton->setFont(arrowFont);
	collapseButton->setToolTip(tr("Hide the saved games"));
	header->addWidget(title);
	header->addStretch(1);
	header->addWidget(collapseButton);
	layout->addLayout(header);
	connect(collapseButton, &QToolButton::clicked, this, [this] {
		setExpanded(false);
		QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).setValue(EXPANDED_KEY, false);
	});

	auto* tabs = new QHBoxLayout;
	tabs->setSpacing(2);
	allTab = makeFlatButton(tr("All"), panel);
	starredTab = makeFlatButton(QString::fromUtf8("★ ") + tr("Starred"), panel);
	for (QToolButton* tab : {allTab, starredTab}) {
		tab->setCheckable(true);
		tabs->addWidget(tab);
	}
	tabs->addStretch(1);
	layout->addLayout(tabs);
	connect(allTab, &QToolButton::clicked, this, [this] { showTab(false); });
	connect(starredTab, &QToolButton::clicked, this, [this] { showTab(true); });

	auto* actions = new QHBoxLayout;
	actions->setSpacing(6);
	auto* importButton = new QPushButton(tr("Import PGN…"), panel);
	importButton->setFocusPolicy(Qt::NoFocus);
	importButton->setCursor(Qt::PointingHandCursor);
	importButton->setToolTip(tr("Paste a game in PGN notation, it is stored with the others"));
	saveButton = new QPushButton(tr("Save this game"), panel);
	saveButton->setFocusPolicy(Qt::NoFocus);
	saveButton->setCursor(Qt::PointingHandCursor);
	actions->addWidget(importButton);
	actions->addWidget(saveButton);
	setSaveEnabled(true);
	layout->addLayout(actions);
	connect(importButton, &QPushButton::clicked, this, &GameListSidebar::openImportDialog);
	connect(saveButton, &QPushButton::clicked, this, &GameListSidebar::saveRequested);

	scroll = new QScrollArea(panel);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setFocusPolicy(Qt::NoFocus);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setWidgetResizable(true);
	scroll->viewport()->setAutoFillBackground(false);
	cardColumn = new QWidget;
	cardColumn->setAutoFillBackground(false);
	cardLayout = new QVBoxLayout(cardColumn);
	cardLayout->setContentsMargins(0, 0, 4, 0);
	cardLayout->setSpacing(CARD_SPACING);
	scroll->setWidget(cardColumn);
	layout->addWidget(scroll, 1);

	slide = new QVariantAnimation(this);
	connect(slide, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
		progress = value.toReal();
		applyProgress();
	});

	const QSettings settings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION);
	expanded = settings.value(EXPANDED_KEY, true).toBool();
	progress = expanded ? 1 : 0;
	starredOnly = settings.value(TAB_KEY, false).toBool();
	allTab->setChecked(!starredOnly);
	starredTab->setChecked(starredOnly);
	applyProgress();

	keyBindings.bindVisibility(KeyAction::GAME_LIST, *this, [this] { return isExpanded(); }, [this](bool show) {
		setExpanded(show);
		QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).setValue(EXPANDED_KEY, show);
	});
	connect(&library, &GameLibrary::changed, this, &GameListSidebar::rebuild);
	rebuild();
}

void GameListSidebar::setExpanded(bool expand) {
	if (expanded == expand) {
		return;
	}
	expanded = expand;
	const qreal target = expand ? 1 : 0;
	slide->stop();
	slide->setEasingCurve(expand ? QEasingCurve::OutCubic : QEasingCurve::InOutCubic);
	slide->setStartValue(progress);
	slide->setEndValue(target);
	slide->setDuration(std::max(1, static_cast<int>(SLIDE_DURATION * std::abs(target - progress))));
	slide->start();
}

bool GameListSidebar::isExpanded() const {
	return expanded;
}

void GameListSidebar::setSaveShown(bool shown) {
	saveButton->setVisible(shown);
}

void GameListSidebar::setSaveEnabled(bool enabled) {
	saveButton->setEnabled(enabled);
	saveButton->setToolTip(enabled ? tr("Store the moves up to the shown position as a new game")
		: tr("Only games from the usual starting position can be saved"));
}

void GameListSidebar::setCurrentGame(const QString& path) {
	if (currentGame == path) {
		return;
	}
	currentGame = path;
	rebuild();
}

void GameListSidebar::setSuppressed(bool suppress) {
	suppressed = suppress;
	applyProgress();
}

void GameListSidebar::resizeEvent(QResizeEvent* event) {
	QWidget::resizeEvent(event);
	applyProgress();
}

void GameListSidebar::rebuild() {
	while (QLayoutItem* item = cardLayout->takeAt(0)) {
		delete item->widget();
		delete item;
	}
	int shownCount = 0;
	for (const GameEntry& entry : library.getEntries()) {
		if (starredOnly && !entry.starred) {
			continue;
		}
		auto* card = new GameCard(entry, entry.path == currentGame, cardColumn);
		const QString path = entry.path;
		const QString fileName = entry.fileName;
		//all queued: whatever they do rebuilds the cards, the clicked one included, so they run once its click is done
		const auto later = [this](auto function) {
			QMetaObject::invokeMethod(this, function, Qt::QueuedConnection);
		};
		card->onChosen = [this, later, path] { later([this, path] { emit gameChosen(path); }); };
		card->onStarred = [this, later, fileName](bool starred) { later([this, fileName, starred] { library.setStarred(fileName, starred); }); };
		card->onRename = [this, later, entry] { later([this, entry] { renameGame(entry); }); };
		card->onResetTitle = [this, later, fileName] { later([this, fileName] { library.setTitle(fileName, {}); }); };
		cardLayout->addWidget(card);
		++shownCount;
	}
	if (shownCount == 0) {
		auto* empty = new QLabel(starredOnly ? tr("No starred games yet. Click the star on a game to keep it here.")
			: tr("No saved games yet. Finished games in Play are stored here, or import one."), cardColumn);
		empty->setWordWrap(true);
		empty->setEnabled(false);
		cardLayout->addWidget(empty);
	}
	cardLayout->addStretch(1);
}

void GameListSidebar::applyProgress() {
	const int fullWidth = PANEL_WIDTH + GAP_TO_BOARD;
	const int railWidth = RAIL_WIDTH + GAP_TO_BOARD;
	const int visibleWidth = suppressed ? 0 : std::max(railWidth, static_cast<int>(std::lround(fullWidth * progress)));
	setFixedWidth(visibleWidth);
	setVisible(visibleWidth > 0);
	rail->setVisible(progress <= 0.001);
	rail->setGeometry(0, 0, RAIL_WIDTH, height());
	panel->setVisible(progress > 0.001);
	panel->setGeometry(visibleWidth - fullWidth, 0, fullWidth, height());	//anchored right: slides out over the window edge
}

void GameListSidebar::showTab(bool starred) {
	starredOnly = starred;
	allTab->setChecked(!starred);
	starredTab->setChecked(starred);
	QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).setValue(TAB_KEY, starred);
	rebuild();
}

void GameListSidebar::openImportDialog() {
	QDialog dialog(window());
	dialog.setWindowTitle(tr("Import a game"));
	dialog.resize(520, 420);
	auto* layout = new QVBoxLayout(&dialog);
	auto* hint = new QLabel(tr("Paste the game in PGN notation. It is stored in the games folder and opened in the analysis."), &dialog);
	hint->setWordWrap(true);
	layout->addWidget(hint);
	auto* text = new QPlainTextEdit(&dialog);
	text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
	text->setPlaceholderText("[White \"...\"]\n[Black \"...\"]\n\n1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 *");
	const QString clipboard = QApplication::clipboard()->text();
	if (clipboard.contains("1.")) {	//looks like a game already: save the user the pasting
		text->setPlainText(clipboard);
	}
	layout->addWidget(text, 1);
	auto* error = new QLabel(&dialog);
	error->setWordWrap(true);
	error->setStyleSheet("color: #d0453a;");
	error->hide();
	layout->addWidget(error);
	auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dialog);
	QPushButton* importButton = buttons->addButton(tr("Import"), QDialogButtonBox::AcceptRole);
	importButton->setDefault(true);
	layout->addWidget(buttons);
	connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

	QString importedPath;
	connect(importButton, &QPushButton::clicked, &dialog, [&] {
		QString message;
		importedPath = library.importPgn(text->toPlainText(), message);
		if (importedPath.isEmpty()) {
			error->setText(message);
			error->show();
			return;
		}
		dialog.accept();
	});
	connect(text, &QPlainTextEdit::textChanged, error, &QLabel::hide);
	text->setFocus();

	if (dialog.exec() == QDialog::Accepted && !importedPath.isEmpty()) {
		emit gameChosen(importedPath);
	}
}

void GameListSidebar::renameGame(const GameEntry& entry) {
	bool ok = false;
	const QString title = QInputDialog::getText(window(), tr("Rename game"), tr("Title (empty: the date)"), QLineEdit::Normal,
		entry.title, &ok);
	if (ok) {
		library.setTitle(entry.fileName, title);
	}
}
