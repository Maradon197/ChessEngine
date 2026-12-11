#ifndef SEARCHSTATUSLINE_HPP
#define SEARCHSTATUSLINE_HPP

#include <cstdint>

#include <QWidget>

class QTimer;
class SearchRecorder;

//the search's depth in one small line for the analysis sidebar and the play view: a bar of one segment per depth with
//"Depth 12 / 16" beside it. Every depth costs a few times more than the one before, so the segments grow the same way
//and the bar fills about evenly over the thinking time instead of racing through the first ten depths in a blink.
//The fill runs from a faint grey on the left to the full searching colour on the right; the running depth fills its
//segment as its root moves are done. Fixed depth: the bar ends at the target. Timed or open-ended: it ends one depth
//past the current one or at the depth the last search reached, whichever is deeper
class SearchStatusLine : public QWidget {
public:
	explicit SearchStatusLine(QWidget* parent = nullptr);

	void setRecorder(SearchRecorder& recorder);
	QSize sizeHint() const override;

protected:
	void paintEvent(QPaintEvent* event) override;
	void showEvent(QShowEvent* event) override;
	void hideEvent(QHideEvent* event) override;

private:
	void poll();	//asks for snapshots like the search window, only while shown
	int getBarDepth() const;	//the depth the bar's right end stands for

	SearchRecorder* recorder = nullptr;
	QTimer* timer = nullptr;
	std::uint64_t generation = 0;

	bool haveSearch = false;
	bool finished = false;
	int searchedMoves = 0;
	int rootMoves = 0;
	int depth = 0;	//the iteration (while thinking) or the depth reached
	int targetDepth = 0;	//fixed depth: where the iterations end, 0 = timed

	std::uint64_t searchId = 0;
	int lastReachedDepth = 0;	//of the search before this one: a timed search's bar starts out that long
	std::uint64_t rootCountSearch = 0;	//the search the legal root move count was made for
	int legalRootMoves = 0;
};

#endif
