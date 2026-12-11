#include "EvalScoreWidget.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include <QPainter>
#include <QVariantAnimation>

#include "Doorman.hpp"

namespace {

constexpr qreal PADDING = 12;
constexpr qreal HEADER_HEIGHT = 22;
constexpr qreal BACKDROP_HEIGHT = 62;
constexpr qreal CARD_RADIUS = 12;
constexpr qreal BACKDROP_RADIUS = 8;
constexpr int SCORE_EASE_DURATION = 260;
//same curve lichess uses for its eval bar: centipawns to white's winning share; capped so full colour means mate
constexpr double WIN_CHANCE_SLOPE = 0.00368208;
constexpr double MIN_SHARE = 0.04;
//the words under the number, by the score's size in centipawns
constexpr int EQUAL_LIMIT = 30;
constexpr int SLIGHT_LIMIT = 100;
constexpr int BETTER_LIMIT = 300;
const QString MINUS_SIGN = QString::fromUtf8("−");

//screen grey isn't perceived linearly: the share goes through CIE L* lightness (perceptually even, 0 black, 100 white),
//MID_LIGHTNESS is an even score's grey
constexpr double MID_LIGHTNESS = 50;

int toPerceivedGrey(double share) {
	const double signedShare = std::clamp(2.0 * share - 1.0, -1.0, 1.0);
	const double lightness = signedShare < 0 ? MID_LIGHTNESS * (1 + signedShare) : MID_LIGHTNESS + (100 - MID_LIGHTNESS) * signedShare;
	const double luminance = lightness > 8 ? std::pow((lightness + 16) / 116, 3) : lightness / 903.3;
	const double encoded = luminance <= 0.0031308 ? 12.92 * luminance : 1.055 * std::pow(luminance, 1 / 2.4) - 0.055;
	return static_cast<int>(std::lround(std::clamp(encoded, 0.0, 1.0) * 255));
}

} // !namespace

EvalScoreWidget::EvalScoreWidget(Doorman& doorman, QWidget* parent)
	: QWidget(parent) {
	setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
	scoreText = QString::fromUtf8("–");
	scoreEase = new QVariantAnimation(this);
	scoreEase->setDuration(SCORE_EASE_DURATION);
	scoreEase->setEasingCurve(QEasingCurve::OutCubic);
	connect(scoreEase, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
		scoreShare = value.toReal();
		update();
	});
	setToolTip(tr("The engine's overall score in pawns, from white's view: plus is good for white, minus for black. "
		"The brighter the backdrop, the better for white; the darker, the better for black."));
	doorman.attach(*this);
}

void EvalScoreWidget::setOverallCentipawns(int centipawns) {
	const QString magnitude = QString::number(std::abs(centipawns) / 100.0, 'f', 2);
	const QString sign = centipawns > 0 ? "+" : centipawns < 0 ? MINUS_SIGN : "";
	const int size = std::abs(centipawns);
	const QString side = centipawns > 0 ? tr("White") : tr("Black");
	const QString words = size < EQUAL_LIMIT ? tr("About equal")
		: size < SLIGHT_LIMIT ? tr("%1 is slightly better").arg(side)
		: size < BETTER_LIMIT ? tr("%1 is better").arg(side)
		: tr("%1 is winning").arg(side);
	const double share = 1.0 / (1.0 + std::exp(-WIN_CHANCE_SLOPE * centipawns));
	setScore(sign + magnitude, words, std::clamp(share, MIN_SHARE, 1 - MIN_SHARE));
}

void EvalScoreWidget::setOverallMate(int movesToMate) {
	const QString text = movesToMate == 0 ? QStringLiteral("#")
		: "#" + (movesToMate < 0 ? MINUS_SIGN : QString()) + QString::number(std::abs(movesToMate));
	const QString words = movesToMate == 0 ? tr("Checkmate")
		: tr("%1 mates in %n", nullptr, std::abs(movesToMate)).arg(movesToMate > 0 ? tr("White") : tr("Black"));
	setScore(text, words, movesToMate == 0 ? 0.5 : movesToMate > 0 ? 1.0 : 0.0);
}

void EvalScoreWidget::clearOverall() {
	scoreEase->stop();
	hasScore = false;
	scoreShare = 0.5;
	scoreText = QString::fromUtf8("–");
	scoreWords.clear();
	update();
}

void EvalScoreWidget::setScore(const QString& text, const QString& words, qreal share) {
	scoreEase->stop();
	scoreEase->setStartValue(hasScore ? scoreShare : 0.5);
	scoreEase->setEndValue(share);
	scoreEase->start();
	hasScore = true;
	scoreText = text;
	scoreWords = words;
	update();
}

void EvalScoreWidget::setPanelColor(const QColor& color) {
	panelColor = color;
	update();
}

QSize EvalScoreWidget::sizeHint() const {
	return {280, static_cast<int>(PADDING * 2 + HEADER_HEIGHT + BACKDROP_HEIGHT)};
}

QSize EvalScoreWidget::minimumSizeHint() const {
	return {140, sizeHint().height()};
}

void EvalScoreWidget::paintEvent(QPaintEvent* event) {
	Q_UNUSED(event);
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	const QPalette& colors = palette();

	QColor border = colors.color(QPalette::Mid);
	border.setAlpha(90);
	painter.setPen(QPen(border, 1));
	painter.setBrush(panelColor.isValid() ? panelColor : colors.color(QPalette::Window));
	painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), CARD_RADIUS, CARD_RADIUS);

	QFont headerFont = font();
	headerFont.setBold(true);
	headerFont.setCapitalization(QFont::AllUppercase);
	headerFont.setLetterSpacing(QFont::PercentageSpacing, 108);
	headerFont.setPointSizeF(headerFont.pointSizeF() * 0.85);
	painter.setFont(headerFont);
	QColor headerColor = colors.color(QPalette::Text);
	headerColor.setAlpha(150);
	painter.setPen(headerColor);
	painter.drawText(QRectF(PADDING, PADDING - 2, width() - 2 * PADDING, HEADER_HEIGHT), Qt::AlignLeft | Qt::AlignTop, tr("Evaluation"));

	//the backdrop: its grey is the score, a thin outline keeps it apart from the card at both ends of the scale
	const QRectF backdrop(PADDING, PADDING + HEADER_HEIGHT, width() - 2 * PADDING, BACKDROP_HEIGHT);
	const int grey = toPerceivedGrey(scoreShare);
	painter.setPen(QPen(border, 1));
	painter.setBrush(hasScore ? QColor(grey, grey, grey) : colors.color(QPalette::Base));
	painter.drawRoundedRect(backdrop, BACKDROP_RADIUS, BACKDROP_RADIUS);

	const QColor ink = !hasScore ? colors.color(QPalette::Text) : grey > 140 ? QColor(25, 25, 28) : QColor(238, 238, 240);
	QFont scoreFont = font();
	scoreFont.setBold(true);
	scoreFont.setPointSizeF(scoreFont.pointSizeF() * 1.9);
	QFont wordsFont = font();
	wordsFont.setPointSizeF(wordsFont.pointSizeF() * 0.88);
	const qreal scoreHeight = QFontMetricsF(scoreFont).height();
	const qreal wordsHeight = scoreWords.isEmpty() ? 0 : QFontMetricsF(wordsFont).height();
	const qreal top = backdrop.center().y() - (scoreHeight + wordsHeight) / 2;

	painter.setPen(ink);
	painter.setFont(scoreFont);
	painter.drawText(QRectF(backdrop.left(), top, backdrop.width(), scoreHeight), Qt::AlignCenter, scoreText);
	if (!scoreWords.isEmpty()) {
		QColor soft = ink;
		soft.setAlpha(190);
		painter.setPen(soft);
		painter.setFont(wordsFont);
		painter.drawText(QRectF(backdrop.left(), top + scoreHeight - 2, backdrop.width(), wordsHeight), Qt::AlignCenter, scoreWords);
	}
}
