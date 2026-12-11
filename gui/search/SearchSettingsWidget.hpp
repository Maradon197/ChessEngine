#ifndef SEARCHSETTINGSWIDGET_HPP
#define SEARCHSETTINGSWIDGET_HPP

#include <QString>
#include <QWidget>

#include "GuiTypes.hpp"

class QLabel;
class QPushButton;
class QSlider;

//the engine's search limits, shared by the analysis sidebar and the play view (each keeps its own values):
//	depth		plies the full search looks ahead, up to the horizon; red beyond SLOW_SEARCH_DEPTH, the far right is no limit
//	time		how long the engine may think, the far right is no limit
//				the engine deepens ply by ply and stops at whichever limit it reaches first, keeping the deepest result
//				allowBothUnlimited: the analysis may search on until the position changes ("go get a coffee"),
//				the play view has to move eventually, so there one slider always keeps a limit
//	quiescence	plies of captures the engine may still play out behind the horizon, so it doesn't stop mid-exchange; 0 = off
//	Move now	stops the engine's running search for this view: it answers with the best move it has
class SearchSettingsWidget : public QWidget {
	Q_OBJECT

public:
	//settingsPrefix: where the values are kept, e.g. "engine/analysis" -> ".../depth", ".../time", ".../quiescence"
	SearchSettingsWidget(const QString& depthTip, const QString& timeTip, const QString& settingsPrefix,
		int defaultDepth, bool allowBothUnlimited, QWidget* parent = nullptr);

	EngineSearchLimit getLimit() const { return limit; }
	int getQuiescenceDepth() const { return quiescenceDepth; }

	void setEngineThinking(bool thinking);	//"Move now" is only enabled while the engine thinks for this view
	void setMoveNowText(const QString& tip);	//what "Move now" does in this view

signals:
	void limitChanged(const EngineSearchLimit& limit);	//depth or time
	void quiescenceDepthChanged(int depth);
	void moveNowRequested();	//stop thinking, answer with the best move so far

private:
	QSlider* addSlider(QSlider* slider, const QString& caption, const QString& tip, int minimum, int maximum, QLabel*& value);
	void updateLabels();
	void saveLimit() const;

	QString settingsPrefix;
	bool allowBothUnlimited = true;
	QSlider* depthSlider = nullptr;
	QSlider* timeSlider = nullptr;
	QLabel* depthValue = nullptr;
	QLabel* timeValue = nullptr;
	QLabel* quiescenceValue = nullptr;
	QPushButton* moveNowButton = nullptr;
	EngineSearchLimit limit;
	int quiescenceDepth = 0;
};

#endif
