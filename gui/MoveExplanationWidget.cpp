#include "MoveExplanationWidget.hpp"

#include <algorithm>
#include <cmath>

#include <QEvent>
#include <QHelpEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>

#include "Doorman.hpp"

namespace {

constexpr qreal CARD_RADIUS = 12;
constexpr int CARD_PADDING = 12;
constexpr int HEADER_HEIGHT = 22;
constexpr int SECTION_GAP = 14;	//between two explained moves
constexpr int GROUP_GAP = 8;	//between "speaks for" and "speaks against"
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

QString getSourceText(MoveExplanation::Source source) {
	switch (source) {
		case MoveExplanation::Source::ENGINE: return MoveExplanationWidget::tr("Rhea's move");
		case MoveExplanation::Source::USER_ARROW: return MoveExplanationWidget::tr("your arrow");
		case MoveExplanation::Source::USER_ARROW_ENGINE_PICK: return MoveExplanationWidget::tr("your arrow · Rhea's pick");
	}
	return {};
}

QString getHintText(const MoveExplanation& explanation) {
	if (explanation.allPrinciplesEnabled) {
		return MoveExplanationWidget::tr("You found a rare one: none of Rhea's principles explains this move. "
			"Please send the PGN and the move number, or a screenshot, to me.");
	}
	return MoveExplanationWidget::tr("None of your switched-on principles explains this move. "
		"Some of the switched-off ones might: open the principle drawer and switch on more.");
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
	setVisible(!explanations.empty());
	updateGeometry();
	update();
}

const std::vector<MoveExplanation>& MoveExplanationWidget::getExplanations() const {
	return explanations;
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

	toolTipAreas.clear();
	layoutContent(&painter, width());
}

bool MoveExplanationWidget::event(QEvent* event) {
	if (event->type() == QEvent::ToolTip) {
		auto* help = static_cast<QHelpEvent*>(event);
		for (const ToolTipArea& area : toolTipAreas) {
			if (area.rect.contains(help->pos())) {
				QToolTip::showText(help->globalPos(), area.text, this, area.rect);
				return true;
			}
		}
		QToolTip::hideText();
		return true;
	}
	return QWidget::event(event);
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

	int y = CARD_PADDING + HEADER_HEIGHT;

	//"speaks for" / "speaks against" and their rows
	const auto drawGroup = [&](const QString& caption, const std::vector<PrincipleReason>& reasons, const QColor& color) {
		if (painter) {
			painter->setFont(smallFont);
			painter->setPen(withAlpha(text, 130));
			painter->drawText(QRect(left, y, innerWidth, smallMetrics.height()), Qt::AlignLeft | Qt::AlignVCenter, caption);
		}
		y += smallMetrics.height() + ROW_GAP;
		for (const PrincipleReason& reason : reasons) {
			const float strength = std::abs(reason.strength);
			if (painter) {
				const qreal fill = std::clamp(strength / FULL_STRENGTH, 0.15f, 1.0f);
				const QRectF track(left, y + (rowHeight - BAR_HEIGHT) / 2.0, BAR_WIDTH, BAR_HEIGHT);
				QPainterPath trackShape;
				trackShape.addRoundedRect(track, BAR_HEIGHT / 2.0, BAR_HEIGHT / 2.0);
				painter->fillPath(trackShape, withAlpha(text, 22));
				QPainterPath fillShape;
				fillShape.addRoundedRect(QRectF(track.left(), track.top(), track.width() * fill, track.height()), BAR_HEIGHT / 2.0, BAR_HEIGHT / 2.0);
				painter->fillPath(fillShape, withAlpha(color, static_cast<int>(130 + 125 * fill)));

				painter->setFont(strength >= BOLD_STRENGTH ? boldFont : baseFont);
				painter->setPen(withAlpha(text, static_cast<int>(150 + 105 * std::min(strength / BOLD_STRENGTH, 1.0f))));
				const QRect textRect(left + BAR_WIDTH + BAR_TO_TEXT, y, innerWidth - BAR_WIDTH - BAR_TO_TEXT, rowHeight);
				const QString title = QFontMetrics(painter->font()).elidedText(QString::fromStdString(reason.title), Qt::ElideRight, textRect.width());
				painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, title);
				toolTipAreas.push_back({QRect(left, y, innerWidth, rowHeight),
					QString::fromStdString(reason.title) + "\n" + QString::fromStdString(reason.description)});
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

		//the move and whose it is
		if (painter) {
			painter->setFont(moveFont);
			painter->setPen(text);
			const QString label = QString::fromStdString(explanation.label);
			painter->drawText(QRect(left, y, innerWidth, moveMetrics.height()), Qt::AlignLeft | Qt::AlignVCenter, label);
			painter->setFont(smallFont);
			painter->setPen(withAlpha(text, 140));
			const int sourceLeft = left + moveMetrics.horizontalAdvance(label) + 8;
			painter->drawText(QRect(sourceLeft, y, left + innerWidth - sourceLeft, moveMetrics.height()), Qt::AlignLeft | Qt::AlignVCenter,
				smallMetrics.elidedText(getSourceText(explanation.source), Qt::ElideRight, left + innerWidth - sourceLeft));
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
				toolTipAreas.push_back({chip.toAlignedRect(), getMaterialToolTip()});
			}
			y += chipHeight + GROUP_GAP;
		}

		if (!explanation.reasons.empty()) {
			drawGroup(tr("Speaks for it"), explanation.reasons, FOR_COLOR);
		}
		if (!explanation.objections.empty()) {
			if (!explanation.reasons.empty()) y += GROUP_GAP - ROW_GAP;
			drawGroup(tr("Speaks against it"), explanation.objections, AGAINST_COLOR);
		}

		//nothing speaks for the move
		if (explanation.reasons.empty() && !explanation.winsMaterial) {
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
