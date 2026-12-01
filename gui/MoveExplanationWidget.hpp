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
//move (green) and up to two against it (red), each drawn as strong as it is. A click on a principle picks it, the
//core then shows on the board what the principle is about. Hidden while there is nothing to explain
class MoveExplanationWidget : public QWidget {
	Q_OBJECT

public:
	explicit MoveExplanationWidget(Doorman& doorman, QWidget* parent = nullptr);

	void setExplanations(const std::vector<MoveExplanation>& explanations);	//keeps the pick if its row is still there
	const std::vector<MoveExplanation>& getExplanations() const;
	void setPick(const ExplanationPick& pick);	//move 0: nothing picked
	const ExplanationPick& getPick() const;

	void setPanelColor(const QColor& color);

	bool hasHeightForWidth() const override;
	int heightForWidth(int width) const override;
	QSize sizeHint() const override;

signals:
	void picked(const ExplanationPick& pick);	//the user clicked a principle row, move 0: clicked the picked one again

protected:
	void paintEvent(QPaintEvent* event) override;
	bool event(QEvent* event) override;
	void mouseMoveEvent(QMouseEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;

private:
	struct Area {
		QRect rect;
		QString toolTip;
		ExplanationPick pick;	//move 0: no principle row
	};

	//measures (painter null) or paints the content for the given width, returns the height it needs
	int layoutContent(QPainter* painter, int width) const;
	const Area* findArea(const QPoint& point) const;
	bool hasRow(const ExplanationPick& pick) const;

	std::vector<MoveExplanation> explanations;
	ExplanationPick currentPick;
	QColor panelColor;
	mutable std::vector<Area> areas;	//filled while painting
};

#endif
