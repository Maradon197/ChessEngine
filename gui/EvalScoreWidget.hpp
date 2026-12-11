#ifndef EVALSCOREWIDGET_HPP
#define EVALSCOREWIDGET_HPP

#include <QColor>
#include <QWidget>

class Doorman;
class QVariantAnimation;

//the engine's overall score as one big number on a backdrop that is white when white is winning, black when black
//is, grey in between (same curve as a classic eval bar, eased), with a plain-words line under it ("White is better")
//the board control map that used to sit above it is now the tint on the analysis board itself
class EvalScoreWidget : public QWidget {
	Q_OBJECT

public:
	explicit EvalScoreWidget(Doorman& doorman, QWidget* parent = nullptr);

	void setPanelColor(const QColor& color);

	//overall score from white's view
	void setOverallCentipawns(int centipawns);
	void setOverallMate(int movesToMate);	//negative: black mates, 0: the game is over by mate
	void clearOverall();

	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;

protected:
	void paintEvent(QPaintEvent* event) override;

private:
	void setScore(const QString& text, const QString& words, qreal share);

	QColor panelColor;
	QString scoreText;	//"+0.35", "#3", "–"
	QString scoreWords;	//"White is slightly better"
	qreal scoreShare = 0.5;	//shown share of white: 0 black wins, 1 white wins; eased
	bool hasScore = false;
	QVariantAnimation* scoreEase = nullptr;
};

#endif
