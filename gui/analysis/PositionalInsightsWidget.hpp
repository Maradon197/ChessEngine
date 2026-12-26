#ifndef POSITIONALINSIGHTSWIDGET_HPP
#define POSITIONALINSIGHTSWIDGET_HPP

#include <vector>

#include <QColor>
#include <QRect>
#include <QString>
#include <QWidget>

#include "GuiTypes.hpp"

class Doorman;

//"Positional insights": the principles that help one side most and hurt it most right now, next to them the principles
//a move changes most (the last move, the engine's or a drawn one). Every row is "value +change". A click on a row opens
//it up to its components, and while the mouse is on one of them the core shows on the board what it is about.
//Both parts are side by side if the card is wide enough, otherwise below each other
class PositionalInsightsWidget : public QWidget {
	Q_OBJECT

public:
	explicit PositionalInsightsWidget(Doorman& doorman, QWidget* parent = nullptr);

	void setInsights(const PositionalInsights& insights);

	void setPanelColor(const QColor& color);

	bool hasHeightForWidth() const override;
	int heightForWidth(int width) const override;
	QSize sizeHint() const override;

signals:
	void hovered(const InsightHover& hover);	//the mouse is on another component, component COUNT: on none
	void sourceChosen(InsightSource source);	//which move the changes are about

protected:
	void paintEvent(QPaintEvent* event) override;
	bool event(QEvent* event) override;
	void mouseMoveEvent(QMouseEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;
	void leaveEvent(QEvent* event) override;
	void hideEvent(QHideEvent* event) override;

private:
	enum class AreaType {ROW, COMPONENT, SOURCE};
	//the opened row; the same principle can be in a list and in the changes
	struct OpenRow {
		PrincipleId id = PrincipleId::COUNT;	//COUNT: none
		bool inChanges = false;

		bool operator==(const OpenRow& other) const = default;
	};
	struct Area {
		AreaType type = AreaType::ROW;
		QRect rect;
		QString toolTip;
		OpenRow row;
		InsightHover hover;
		InsightSource source = InsightSource::PLAYED;
	};

	//these measure (painter null) or paint, and return the y below what they laid out
	int layoutContent(QPainter* painter, int width) const;
	int layoutLists(QPainter* painter, int left, int top, int width) const;
	int layoutChanges(QPainter* painter, int left, int top, int width) const;
	int layoutTitle(QPainter* painter, int left, int top, int width, const QString& title) const;
	int layoutSources(QPainter* painter, int left, int top, int width) const;
	//minRows: room for this many rows is kept even if there are fewer, so the card doesn't jump
	int layoutRows(QPainter* painter, int left, int top, int width, const std::vector<Insight>& rows, std::size_t minRows,
		bool inChanges, const QString& emptyText) const;
	int layoutComponents(QPainter* painter, int left, int top, int width, const Insight& insight, bool inChanges) const;
	void paintNumbers(QPainter& painter, const QRect& rect, int value, int change) const;	//"50 +3", right-aligned

	const Area* findArea(const QPoint& point) const;
	void setHover(const InsightHover& hover);
	void refreshHover();	//the content moved under a mouse that stands still

	PositionalInsights insights;
	OpenRow openRow;
	InsightHover currentHover;
	QColor panelColor;
	mutable std::vector<Area> areas;	//filled while painting
};

#endif
