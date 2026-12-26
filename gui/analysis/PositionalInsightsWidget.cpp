#include "PositionalInsightsWidget.hpp"

#include <algorithm>
#include <cstdlib>

#include <QCursor>
#include <QEvent>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>

#include "Doorman.hpp"

namespace {

constexpr qreal CARD_RADIUS = 12;
constexpr int CARD_PADDING = 14;
constexpr int HEADER_HEIGHT = 22;
constexpr int TWO_COLUMNS_WIDTH = 500;	//from this inner width on the changes are next to the lists
constexpr int COLUMN_GAP = 32;	//a thin line in its middle
constexpr int LIST_GAP = 10;	//between "for" and "against"
constexpr int TITLE_GAP = 6;	//below a title
constexpr int ROW_PADDING = 4;	//above and below a row, inside its highlight
constexpr int BAR_HEIGHT = 4;
constexpr int BAR_GAP = 4;	//between a row's text and its bar
constexpr int TRIANGLE_SIZE = 9;
constexpr int TEXT_GAP = 7;
constexpr int SWATCH_SIZE = 10;
constexpr int COMPONENT_GAP = 5;
constexpr int SOURCE_GAP = 6;

const QColor BETTER_COLOR(76, 175, 80);
const QColor WORSE_COLOR(229, 97, 97);

const QString MINUS_SIGN = QString::fromUtf8("−");

QColor withAlpha(QColor color, int alpha) {
	color.setAlpha(alpha);
	return color;
}

QString formatSigned(int value) {
	return value > 0 ? QString("+%1").arg(value) : value < 0 ? MINUS_SIGN + QString::number(-value) : QString("0");
}

QString formatValue(int value) {
	return value < 0 ? MINUS_SIGN + QString::number(-value) : QString::number(value);
}

QFont makeHeaderFont(const QFont& base) {
	QFont font = base;
	font.setBold(true);
	font.setCapitalization(QFont::AllUppercase);
	font.setLetterSpacing(QFont::PercentageSpacing, 108);
	font.setPointSizeF(font.pointSizeF() * 0.85);
	return font;
}

QFont makeSmallFont(const QFont& base) {
	QFont font = base;
	font.setPointSizeF(font.pointSizeF() * 0.88);
	return font;
}

QFont makeBoldFont(const QFont& base) {
	QFont font = base;
	font.setBold(true);
	return font;
}

QString getSourceText(const InsightComparison& comparison) {
	const QString label = QString::fromStdString(comparison.label);
	switch (comparison.source) {
		case InsightSource::PLAYED: return PositionalInsightsWidget::tr("Played %1").arg(label);
		case InsightSource::SUGGESTED: return PositionalInsightsWidget::tr("Engine %1").arg(label);
		case InsightSource::DRAWN: return PositionalInsightsWidget::tr("Drawn %1").arg(label);
	}
	return label;
}

QString getSourceToolTip(InsightSource source) {
	switch (source) {
		case InsightSource::PLAYED: return PositionalInsightsWidget::tr("What the last move changed.");
		case InsightSource::SUGGESTED: return PositionalInsightsWidget::tr("What the engine's move would change.");
		case InsightSource::DRAWN: return PositionalInsightsWidget::tr("What the move of your latest arrow would change.");
	}
	return {};
}

int getRowHeight(const QFont& font) {
	return QFontMetrics(font).height() + BAR_GAP + BAR_HEIGHT + 2 * ROW_PADDING;
}

} // !namespace

PositionalInsightsWidget::PositionalInsightsWidget(Doorman& doorman, QWidget* parent)
	: QWidget(parent) {
	QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Preferred);
	policy.setHeightForWidth(true);
	setSizePolicy(policy);
	setMouseTracking(true);
	doorman.attach(*this);
}

void PositionalInsightsWidget::setInsights(const PositionalInsights& newInsights) {
	if (newInsights == insights) {
		return;
	}
	insights = newInsights;
	updateGeometry();
	update();
}

void PositionalInsightsWidget::setPanelColor(const QColor& color) {
	panelColor = color;
	update();
}

bool PositionalInsightsWidget::hasHeightForWidth() const {
	return true;
}

int PositionalInsightsWidget::heightForWidth(int width) const {
	return layoutContent(nullptr, width);
}

QSize PositionalInsightsWidget::sizeHint() const {
	const int width = std::max(this->width(), 240);
	return {width, heightForWidth(width)};
}

void PositionalInsightsWidget::paintEvent(QPaintEvent* event) {
	Q_UNUSED(event);
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	const QPalette& colors = palette();
	painter.setPen(QPen(withAlpha(colors.color(QPalette::Mid), 90), 1));
	painter.setBrush(panelColor.isValid() ? panelColor : colors.color(QPalette::Window));
	painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), CARD_RADIUS, CARD_RADIUS);

	painter.setFont(makeHeaderFont(font()));
	painter.setPen(withAlpha(colors.color(QPalette::Text), 150));
	painter.drawText(QRectF(CARD_PADDING, CARD_PADDING - 2, width() - 2 * CARD_PADDING, HEADER_HEIGHT), Qt::AlignLeft | Qt::AlignTop,
		tr("Positional insights"));

	areas.clear();
	layoutContent(&painter, width());
	QMetaObject::invokeMethod(this, &PositionalInsightsWidget::refreshHover, Qt::QueuedConnection);
}

bool PositionalInsightsWidget::event(QEvent* event) {
	if (event->type() == QEvent::ToolTip) {
		auto* help = static_cast<QHelpEvent*>(event);
		if (const Area* area = findArea(help->pos()); area && !area->toolTip.isEmpty()) {
			QToolTip::showText(help->globalPos(), area->toolTip, this, area->rect);
		} else {
			QToolTip::hideText();
		}
		return true;
	}
	return QWidget::event(event);
}

void PositionalInsightsWidget::mouseMoveEvent(QMouseEvent* event) {
	const Area* area = findArea(event->position().toPoint());
	setCursor(area && area->type != AreaType::COMPONENT ? Qt::PointingHandCursor : Qt::ArrowCursor);
	setHover(area ? area->hover : InsightHover{});
	QWidget::mouseMoveEvent(event);
}

void PositionalInsightsWidget::mousePressEvent(QMouseEvent* event) {
	const Area* area = findArea(event->position().toPoint());
	if (event->button() != Qt::LeftButton || !area || area->type == AreaType::COMPONENT) {
		QWidget::mousePressEvent(event);
		return;
	}
	if (area->type == AreaType::SOURCE) {
		emit sourceChosen(area->source);
		return;
	}
	openRow = area->row == openRow ? OpenRow{} : area->row;
	updateGeometry();
	update();
}

void PositionalInsightsWidget::leaveEvent(QEvent* event) {
	setHover({});
	QWidget::leaveEvent(event);
}

void PositionalInsightsWidget::hideEvent(QHideEvent* event) {
	setHover({});
	QWidget::hideEvent(event);
}

void PositionalInsightsWidget::setHover(const InsightHover& hover) {
	if (hover == currentHover) {
		return;
	}
	currentHover = hover;
	update();
	emit hovered(hover);
}

void PositionalInsightsWidget::refreshHover() {
	const Area* area = underMouse() ? findArea(mapFromGlobal(QCursor::pos())) : nullptr;
	setHover(area ? area->hover : InsightHover{});
}

const PositionalInsightsWidget::Area* PositionalInsightsWidget::findArea(const QPoint& point) const {
	for (const Area& area : areas) {
		if (area.rect.contains(point)) {
			return &area;
		}
	}
	return nullptr;
}

int PositionalInsightsWidget::layoutContent(QPainter* painter, int width) const {
	const int innerWidth = std::max(width - 2 * CARD_PADDING, 60);
	const int left = CARD_PADDING;
	const int top = CARD_PADDING + HEADER_HEIGHT;
	if (innerWidth < TWO_COLUMNS_WIDTH) {
		const int listsBottom = layoutLists(painter, left, top, innerWidth);
		return layoutChanges(painter, left, listsBottom + LIST_GAP, innerWidth) + CARD_PADDING - ROW_PADDING;
	}
	const int columnWidth = (innerWidth - COLUMN_GAP) / 2;
	const int right = left + innerWidth - columnWidth;
	const int bottom = std::max(layoutLists(painter, left, top, columnWidth), layoutChanges(painter, right, top, columnWidth));
	if (painter) {
		const qreal x = right - COLUMN_GAP / 2.0 + 0.5;
		painter->setPen(QPen(withAlpha(palette().color(QPalette::Text), 30), 1));
		painter->drawLine(QPointF(x, top), QPointF(x, bottom - ROW_PADDING));
	}
	return bottom + CARD_PADDING - ROW_PADDING;
}

int PositionalInsightsWidget::layoutLists(QPainter* painter, int left, int top, int width) const {
	const QString side = insights.side == WHITE ? tr("White") : tr("Black");
	int y = layoutTitle(painter, left, top, width, tr("Working for %1").arg(side));
	y = layoutRows(painter, left, y, width, insights.strengths, INSIGHT_LIST_SIZE, false, tr("Nothing right now"));
	y = layoutTitle(painter, left, y + LIST_GAP, width, tr("Working against %1").arg(side));
	return layoutRows(painter, left, y, width, insights.weaknesses, INSIGHT_LIST_SIZE, false, tr("Nothing right now"));
}

int PositionalInsightsWidget::layoutChanges(QPainter* painter, int left, int top, int width) const {
	const bool compared = !insights.comparisons.empty();
	int y = layoutTitle(painter, left, top, width, tr("Biggest changes"));
	y = layoutSources(painter, left, y, width);
	return layoutRows(painter, left, y, width, insights.changes, INSIGHT_CHANGES_SIZE, true,
		compared ? tr("This move changes none of them") : tr("Play a move or draw an arrow"));
}

int PositionalInsightsWidget::layoutTitle(QPainter* painter, int left, int top, int width, const QString& title) const {
	const QFont titleFont = makeBoldFont(font());
	const int height = QFontMetrics(titleFont).height();
	if (painter) {
		painter->setFont(titleFont);
		painter->setPen(palette().color(QPalette::Text));
		painter->drawText(QRect(left, top, width, height), Qt::AlignLeft | Qt::AlignVCenter, title);
	}
	return top + height + TITLE_GAP - ROW_PADDING;
}

//one pill per move the position can be compared with, the shown one filled
int PositionalInsightsWidget::layoutSources(QPainter* painter, int left, int top, int width) const {
	const QFont smallFont = makeSmallFont(font());
	const QFontMetrics metrics(smallFont);
	const int height = metrics.height() + 6;
	if (painter) {
		const QColor text = palette().color(QPalette::Text);
		painter->setFont(smallFont);
		int x = left;
		for (const InsightComparison& comparison : insights.comparisons) {
			const QString label = getSourceText(comparison);
			const int pillWidth = std::min(metrics.horizontalAdvance(label) + 18, left + width - x);
			if (pillWidth < 30) break;
			const QRect pill(x, top + ROW_PADDING, pillWidth, height);
			painter->setPen(QPen(withAlpha(text, comparison.shown ? 0 : 60), 1));
			painter->setBrush(comparison.shown ? QBrush(withAlpha(text, 38)) : QBrush(Qt::NoBrush));
			painter->drawRoundedRect(QRectF(pill).adjusted(0.5, 0.5, -0.5, -0.5), height / 2.0, height / 2.0);
			painter->setPen(withAlpha(text, comparison.shown ? 255 : 170));
			painter->drawText(pill.adjusted(8, 0, -8, 0), Qt::AlignCenter, metrics.elidedText(label, Qt::ElideRight, pillWidth - 14));
			areas.push_back({AreaType::SOURCE, pill, getSourceToolTip(comparison.source), {}, {}, comparison.source});
			x += pillWidth + SOURCE_GAP;
		}
	}
	return top + ROW_PADDING + height + TITLE_GAP - ROW_PADDING;
}

int PositionalInsightsWidget::layoutRows(QPainter* painter, int left, int top, int width, const std::vector<Insight>& rows,
	std::size_t minRows, bool inChanges, const QString& emptyText) const {
	const QColor text = palette().color(QPalette::Text);
	const QFontMetrics metrics(font());
	const int rowHeight = getRowHeight(font());
	const int numbersWidth = 2 * QFontMetrics(makeBoldFont(font())).horizontalAdvance(MINUS_SIGN + "100") + TEXT_GAP;
	int y = top;

	for (const Insight& row : rows) {
		const OpenRow area{row.id, inChanges};
		const bool isOpen = area == openRow;
		const int openHeight = isOpen ? layoutComponents(nullptr, left, 0, width, row, inChanges) : 0;
		const QColor changeColor = row.change > 0 ? BETTER_COLOR : row.change < 0 ? WORSE_COLOR : withAlpha(text, 130);
		if (painter) {
			const QRect rowRect(left - 6, y, width + 12, rowHeight);
			if (isOpen) {
				painter->setPen(Qt::NoPen);
				painter->setBrush(withAlpha(text, 20));
				painter->drawRoundedRect(QRectF(rowRect.adjusted(0, 0, 0, openHeight)), 6, 6);
			}

			//up: the move brings it into one of the two lists, down: it drops out
			const int textTop = y + ROW_PADDING;
			int textLeft = left;
			if (row.enters || row.leaves) {
				const qreal middle = textTop + metrics.height() / 2.0;
				const qreal tip = row.enters ? middle - TRIANGLE_SIZE / 2.0 : middle + TRIANGLE_SIZE / 2.0;
				const qreal base = row.enters ? middle + TRIANGLE_SIZE / 2.0 : middle - TRIANGLE_SIZE / 2.0;
				QPainterPath triangle(QPointF(left, base));
				triangle.lineTo(left + TRIANGLE_SIZE, base);
				triangle.lineTo(left + TRIANGLE_SIZE / 2.0, tip);
				triangle.closeSubpath();
				painter->fillPath(triangle, changeColor);
				textLeft += TRIANGLE_SIZE + TEXT_GAP;
			}
			const int titleWidth = left + width - numbersWidth - TEXT_GAP - textLeft;
			painter->setFont(font());
			painter->setPen(text);
			painter->drawText(QRect(textLeft, textTop, titleWidth, metrics.height()), Qt::AlignLeft | Qt::AlignVCenter,
				metrics.elidedText(QString::fromStdString(row.title), Qt::ElideRight, titleWidth));
			paintNumbers(*painter, QRect(left + width - numbersWidth, textTop, numbersWidth, metrics.height()), row.value, row.change);

			//the bar: grey what stays, colored what the move adds or takes away
			const int other = insights.otherIsEarlier ? row.value - row.change : row.value + row.change;
			const bool sameSign = (row.value >= 0) == (other >= 0);
			const int high = std::max(std::abs(row.value), std::abs(other));
			const int low = sameSign ? std::min(std::abs(row.value), std::abs(other)) : 0;
			const QRectF track(left, textTop + metrics.height() + BAR_GAP, width, BAR_HEIGHT);
			QPainterPath shape;
			shape.addRoundedRect(track, BAR_HEIGHT / 2.0, BAR_HEIGHT / 2.0);
			painter->save();
			painter->setClipPath(shape);
			painter->fillRect(track, withAlpha(text, 26));
			painter->fillRect(QRectF(track.left(), track.top(), track.width() * std::min(high, 100) / 100.0, BAR_HEIGHT), changeColor);
			painter->fillRect(QRectF(track.left(), track.top(), track.width() * std::min(low, 100) / 100.0, BAR_HEIGHT),
				panelColor.isValid() ? QColor(panelColor.rgb()) : palette().color(QPalette::Window));	//nothing shines through
			painter->fillRect(QRectF(track.left(), track.top(), track.width() * std::min(low, 100) / 100.0, BAR_HEIGHT), withAlpha(text, 150));
			painter->restore();

			QString toolTip = QString::fromStdString(row.title);
			if (!row.description.empty()) toolTip += "\n" + QString::fromStdString(row.description);
			if (row.enters) toolTip += "\n\n" + tr("With this move it is among the three strongest on its side.");
			if (row.leaves) toolTip += "\n\n" + tr("With this move it is no longer among the three strongest on its side.");
			areas.push_back({AreaType::ROW, rowRect, toolTip, area});
			if (isOpen) layoutComponents(painter, left, y + rowHeight, width, row, inChanges);
		}
		y += rowHeight + openHeight;
	}

	if (rows.empty() && painter) {
		painter->setFont(makeSmallFont(font()));
		painter->setPen(withAlpha(text, 130));
		painter->drawText(QRect(left, y + ROW_PADDING, width, metrics.height()), Qt::AlignLeft | Qt::AlignVCenter, emptyText);
	}
	if (rows.size() < minRows) {
		y += static_cast<int>(minRows - rows.size()) * rowHeight;
	}
	return y;
}

//what an open principle is made of: each component in the color its evidence has on the board
int PositionalInsightsWidget::layoutComponents(QPainter* painter, int left, int top, int width, const Insight& insight, bool inChanges) const {
	const QColor text = palette().color(QPalette::Text);
	const QFont smallFont = makeSmallFont(font());
	const QFontMetrics metrics(smallFont);
	const int numbersWidth = 2 * QFontMetrics(makeBoldFont(font())).horizontalAdvance(MINUS_SIGN + "100") + TEXT_GAP;
	int y = top + COMPONENT_GAP;
	for (const InsightComponent& component : insight.components) {
		if (painter) {
			const InsightHover hover{component.id, component.color, inChanges};
			const QRect rowRect(left - 6, y, width + 12, metrics.height() + COMPONENT_GAP);	//no gaps: the board doesn't flicker in between
			if (hover == currentHover) {
				QColor tint = QColor::fromRgba(component.color);
				tint.setAlpha(60);
				painter->fillRect(rowRect, tint);
			}
			areas.push_back({AreaType::COMPONENT, rowRect, {}, {}, hover});
			const QRectF swatch(left + 2, y + (rowRect.height() - SWATCH_SIZE) / 2.0, SWATCH_SIZE, SWATCH_SIZE);
			painter->setPen(Qt::NoPen);
			painter->setBrush(QColor::fromRgba(component.color));
			painter->drawRoundedRect(swatch, 2.5, 2.5);
			const int textLeft = left + 2 + SWATCH_SIZE + TEXT_GAP;
			const int textWidth = left + width - numbersWidth - TEXT_GAP - textLeft;
			painter->setFont(smallFont);
			painter->setPen(withAlpha(text, 200));
			painter->drawText(QRect(textLeft, y, textWidth, rowRect.height()), Qt::AlignLeft | Qt::AlignVCenter,
				metrics.elidedText(QString::fromStdString(component.name), Qt::ElideRight, textWidth));
			paintNumbers(*painter, QRect(left + width - numbersWidth, y, numbersWidth, rowRect.height()), component.value, component.change);
		}
		y += metrics.height() + COMPONENT_GAP;
	}
	return y + ROW_PADDING;
}

void PositionalInsightsWidget::paintNumbers(QPainter& painter, const QRect& rect, int value, int change) const {
	const int half = (rect.width() - TEXT_GAP) / 2;
	const QColor text = palette().color(QPalette::Text);
	painter.setFont(makeBoldFont(painter.font()));
	painter.setPen(text);
	painter.drawText(QRect(rect.left(), rect.top(), half, rect.height()), Qt::AlignRight | Qt::AlignVCenter, formatValue(value));
	if (change != 0) {
		painter.setPen(change > 0 ? BETTER_COLOR : WORSE_COLOR);
		painter.drawText(QRect(rect.right() + 1 - half, rect.top(), half, rect.height()), Qt::AlignRight | Qt::AlignVCenter, formatSigned(change));
	}
}
