#include "SearchStatusLine.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include <QPainter>
#include <QPainterPath>
#include <QTimer>

#include "LegalMoveGenerator.hpp"
#include "SearchRecorder.hpp"
#include "SearchWindow.hpp"

namespace {

const QColor SEARCHING_COLOR(0, 170, 255);
const QColor DONE_COLOR(80, 200, 140);
//every depth's segment is this much wider than the one before: roughly how much longer an iteration takes than the last
//one. Larger values give the last depths even more of the bar, 1 would make all depths equal again
constexpr double SEGMENT_GROWTH = 1.6;
constexpr int MIN_BAR_DEPTH = 6;	//a fresh timed search with nothing to go by
constexpr qreal BAR_HEIGHT = 6;
constexpr qreal SEGMENT_GAP = 1.5;	//between segments wide enough to tell apart
constexpr qreal MIN_GAPPED_WIDTH = 5;	//narrower segments run into each other, the first depths are one sliver anyway
constexpr int START_ALPHA = 60;	//the bar's left end: the text colour, mostly see-through

QColor withAlpha(QColor color, int alpha) {
	color.setAlpha(alpha);
	return color;
}

//the fill colour at a point of the bar, 0 = left end, 1 = right end; the colour comes in fast at first (square root),
//so the middle of the bar is already clearly coloured and the last steps still differ
QColor barColor(qreal at, const QColor& text, const QColor& full) {
	const double t = std::sqrt(std::clamp(at, 0.0, 1.0));
	const auto mix = [t](double from, double to) { return static_cast<int>(std::lround(from + (to - from) * t)); };
	return QColor(mix(text.red(), full.red()), mix(text.green(), full.green()), mix(text.blue(), full.blue()),
		mix(START_ALPHA, 255));
}

} // !namespace

SearchStatusLine::SearchStatusLine(QWidget* parent)
	: QWidget(parent) {
	QFont small = font();
	small.setPointSizeF(small.pointSizeF() * 0.85);
	setFont(small);
	setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
	setToolTip(tr("How deep the engine has looked, in half-moves. Every segment is one depth; the deeper ones are wider "
		"because each depth takes a few times longer than the one before."));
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
	return {180, fontMetrics().height() + 4};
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
		if (snapshot->searchId != searchId && haveSearch) {
			lastReachedDepth = depth;	//the search before ended here
		}
		haveSearch = true;
		searchId = snapshot->searchId;
		finished = snapshot->finished;
		depth = snapshot->depth;
		targetDepth = snapshot->targetDepth;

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
		update();
	}
	recorder->requestSnapshot();	//answered at the engine's next node, if it is searching
}

int SearchStatusLine::getBarDepth() const {
	if (targetDepth > 0) {
		return std::max(targetDepth, depth);
	}
	if (finished) {
		return std::max(depth, 1);	//a finished timed search fills the whole bar
	}
	return std::max({depth + 1, lastReachedDepth, MIN_BAR_DEPTH});
}

void SearchStatusLine::paintEvent(QPaintEvent* event) {
	Q_UNUSED(event);
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	const QColor text = palette().color(QPalette::Text);
	const QFontMetricsF metrics(font());
	const qreal lineHeight = metrics.height();

	//the label: "Depth 12 / 16" while a fixed depth runs, "Depth 12" otherwise, green once done
	QString label = !haveSearch ? tr("Depth –")
		: targetDepth > 0 && !finished ? tr("Depth %1 / %2").arg(depth).arg(targetDepth) : tr("Depth %1").arg(depth);
	const qreal labelWidth = std::max(metrics.horizontalAdvance(tr("Depth 00 / 00")), metrics.horizontalAdvance(label)) + 6;
	const QRectF labelRect(width() - labelWidth, 2, labelWidth, lineHeight);
	painter.setPen(!haveSearch ? withAlpha(text, 140) : finished ? DONE_COLOR : withAlpha(text, 220));
	painter.drawText(labelRect, Qt::AlignRight | Qt::AlignVCenter, label);

	const QRectF track(0, labelRect.center().y() - BAR_HEIGHT / 2, std::max<qreal>(0, labelRect.left() - 8), BAR_HEIGHT);
	painter.setPen(Qt::NoPen);
	if (!haveSearch || rootMoves <= 0 || track.width() <= 0) {
		painter.setBrush(withAlpha(text, 26));
		painter.drawRoundedRect(track, BAR_HEIGHT / 2, BAR_HEIGHT / 2);
		return;
	}

	//segment widths: depth d gets SEGMENT_GROWTH^d, scaled to the track
	const int barDepth = getBarDepth();
	std::vector<double> weights(static_cast<std::size_t>(barDepth));
	double total = 0;
	for (int index = 0; index < barDepth; ++index) {
		weights[static_cast<std::size_t>(index)] = std::pow(SEGMENT_GROWTH, index);
		total += weights[static_cast<std::size_t>(index)];
	}
	const QColor full = finished ? DONE_COLOR : SEARCHING_COLOR;
	const qreal share = std::clamp(static_cast<qreal>(searchedMoves) / rootMoves, 0.0, 1.0);

	//clipped to the rounded track, so the ends stay round and the segments can be plain rectangles
	QPainterPath clip;
	clip.addRoundedRect(track, BAR_HEIGHT / 2, BAR_HEIGHT / 2);
	painter.setClipPath(clip);
	qreal x = track.left();
	for (int index = 0; index < barDepth; ++index) {
		const qreal segmentWidth = track.width() * weights[static_cast<std::size_t>(index)] / total;
		const int segmentDepth = index + 1;
		const qreal filled = finished || segmentDepth < depth ? 1.0 : segmentDepth == depth ? share : 0.0;
		const qreal gap = segmentWidth >= MIN_GAPPED_WIDTH && index + 1 < barDepth ? SEGMENT_GAP : 0;
		painter.setBrush(withAlpha(text, 26));	//the empty segment, the gap after it stays open
		painter.drawRect(QRectF(x, track.top(), segmentWidth - gap, track.height()));
		if (filled > 0) {
			const qreal fillWidth = (segmentWidth - gap) * filled;
			painter.setBrush(barColor((x - track.left() + fillWidth) / track.width(), text, full));
			painter.drawRect(QRectF(x, track.top(), fillWidth, track.height()));
		}
		x += segmentWidth;
	}
}
