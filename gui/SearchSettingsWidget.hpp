#ifndef SEARCHSETTINGSWIDGET_HPP
#define SEARCHSETTINGSWIDGET_HPP

#include <QString>
#include <QWidget>

#include "GuiTypes.hpp"

class QLabel;
class QPushButton;
class QSlider;
class PillSwitch;

//the engine's search limits, shared by the analysis sidebar and the play view (each keeps its own values):
//	limit		a "Depth | Time" pill picks what the first slider sets:
//				depth	plies the full search looks ahead, up to the horizon
//				time	how long the engine may think; it deepens ply by ply and keeps the deepest result in time
//	quiescence	plies of captures the engine may still play out behind the horizon, so it doesn't stop mid-exchange; 0 = off
//				(only shown with a depth limit; a timed search keeps using the value set there)
//	Move now	stops the engine's running search for this view: it answers with the best move it has
class SearchSettingsWidget : public QWidget {
	Q_OBJECT

public:
	//settingsPrefix: where the values are kept, e.g. "engine/analysis" -> ".../limit", ".../depth", ".../time", ".../quiescence"
	SearchSettingsWidget(const QString& depthTip, const QString& timeTip, const QString& settingsPrefix,
		int defaultDepth, QWidget* parent = nullptr);

	EngineSearchLimit getLimit() const { return limit; }
	int getQuiescenceDepth() const { return quiescenceDepth; }	//also used by timed searches, the slider only shows with a depth

	void setEngineThinking(bool thinking);	//"Move now" is only enabled while the engine thinks for this view
	void setMoveNowText(const QString& tip);	//what "Move now" does in this view

signals:
	void limitChanged(const EngineSearchLimit& limit);	//mode, depth or time
	void quiescenceDepthChanged(int depth);
	void moveNowRequested();	//stop thinking, answer with the best move so far

private:
	QSlider* addSlider(QWidget* caption, const QString& tip, int minimum, int maximum, QLabel*& value,
		QWidget* box = nullptr);	//box: the widget (with a QVBoxLayout) the row goes into, default this
	void applyMode();	//the slider, its value and tooltip for the current mode, without signals
	void saveLimit() const;

	QString settingsPrefix;
	QString depthTip;
	QString timeTip;
	PillSwitch* limitSwitch = nullptr;
	QSlider* limitSlider = nullptr;
	QLabel* limitValue = nullptr;
	QLabel* quiescenceValue = nullptr;
	QWidget* quiescenceBox = nullptr;
	QPushButton* moveNowButton = nullptr;
	EngineSearchLimit limit;
	int quiescenceDepth = 0;
};

#endif
