#ifndef SEARCHSTATUSLINE_HPP
#define SEARCHSTATUSLINE_HPP

#include <cstdint>

#include <QWidget>

class QTimer;
class SearchRecorder;

//the search window's numbers in two small lines for the analysis sidebar and the play view:
//the running iteration as a progress bar (it fills once per depth, over the finished one before it, in a colour that
//goes from a faint grey at depth 1 to full turquoise at depth 8) with the depth beside it, then status, root moves,
//thinking time and nodes per second with a triangle for whether the speed went up or down since the last update
//depthOnly: just the first line (bar and depth), for the play view
class SearchStatusLine : public QWidget {
public:
	explicit SearchStatusLine(QWidget* parent = nullptr, bool depthOnly = false);

	void setRecorder(SearchRecorder& recorder);
	QSize sizeHint() const override;

protected:
	void paintEvent(QPaintEvent* event) override;
	void showEvent(QShowEvent* event) override;
	void hideEvent(QHideEvent* event) override;

private:
	void poll();	//asks for snapshots like the search window, only while shown

	SearchRecorder* recorder = nullptr;
	QTimer* timer = nullptr;
	bool depthOnly = false;
	std::uint64_t generation = 0;

	bool haveSearch = false;
	bool finished = false;
	int searchedMoves = 0;
	int rootMoves = 0;
	double seconds = 0;
	int depth = 0;	//the iteration (while thinking) or the depth reached
	int targetDepth = 0;	//fixed depth: where the iterations end, 0 = timed
	int timeLimitMs = 0;	//0: fixed depth
	double rate = 0;	//nodes per second, since the last update while searching, the average when done
	int trend = 0;	//+1 faster, -1 slower, 0 about the same

	std::uint64_t searchId = 0;
	std::uint64_t lastNodes = 0;
	double lastSeconds = 0;
	std::uint64_t rootCountSearch = 0;	//the search the legal root move count was made for
	int legalRootMoves = 0;
};

#endif
