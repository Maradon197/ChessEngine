#ifndef PILLSWITCH_HPP
#define PILLSWITCH_HPP

#include <array>

#include <QString>
#include <QWidget>

class QVariantAnimation;

//two-segment pill, e.g. "Analysis | Play" in the toolbar or "Depth | Time" over the engine's slider;
//the raised highlight slides over to the current segment
class PillSwitch : public QWidget {
	Q_OBJECT

public:
	//padding: around each label, the toolbar's pill uses the defaults, smaller ones fit a settings row
	PillSwitch(const QString& left, const QString& right, QWidget* parent = nullptr,
		int segmentPadding = 16, int verticalPadding = 7);

	void setIndex(int index, bool animated = true);	//0 = left, 1 = right; emits nothing
	int getIndex() const { return index; }

	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;

signals:
	void indexRequested(int index);	//a segment was clicked; whoever owns the pill decides and calls setIndex()

protected:
	void paintEvent(QPaintEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;
	void mouseReleaseEvent(QMouseEvent* event) override;
	void mouseMoveEvent(QMouseEvent* event) override;
	void leaveEvent(QEvent* event) override;
	void changeEvent(QEvent* event) override;

private:
	QFont getLabelFont() const;
	QRectF getSegmentRect(int segment) const;
	int getSegmentAt(const QPointF& point) const;	//-1 outside

	std::array<QString, 2> labels;
	int segmentPadding;
	int verticalPadding;
	int index = 0;
	qreal position = 0;	//0: highlight on the left segment, 1: on the right one
	int hovered = -1;
	int pressed = -1;
	QVariantAnimation* slide = nullptr;
};

#endif
