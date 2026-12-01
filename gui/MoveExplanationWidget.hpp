#ifndef MOVEEXPLANATIONWIDGET_HPP
#define MOVEEXPLANATIONWIDGET_HPP

#include <vector>

#include <QColor>
#include <QRect>
#include <QString>
#include <QWidget>

#include "GuiTypes.hpp"

class Doorman;

//"why this move": for the engine's arrow (or the arrows the user drew) up to three principles that speak for the
//move and up to two against it, each drawn as strong as it is. Hidden while there is nothing to explain
class MoveExplanationWidget : public QWidget {
	Q_OBJECT

public:
	explicit MoveExplanationWidget(Doorman& doorman, QWidget* parent = nullptr);

	void setExplanations(const std::vector<MoveExplanation>& explanations);
	const std::vector<MoveExplanation>& getExplanations() const;

	void setPanelColor(const QColor& color);

	bool hasHeightForWidth() const override;
	int heightForWidth(int width) const override;
	QSize sizeHint() const override;

protected:
	void paintEvent(QPaintEvent* event) override;
	bool event(QEvent* event) override;

private:
	struct ToolTipArea {
		QRect rect;
		QString text;
	};

	//measures (painter null) or paints the content for the given width, returns the height it needs
	int layoutContent(QPainter* painter, int width) const;

	std::vector<MoveExplanation> explanations;
	QColor panelColor;
	mutable std::vector<ToolTipArea> toolTipAreas;	//filled while painting
};

#endif
