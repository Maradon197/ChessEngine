#include "SearchStatusLine.hpp"

#include <algorithm>
#include <cmath>
#include <memory>

#include <QPainter>
#include <QPainterPath>
#include <QTimer>

#include "LegalMoveGenerator.hpp"
#include "SearchRecorder.hpp"
#include "SearchWindow.hpp"

namespace {

const QColor SEARCHING_COLOR(0, 210, 230);
const QColor DONE_COLOR(80, 200, 140);
const QColor FASTER_COLOR(80, 200, 110);
const QColor SLOWER_COLOR(230, 80, 70);
constexpr double TREND_MARGIN = 0.02;	//changes below 2% count as "about the same"
constexpr int FULL_COLOR_DEPTH = 8;	//from this depth on the bar has the full searching colour

QColor withAlpha(QColor color, int alpha) {
	color.setAlpha(alpha);
	return color;
}

//the bar's colour for an iteration: a faint grey (the text colour, mostly transparent) at depth 1 that turns into the
//saturated searching colour by FULL_COLOR_DEPTH, so the deepening shows as the bar getting brighter
QColor depthColor(int depth, const QColor& text) {
	const double t = std::clamp((depth - 1) / static_cast<double>(FULL_COLOR_DEPTH - 1), 0.0, 1.0);
	const auto mix = [t](double from, double to) { return static_cast<int>(std::lround(from + (to - from) * t)); };
	return QColor(mix(text.red(), SEARCHING_COLOR.red()), mix(text.green(), SEARCHING_COLOR.green()),
		mix(text.blue(), SEARCHING_COLOR.blue()), mix(70, 255));
}

QString formatRate(double rate) {
	if (rate >= 1e6) return QString::number(rate / 1e6, 'f', 2) + "M/s";
	if (rate >= 1e3) return QString::number(rate / 1e3, 'f', 0) + "k/s";
	return QString::number(static_cast<qint64>(rate)) + "/s";
}

} // !namespace

SearchStatusLine::SearchStatusLine(QWidget* parent, bool onlyDepth)
	: QWidget(parent)
	, depthOnly(onlyDepth) {
	QFont small = font();
	small.setPointSizeF(small.pointSizeF() * 0.85);
	setFont(small);
	setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
	timer = new QTimer(this);
	timer->setInterval(SearchWindow::UPDATE_INTERVAL_MS);
	connect(timer, &QTimer::timeout, this, &SearchStatusLine::poll);
}

void SearchStatusLine::setRecorder(SearchRecorder& newRecorder) {
	recorder = &newRecorder;
	if (isVisible()) {
		poll();
	}
}

QSize SearchStatusLine::sizeHint() const {
	return {180, depthOnly ? fontMetrics().height() + 4 : fontMetrics().height() * 2 + 10};
}

void SearchStatusLine::showEvent(QShowEvent* event) {
	QWidget::showEvent(event);
	poll();
	timer->start();
}

void SearchStatusLine::hideEvent(QHideEvent* event) {
	QWidget::hideEvent(event);
	timer->stop();	//nobody asks for snapshots anymore
}

void SearchStatusLine::poll() {
	if (recorder == nullptr) {
		return;
	}
	if (const std::shared_ptr<const SearchSnapshot> snapshot = recorder->takeSnapshot(generation)) {
		generation = snapshot->generation;
		haveSearch = true;
		finished = snapshot->finished;
		seconds = snapshot->seconds;
		depth = snapshot->depth;
		targetDepth = snapshot->targetDepth;
		timeLimitMs = snapshot->timeLimitMs;

		searchedMoves = 0;
		for (const SearchTreeNode& node : snapshot->nodes) {
			searchedMoves += node.parent == 0 && node.finished;
		}
		if (!snapshot->rootMoves.empty()) {
			rootMoves = static_cast<int>(snapshot->rootMoves.size());
		} else {
			if (rootCountSearch != snapshot->searchId) {
				BoardState board = snapshot->root;
				const Position position = board.getPosition();	//copy: the generator makes and unmakes moves on board
				legalRootMoves = static_cast<int>(LegalMoveGenerator{}.generateLegalMovesInPosition(position, board).count);
				rootCountSearch = snapshot->searchId;
			}
			rootMoves = legalRootMoves;
		}

		//speed since the last update, compared to the one before
		const bool sameSearch = snapshot->searchId == searchId;
		const double interval = snapshot->seconds - lastSeconds;
		if (finished) {
			rate = seconds > 0.001 ? snapshot->totalNodes / seconds : 0;
			trend = 0;
		} else if (sameSearch && interval > 0.05) {
			const double current = (snapshot->totalNodes - lastNodes) / interval;
			trend = rate <= 0 ? 0 : current > rate * (1 + TREND_MARGIN) ? 1 : current < rate * (1 - TREND_MARGIN) ? -1 : 0;
			rate = current;
		} else if (!sameSearch) {
			rate = seconds > 0.001 ? snapshot->totalNodes / seconds : 0;
			trend = 0;
		}
		searchId = snapshot->searchId;
		lastNodes = snapshot->totalNodes;
		lastSeconds = snapshot->seconds;
		update();
	}
	recorder->requestSnapshot();	//answered at the engine's next node, if it is searching
}

void SearchStatusLine::paintEvent(QPaintEvent* event) {
	Q_UNUSED(event);
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	const QColor text = palette().color(QPalette::Text);
	const QFontMetricsF metrics(font());
	const qreal lineHeight = metrics.height();
	const QColor accent = !haveSearch ? withAlpha(text, 110) : finished ? DONE_COLOR : SEARCHING_COLOR;

	//line 1: the running iteration as a progress bar over the finished one before it, the depth beside it
	const QString depthText = !haveSearch ? QString::fromUtf8("–")
		: targetDepth > 0 && !finished ? QString("d%1/%2").arg(depth).arg(targetDepth) : QString("d%1").arg(depth);
	const qreal depthWidth = metrics.horizontalAdvance(QStringLiteral("d00/00")) + 4;
	const QRectF depthRect(width() - depthWidth, 2, depthWidth, lineHeight);
	painter.setPen(haveSearch ? depthColor(std::max(depth, 3), text) : withAlpha(text, 170));	//the label stays readable at depth 1
	painter.drawText(depthRect, Qt::AlignRight | Qt::AlignVCenter, depthText);
	const QRectF track(0, depthRect.center().y() - 2.5, width() - depthWidth - 6, 5);
	painter.setPen(Qt::NoPen);
	painter.setBrush(withAlpha(text, 30));
	painter.drawRoundedRect(track, 2.5, 2.5);
	if (haveSearch && rootMoves > 0) {
		if (depth > 1) {	//the iteration before is done: full, in its own (dimmer) colour
			painter.setBrush(depthColor(depth - 1, text));
			painter.drawRoundedRect(track, 2.5, 2.5);
		}
		const qreal share = std::clamp(static_cast<qreal>(searchedMoves) / rootMoves, 0.0, 1.0);
		if (share > 0) {
			painter.setBrush(depthColor(depth, text));
			painter.drawRoundedRect(QRectF(track.left(), track.top(), std::max(track.width() * share, track.height()), track.height()), 2.5, 2.5);
		}
	}

	if (depthOnly) {
		return;
	}

	//line 2: status · time · speed with its triangle
	const qreal y = depthRect.bottom() + 4;
	qreal x = 0;
	painter.setBrush(accent);
	painter.drawEllipse(QPointF(x + 3.5, y + lineHeight / 2), 3.5, 3.5);
	x += 11;
	QString status = !haveSearch ? tr("Engine idle") : finished ? tr("Done") : tr("Thinking");
	if (haveSearch) {	//root moves of this iteration, the time (timed: against its budget), the speed
		status += QString::fromUtf8(" · %1/%2").arg(searchedMoves).arg(rootMoves);
		status += timeLimitMs > 0
			? QString::fromUtf8(" · %1/%2 s").arg(seconds, 0, 'f', 1).arg(timeLimitMs / 1000.0, 0, 'g', 3)
			: QString::fromUtf8(" · %1 s").arg(seconds, 0, 'f', 1);
		status += QString::fromUtf8(" · %1").arg(formatRate(rate));
	}
	painter.setPen(withAlpha(text, 190));
	painter.drawText(QRectF(x, y, width() - x, lineHeight), Qt::AlignLeft | Qt::AlignVCenter, status);
	if (haveSearch && trend != 0) {
		const qreal size = lineHeight * 0.32;
		const QPointF center(x + metrics.horizontalAdvance(status) + size + 4, y + lineHeight / 2);
		QPainterPath triangle;
		if (trend > 0) {
			triangle.moveTo(center.x(), center.y() - size);
			triangle.lineTo(center.x() + size, center.y() + size * 0.7);
			triangle.lineTo(center.x() - size, center.y() + size * 0.7);
		} else {
			triangle.moveTo(center.x(), center.y() + size);
			triangle.lineTo(center.x() + size, center.y() - size * 0.7);
			triangle.lineTo(center.x() - size, center.y() - size * 0.7);
		}
		triangle.closeSubpath();
		painter.setPen(Qt::NoPen);
		painter.setBrush(trend > 0 ? FASTER_COLOR : SLOWER_COLOR);
		painter.drawPath(triangle);
	}
}
