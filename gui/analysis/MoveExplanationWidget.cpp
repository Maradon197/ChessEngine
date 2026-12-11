#include "MoveExplanationWidget.hpp"

#include <algorithm>
#include <cmath>

#include <QEvent>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>

#include "Doorman.hpp"

namespace {

constexpr qreal CARD_RADIUS = 12;
constexpr int CARD_PADDING = 12;
constexpr int HEADER_HEIGHT = 22;
constexpr int SECTION_GAP = 14;	//between two explained moves
constexpr int GROUP_GAP = 10;	//between the reasons and the objections, a thin line in its middle
constexpr int ROW_GAP = 4;
constexpr int BAR_WIDTH = 40;	//strength bar in front of each principle
constexpr int BAR_HEIGHT = 6;
constexpr int BAR_TO_TEXT = 9;
constexpr float FULL_STRENGTH = 4.0f;	//a reason this strong fills its bar
constexpr float BOLD_STRENGTH = 2.5f;	//from here on the name is bold

const QColor FOR_COLOR(76, 175, 80);
const QColor AGAINST_COLOR(229, 97, 97);
const QColor MATERIAL_COLOR(214, 168, 62);

QColor withAlpha(QColor color, int alpha) {
	color.setAlpha(alpha);
	return color;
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

QFont makeMoveFont(const QFont& base) {
	QFont font = base;
	font.setBold(true);
	font.setPointSizeF(font.pointSizeF() * 1.15);
	return font;
}

QString getHintText(const MoveExplanation& explanation) {
	if (explanation.allPrinciplesEnabled) {
		/*return MoveExplanationWidget::tr("You found a (for now not so) rare one: none of Rhea's principles has anything to say about this move. "
			"Please send the PGN and the move number, or a screenshot, to me.");*/
		return MoveExplanationWidget::tr("Principles are under construction right now, sorry!");
	}
	/*return MoveExplanationWidget::tr("None of your switched-on principles has anything to say about this move. "
		"Some of the switched-off ones might: open the principle drawer and switch on more.");*/
	return MoveExplanationWidget::tr("Principles are under construction right now, sorry!");
}

QString getDelayToolTip(int plies) {
	return MoveExplanationWidget::tr("Not the move itself: this happens %n half-move(s) later, in the exchange that follows.", nullptr, plies);
}

QString getMaterialToolTip() {
	return MoveExplanationWidget::tr("Not a principle: the move simply comes out ahead in material. "
		"Rhea's weighted material evaluation takes care of that.");
}

} // !namespace

MoveExplanationWidget::MoveExplanationWidget(Doorman& doorman, QWidget* parent)
	: QWidget(parent) {
	QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Preferred);
	policy.setHeightForWidth(true);
	setSizePolicy(policy);
	setMouseTracking(true);
	setVisible(false);
	doorman.attach(*this);
}

void MoveExplanationWidget::setExplanations(const std::vector<MoveExplanation>& newExplanations) {
	if (newExplanations == explanations) {
		return;
	}
	explanations = newExplanations;
	if (!hasRow(currentPick)) {
		currentPick = {};
	}
	setVisible(!explanations.empty());
	updateGeometry();
	update();
}

const std::vector<MoveExplanation>& MoveExplanationWidget::getExplanations() const {
	return explanations;
}

void MoveExplanationWidget::setPick(const ExplanationPick& pick) {
	currentPick = hasRow(pick) ? pick : ExplanationPick{};
	update();
}

const ExplanationPick& MoveExplanationWidget::getPick() const {
	return currentPick;
}

void MoveExplanationWidget::setPanelColor(const QColor& color) {
	panelColor = color;
	update();
}

bool MoveExplanationWidget::hasHeightForWidth() const {
	return true;
}

int MoveExplanationWidget::heightForWidth(int width) const {
	return layoutContent(nullptr, width);
}

QSize MoveExplanationWidget::sizeHint() const {
	const int width = std::max(this->width(), 240);
	return {width, heightForWidth(width)};
}

void MoveExplanationWidget::paintEvent(QPaintEvent* event) {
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
		explanations.size() > 1 ? tr("Why these moves") : tr("Why this move"));

	areas.clear();
	layoutContent(&painter, width());
}

bool MoveExplanationWidget::event(QEvent* event) {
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

void MoveExplanationWidget::mouseMoveEvent(QMouseEvent* event) {
	const Area* area = findArea(event->position().toPoint());
	setCursor(area && area->pick.move != 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
	QWidget::mouseMoveEvent(event);
}

void MoveExplanationWidget::mousePressEvent(QMouseEvent* event) {
	const Area* area = findArea(event->position().toPoint());
	if (event->button() != Qt::LeftButton || !area || area->pick.move == 0) {
		QWidget::mousePressEvent(event);
		return;
	}
	currentPick = area->pick == currentPick ? ExplanationPick{} : area->pick;
	update();
	emit picked(currentPick);
}

const MoveExplanationWidget::Area* MoveExplanationWidget::findArea(const QPoint& point) const {
	for (const Area& area : areas) {
		if (area.rect.contains(point)) {
			return &area;
		}
	}
	return nullptr;
}

bool MoveExplanationWidget::hasRow(const ExplanationPick& pick) const {
	if (pick.move == 0) {
		return false;
	}
	for (const MoveExplanation& explanation : explanations) {
		if (explanation.move != pick.move) continue;
		const std::vector<PrincipleReason>& rows = pick.objection ? explanation.objections : explanation.reasons;
		if (std::any_of(rows.begin(), rows.end(), [&](const PrincipleReason& row) { return row.id == pick.id; })) {
			return true;
		}
	}
	return false;
}

int MoveExplanationWidget::layoutContent(QPainter* painter, int width) const {
	const QColor text = palette().color(QPalette::Text);
	const QFont baseFont = font();
	const QFont smallFont = makeSmallFont(baseFont);
	const QFont moveFont = makeMoveFont(baseFont);
	QFont boldFont = baseFont;
	boldFont.setBold(true);
	const QFontMetrics baseMetrics(baseFont);
	const QFontMetrics smallMetrics(smallFont);
	const QFontMetrics moveMetrics(moveFont);
	const int innerWidth = std::max(width - 2 * CARD_PADDING, 60);
	const int left = CARD_PADDING;
	const int rowHeight = std::max(baseMetrics.height(), BAR_HEIGHT + 8);
	const int percentWidth = smallMetrics.horizontalAdvance("100%") + 4;

	int y = CARD_PADDING + HEADER_HEIGHT;

	const auto drawRows = [&](const MoveExplanation& explanation, const std::vector<PrincipleReason>& rows, bool objection) {
		const QColor color = objection ? AGAINST_COLOR : FOR_COLOR;
		for (const PrincipleReason& row : rows) {
			const float strength = std::abs(row.strength);
			const float share = std::min(strength / FULL_STRENGTH, 1.0f);	//what the bar stands for
			const ExplanationPick pick{explanation.move, row.id, objection};
			const QRect rowRect(left - 4, y - 1, innerWidth + 8, rowHeight + 2);
			if (painter) {
				if (pick == currentPick) {
					painter->setPen(Qt::NoPen);
					painter->setBrush(withAlpha(color, 45));
					painter->drawRoundedRect(QRectF(rowRect), 5, 5);
				}

				const qreal fill = std::max(share, 0.15f);
				const QRectF track(left, y + (rowHeight - BAR_HEIGHT) / 2.0, BAR_WIDTH, BAR_HEIGHT);
				QPainterPath trackShape;
				trackShape.addRoundedRect(track, BAR_HEIGHT / 2.0, BAR_HEIGHT / 2.0);
				painter->fillPath(trackShape, withAlpha(text, 22));
				QPainterPath fillShape;
				fillShape.addRoundedRect(QRectF(track.left(), track.top(), track.width() * fill, track.height()), BAR_HEIGHT / 2.0, BAR_HEIGHT / 2.0);
				painter->fillPath(fillShape, withAlpha(color, static_cast<int>(130 + 125 * fill)));

				//the share in percent at the far right, barely visible
				painter->setFont(smallFont);
				painter->setPen(withAlpha(text, 70));
				const QRect percentRect(left + innerWidth - percentWidth, y, percentWidth, rowHeight);
				painter->drawText(percentRect, Qt::AlignRight | Qt::AlignVCenter, QString("%1%").arg(std::lround(share * 100)));

				//a gray "+n" when it only happens n half-moves later
				const QString delay = row.delayPlies > 0 ? QString("+%1").arg(row.delayPlies) : QString();
				const int delayWidth = delay.isEmpty() ? 0 : smallMetrics.horizontalAdvance(delay) + 6;

				painter->setFont(strength >= BOLD_STRENGTH ? boldFont : baseFont);
				const QFontMetrics titleMetrics(painter->font());
				const int titleLeft = left + BAR_WIDTH + BAR_TO_TEXT;
				const int titleSpace = percentRect.left() - 4 - titleLeft - delayWidth;
				const QString title = titleMetrics.elidedText(QString::fromStdString(row.title), Qt::ElideRight, titleSpace);
				painter->setPen(withAlpha(text, static_cast<int>(150 + 105 * std::min(strength / BOLD_STRENGTH, 1.0f))));
				painter->drawText(QRect(titleLeft, y, titleSpace, rowHeight), Qt::AlignLeft | Qt::AlignVCenter, title);

				QString toolTip = QString::fromStdString(row.title) + "\n" + QString::fromStdString(row.description);
				if (!delay.isEmpty()) {
					const QRect delayRect(titleLeft + titleMetrics.horizontalAdvance(title) + 6, y, delayWidth, rowHeight);
					painter->setFont(smallFont);
					painter->setPen(withAlpha(text, 110));
					painter->drawText(delayRect, Qt::AlignLeft | Qt::AlignVCenter, delay);
					toolTip += "\n\n" + getDelayToolTip(row.delayPlies);
				}
				areas.push_back({rowRect, toolTip, pick});
			}
			y += rowHeight + ROW_GAP;
		}
	};

	for (std::size_t index = 0; index < explanations.size(); ++index) {
		const MoveExplanation& explanation = explanations[index];
		if (index > 0) {
			y += SECTION_GAP / 2;
			if (painter) {
				painter->setPen(QPen(withAlpha(text, 35), 1));
				painter->drawLine(QPointF(left, y + 0.5), QPointF(left + innerWidth, y + 0.5));
			}
			y += SECTION_GAP / 2;
		}

		if (painter) {
			painter->setFont(moveFont);
			painter->setPen(text);
			painter->drawText(QRect(left, y, innerWidth, moveMetrics.height()), Qt::AlignLeft | Qt::AlignVCenter,
				QString::fromStdString(explanation.label));
		}
		y += moveMetrics.height() + 6;

		//not a principle: shown as its own category
		if (explanation.winsMaterial) {
			const QString chipText = tr("Wins material");
			const int chipWidth = smallMetrics.horizontalAdvance(chipText) + 16;
			const int chipHeight = smallMetrics.height() + 6;
			if (painter) {
				const QRectF chip(left + 0.5, y + 0.5, chipWidth - 1, chipHeight - 1);
				painter->setPen(QPen(MATERIAL_COLOR, 1, Qt::DashLine));
				painter->setBrush(withAlpha(MATERIAL_COLOR, 40));
				painter->drawRoundedRect(chip, chipHeight / 2.0, chipHeight / 2.0);
				painter->setFont(smallFont);
				painter->setPen(text);
				painter->drawText(chip, Qt::AlignCenter, chipText);
				areas.push_back({chip.toAlignedRect(), getMaterialToolTip(), {}});
			}
			y += chipHeight + ROW_GAP + 2;
		}

		drawRows(explanation, explanation.reasons, false);
		if (!explanation.reasons.empty() && !explanation.objections.empty()) {
			y += GROUP_GAP / 2 - ROW_GAP;
			if (painter) {
				painter->setPen(QPen(withAlpha(text, 25), 1, Qt::DotLine));
				painter->drawLine(QPointF(left + BAR_WIDTH + BAR_TO_TEXT, y + 0.5), QPointF(left + innerWidth, y + 0.5));
			}
			y += GROUP_GAP / 2;
		}
		drawRows(explanation, explanation.objections, true);

		//only when nothing at all has something to say about the move
		if (explanation.reasons.empty() && explanation.objections.empty() && !explanation.winsMaterial) {
			const QRect bounds = smallMetrics.boundingRect(QRect(left, y, innerWidth, 10000), Qt::TextWordWrap, getHintText(explanation));
			if (painter) {
				painter->setFont(smallFont);
				painter->setPen(withAlpha(text, 170));
				painter->drawText(QRect(left, y, innerWidth, bounds.height()), Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop, getHintText(explanation));
			}
			y += bounds.height() + ROW_GAP;
		}
		y -= ROW_GAP;
	}
	return y + CARD_PADDING;
}
