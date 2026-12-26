#ifndef ANALYSISSIDEBAR_HPP
#define ANALYSISSIDEBAR_HPP

#include <QWidget>

#include "GuiTypes.hpp"

class Doorman;
class KeyBindings;
class QCheckBox;
class QGridLayout;
class QLabel;
class QSlider;
class SearchRecorder;
class SearchSettingsWidget;
class SearchStatusLine;
class QScrollArea;
class QVariantAnimation;

//evaluation column on the right of the board; slides out of the window and back in on its key
class AnalysisSidebar : public QWidget {
	Q_OBJECT

public:
	AnalysisSidebar(Doorman& doorman, KeyBindings& keyBindings, QWidget* parent = nullptr);

	void setShown(bool shown);
	bool isShown() const;
	void setRoom(int width);	//what is left next to the board: the sidebar grows into it, but never below its normal width

	EngineSearchLimit getSearchLimit() const;	//how deep or how long the engine analyses every position
	int getQuiescenceDepth() const;	//plies of captures behind that, 0 = off
	bool isEngineArrowShown() const;	//the engine draws its best move
	int getControlDepth() const;	//board control tint: plies down the best line, 0 = off, CONTROL_TRACK_DEPTH = to its end

	void setSearchRecorder(SearchRecorder& recorder);
	void setSearchStatusShown(bool shown);	//the small search status, while the search window is closed
	void setEngineThinking(bool thinking);	//the engine analyses: "Move now" works

	//the sidebar's parts, the tutorial points at them
	QWidget* getScoreCard() const;
	QWidget* getCriteriaCard() const;
	QWidget* getDisplaySettings() const;
	QWidget* getEngineSettings() const;
	QWidget* getInsightsCard() const;
	void scrollTo(QWidget* part);	//scrolls the column so the part shows

signals:
	void searchLimitChanged(const EngineSearchLimit& limit);
	void quiescenceDepthChanged(int depth);
	void engineArrowShownChanged(bool shown);
	void controlDepthChanged(int depth);
	void moveNowRequested();	//stop analysing, show the best move found so far

protected:
	void resizeEvent(QResizeEvent* event) override;

private:
	void applyProgress();
	void arrangeParts();	//one column, or two around the insights card if the sidebar is wide enough

	QScrollArea* content = nullptr;
	QGridLayout* grid = nullptr;
	int fullWidth = 0;	//when slid out completely
	QWidget* scoreCard = nullptr;
	QWidget* criteriaCard = nullptr;
	QWidget* displaySettings = nullptr;
	QWidget* engineSettings = nullptr;
	QWidget* insightsCard = nullptr;
	SearchSettingsWidget* searchSettings = nullptr;
	QCheckBox* engineArrow = nullptr;
	QSlider* controlSlider = nullptr;
	QLabel* controlValue = nullptr;
	int controlDepth = DEFAULT_CONTROL_DEPTH;
	QSlider* tintSlider = nullptr;
	QLabel* tintValue = nullptr;
	int tintPercent = DEFAULT_CONTROL_TINT_PERCENT;
	SearchStatusLine* searchStatus = nullptr;
	QVariantAnimation* slide = nullptr;
	qreal progress = 1;
	bool shown = true;
};

#endif
