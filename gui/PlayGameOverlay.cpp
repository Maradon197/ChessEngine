#include "PlayGameOverlay.hpp"

#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSettings>
#include <QToolButton>
#include <QVBoxLayout>

#include "GuiTypes.hpp"
#include "RheaVersion.hpp"

namespace {

constexpr int CARD_WIDTH = 380;
constexpr int SIDE_ICON_SIZE = 40;
const char* const CHOICE_KEY = "play/sideChoice";

QColor withAlpha(QColor color, int alpha) {
	color.setAlpha(alpha);
	return color;
}

//a round token in the side's color, half and half for random
QIcon makeSideIcon(PlayGameOverlay::Choice choice, const QColor& outline) {
	constexpr qreal ratio = 2;
	QPixmap pixmap(static_cast<int>(SIDE_ICON_SIZE * ratio), static_cast<int>(SIDE_ICON_SIZE * ratio));
	pixmap.setDevicePixelRatio(ratio);
	pixmap.fill(Qt::transparent);
	QPainter painter(&pixmap);
	painter.setRenderHint(QPainter::Antialiasing);
	const QRectF circle(4, 4, SIDE_ICON_SIZE - 8, SIDE_ICON_SIZE - 8);
	const QColor light(0xF4, 0xF1, 0xEA);
	const QColor dark(0x2B, 0x2A, 0x28);
	painter.setPen(Qt::NoPen);
	if (choice == PlayGameOverlay::Choice::RANDOM) {
		painter.setBrush(light);
		painter.drawPie(circle, 90 * 16, 180 * 16);
		painter.setBrush(dark);
		painter.drawPie(circle, -90 * 16, 180 * 16);
	} else {
		painter.setBrush(choice == PlayGameOverlay::Choice::WHITE_SIDE ? light : dark);
		painter.drawEllipse(circle);
	}
	painter.setBrush(Qt::NoBrush);
	painter.setPen(QPen(outline, 1.4));
	painter.drawEllipse(circle);
	return QIcon(pixmap);
}

QString describeEnd(GameStatus status) {
	switch (status.reason) {
	case GameEndingReason::CHECKMATE: return QObject::tr("by checkmate");
	case GameEndingReason::STALEMATE: return QObject::tr("by stalemate");
	case GameEndingReason::REPETITION: return QObject::tr("by threefold repetition");
	case GameEndingReason::FIFTY_MOVE_RULE: return QObject::tr("by the fifty move rule");
	case GameEndingReason::INSUFFICIENT_MATERIAL: return QObject::tr("by insufficient material");
	case GameEndingReason::RESIGNATION: return QObject::tr("by resignation");
	case GameEndingReason::TIME: return QObject::tr("on time");
	case GameEndingReason::AGREEANCE: return QObject::tr("by agreement");
	default: return {};
	}
}

} // !namespace

PlayGameOverlay::PlayGameOverlay(QWidget* parent)
	: QWidget(parent) {
	setFocusPolicy(Qt::StrongFocus);
	hide();

	card = new QWidget(this);
	card->setFixedWidth(CARD_WIDTH);
	auto* layout = new QVBoxLayout(card);
	layout->setContentsMargins(26, 22, 26, 24);
	layout->setSpacing(10);

	auto* top = new QHBoxLayout;
	heading = new QLabel(card);
	QFont headingFont = heading->font();
	headingFont.setBold(true);
	headingFont.setPointSizeF(headingFont.pointSizeF() * 1.6);
	heading->setFont(headingFont);
	closeButton = new QToolButton(card);
	closeButton->setText(QString::fromUtf8("✕"));
	closeButton->setAutoRaise(true);
	closeButton->setFocusPolicy(Qt::NoFocus);
	closeButton->setCursor(Qt::PointingHandCursor);
	top->addWidget(heading, 1);
	top->addWidget(closeButton, 0, Qt::AlignTop);
	layout->addLayout(top);
	connect(closeButton, &QToolButton::clicked, this, [this] {
		hide();
		emit dismissed();
	});

	detail = new QLabel(card);
	detail->setWordWrap(true);
	layout->addWidget(detail);

	//setup: three tokens to pick the side
	setupPart = new QWidget(card);
	auto* sides = new QHBoxLayout(setupPart);
	sides->setContentsMargins(0, 6, 0, 6);
	sides->setSpacing(8);
	const QString names[] = {tr("White"), tr("Random"), tr("Black")};
	const Choice order[] = {Choice::WHITE_SIDE, Choice::RANDOM, Choice::BLACK_SIDE};
	for (int index = 0; index < 3; ++index) {
		auto* button = new QToolButton(setupPart);
		button->setText(names[index]);
		button->setCheckable(true);
		button->setAutoRaise(true);
		button->setFocusPolicy(Qt::NoFocus);
		button->setCursor(Qt::PointingHandCursor);
		button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
		button->setIconSize(QSize(SIDE_ICON_SIZE, SIDE_ICON_SIZE));
		button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
		button->setMinimumHeight(SIDE_ICON_SIZE + 34);
		const Choice side = order[index];
		sideButtons[static_cast<int>(side)] = button;
		sides->addWidget(button);
		connect(button, &QToolButton::clicked, this, [this, side] { setChoice(side); });
	}
	layout->addWidget(setupPart);

	//buttons: start / analyse, and a new game after the end
	auto* buttons = new QHBoxLayout;
	buttons->setSpacing(8);
	newGameButton = new QPushButton(tr("New game"), card);
	primaryButton = new QPushButton(card);
	primaryButton->setDefault(true);
	for (QPushButton* button : {newGameButton, primaryButton}) {
		button->setCursor(Qt::PointingHandCursor);
		button->setFocusPolicy(Qt::NoFocus);
		button->setMinimumHeight(34);
	}
	QFont primaryFont = primaryButton->font();
	primaryFont.setBold(true);
	primaryButton->setFont(primaryFont);
	buttons->addStretch(1);
	buttons->addWidget(newGameButton);
	buttons->addWidget(primaryButton);
	layout->addSpacing(4);
	layout->addLayout(buttons);
	overPart = newGameButton;	//the only thing that is just there after a game

	connect(newGameButton, &QPushButton::clicked, this, [this] { showSetup(false); });
	connect(primaryButton, &QPushButton::clicked, this, [this] {
		if (setupMode) {
			start();
		} else {
			hide();
			emit analysisRequested();
		}
	});

	const int saved = QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).value(CHOICE_KEY, 0).toInt();
	setChoice(saved >= 0 && saved <= 2 ? static_cast<Choice>(saved) : Choice::WHITE_SIDE);
	parent->installEventFilter(this);	//follows the view's size
}

void PlayGameOverlay::showSetup(bool canCancel) {
	setupMode = true;
	cancellable = canCancel;
	heading->setText(tr("New game"));
	detail->setText(canCancel ? tr("Which side do you want to play? The running game is not saved when you start a new one.")
		: tr("Which side do you want to play?"));
	setupPart->show();
	overPart->hide();
	closeButton->setVisible(canCancel);
	primaryButton->setText(tr("Start"));
	const QColor outline = withAlpha(palette().color(QPalette::Text), 120);
	const Choice order[] = {Choice::WHITE_SIDE, Choice::BLACK_SIDE, Choice::RANDOM};
	for (Choice side : order) {
		sideButtons[static_cast<int>(side)]->setIcon(makeSideIcon(side, outline));
	}
	placeCard();
	show();
	raise();
	setFocus();
}

void PlayGameOverlay::showGameOver(GameStatus status, Color userColor) {
	setupMode = false;
	cancellable = true;
	const bool draw = status.result == GameResult::DRAW;
	const bool userWon = (status.result == GameResult::WHITE_WIN && userColor == WHITE)
		|| (status.result == GameResult::BLACK_WIN && userColor == BLACK);
	heading->setText(draw ? tr("Draw") : userWon ? tr("You won") : tr("%1 won").arg(rhea::NAME));
	const QString how = describeEnd(status);
	detail->setText((how.isEmpty() ? QString() : how.left(1).toUpper() + how.mid(1) + ". ")
		+ tr("The game is saved with your other games."));
	setupPart->hide();
	overPart->show();
	closeButton->show();
	primaryButton->setText(tr("Analyse this game"));
	placeCard();
	show();
	raise();
	setFocus();
}

void PlayGameOverlay::paintEvent(QPaintEvent*) {
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	painter.fillRect(rect(), QColor(0, 0, 0, 95));	//dims the board behind the card
	const QPalette& colors = palette();
	const QRectF box = QRectF(card->geometry()).adjusted(0.5, 0.5, -0.5, -0.5);
	for (int shadow = 1; shadow <= 6; ++shadow) {
		painter.setPen(Qt::NoPen);
		painter.setBrush(QColor(0, 0, 0, 10));
		painter.drawRoundedRect(box.adjusted(-shadow, -shadow + 3, shadow, shadow + 3), 16 + shadow, 16 + shadow);
	}
	painter.setBrush(colors.color(QPalette::Window));
	painter.setPen(QPen(withAlpha(colors.color(QPalette::Text), 30), 1));
	painter.drawRoundedRect(box, 16, 16);
}

void PlayGameOverlay::resizeEvent(QResizeEvent* event) {
	QWidget::resizeEvent(event);
	placeCard();
}

void PlayGameOverlay::keyPressEvent(QKeyEvent* event) {
	if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
		primaryButton->click();
		return;
	}
	if (event->key() == Qt::Key_Escape && cancellable) {
		closeButton->click();
		return;
	}
	QWidget::keyPressEvent(event);
}

bool PlayGameOverlay::eventFilter(QObject* watched, QEvent* event) {
	if (watched == parentWidget() && event->type() == QEvent::Resize) {
		setGeometry(parentWidget()->rect());
	}
	return QWidget::eventFilter(watched, event);
}

//clicks around the card don't reach the board, they only close what can be closed
void PlayGameOverlay::mousePressEvent(QMouseEvent* event) {
	event->accept();
}

void PlayGameOverlay::setChoice(Choice newChoice) {
	choice = newChoice;
	for (int index = 0; index < 3; ++index) {
		sideButtons[index]->setChecked(index == static_cast<int>(choice));
	}
	QSettings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION).setValue(CHOICE_KEY, static_cast<int>(choice));
}

void PlayGameOverlay::start() {
	Color color = WHITE;
	switch (choice) {
	case Choice::WHITE_SIDE: color = WHITE; break;
	case Choice::BLACK_SIDE: color = BLACK; break;
	case Choice::RANDOM: color = QRandomGenerator::global()->bounded(2) == 0 ? WHITE : BLACK; break;
	}
	hide();
	emit startRequested(color);
}

void PlayGameOverlay::placeCard() {
	setGeometry(parentWidget()->rect());
	card->adjustSize();
	card->move((width() - card->width()) / 2, (height() - card->height()) / 2);
	update();
}
