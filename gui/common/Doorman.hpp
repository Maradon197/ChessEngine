#ifndef DOORMAN_HPP
#define DOORMAN_HPP

#include <array>
#include <atomic>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QObject>
#include <QPointer>
#include <QThread>

#include "DataTypes.hpp"
#include "GuiTypes.hpp"

class BoardWidget;
class MoveTreeOverlay;
class EvalScoreWidget;
class EvalCriteriaWidget;
class MoveExplanationWidget;
class PlayView;
class PrincipleDrawer;

//all setters are thread-safe and never emit signals
class Doorman : public QObject {
	Q_OBJECT

public:
	explicit Doorman(QObject* parent = nullptr);
	~Doorman() override;

	//board
	void setPosition(const Position& position);	//also stored in the current tree node
	void playMove(Move move, const std::string& label = {});	//follows an existing child or forks a new branch
	void setLegalMoves(const MoveList& legalMoves);
	void clearLegalMoves();
	void setLastMove(Move move);
	void clearLastMove();
	void setBoardOrientation(Color bottomColor);
	void setBoardInteractive(bool interactive);

	void setUserHighlights(const std::vector<Highlight>& highlights);
	void setUserArrows(const std::vector<Arrow>& arrows);
	void clearUserAnnotations();
	void setEngineHighlights(const std::vector<Highlight>& highlights);
	void setEngineArrows(const std::vector<Arrow>& arrows);
	void setEngineGhosts(const std::vector<GhostPiece>& ghosts, const std::vector<Square>& fadedSquares);	//cleared with the other engine annotations
	void clearEngineAnnotations();
	//premoves, GUI thread only: see BoardWidget; nullopt = no premoves
	void setPremoveSide(std::optional<Color> side);
	std::optional<Arrow> takePremove();
	void playPremove(Arrow premove);	//set the legal moves of its source square first
	void flashSquare(Square square, int durationMs);	//a short outline pulse, e.g. the engine's piece about to move

	//evaluation
	void setOverallCentipawns(int centipawns);	//white's perspective
	void setOverallMate(int movesToMate);	//negative: black mates
	void clearOverallEval();
	void setGameStatus(GameStatus status);	//a finished game locks the board, checkmate shows in the overall card
	void setCriterion(EvalCriterion criterion, int value);
	void clearCriteria();
	void setSquareValues(const SquareValues& values, float balance = 0);	//board control tint, positive: good for white; balance tilts the whole map
	void setControlTintShown(bool shown);	//the tint on the board, off: the squares as they are
	void setControlTintStrength(qreal strength);	//0 nothing .. 1 a full overlay (GUI thread)
	void setMoveExplanations(const std::vector<MoveExplanation>& explanations);	//why the arrows' moves are good, in the analysis sidebar
	void clearMoveExplanations();
	void clearExplanationPick();	//the card's picked principle row goes back to normal

	//move tree
	void setTreeOrigin(Clock fullmoveNumber, Color sideToMove);
	NodeId addTreeNode(NodeId parent, Move move, const Position& position, const std::string& label = {});
	void removeTreeNode(NodeId id);
	void clearTree();
	void setCurrentTreeNode(NodeId id);

	//principles, identified by their unique title
	void setPrinciples(const std::vector<Principle>& principles);	//titles already known keep their enabled and useful state
	void setPrincipleEnabled(const std::string& title, bool enabled);
	void setPrincipleUseful(const std::string& title, bool useful);	//whether the engine can actually work with it

	void loadPrinciplesFromEngine();	//copies PRINCIPLES from the engine into the drawer list

	//appearance
	void setThemeMode(ThemeMode mode);
	void setColor(ColorRole role, ColorValue color);
	void resetColors();

	//queries
	std::vector<Move> getMovesToTreeNode(NodeId id) const;	//GUI thread only
	Position getPosition() const;
	NodeId getCurrentTreeNode() const;
	std::vector<Highlight> getUserHighlights() const;
	std::vector<Arrow> getUserArrows() const;
	ThemeMode getThemeMode() const;
	ColorValue getColor(ColorRole role) const;
	GameStatus getGameStatus() const;
	std::vector<Principle> getPrinciples() const;

	//called by the widgets in their constructors
	void attach(BoardWidget& boardWidget);
	void attach(MoveTreeOverlay& moveTreeOverlay);
	void attach(EvalScoreWidget& evalScoreWidget);
	void attach(EvalCriteriaWidget& evalCriteriaWidget);
	void attach(MoveExplanationWidget& moveExplanationWidget);
	void attach(PrincipleDrawer& principleDrawerWidget);
	void attach(PlayView& playView);

signals:
	void moveAttempted(Move move);	//not verified, answer with playMove()
	void squareSelected(Square square);
	void selectionCleared();
	void userAnnotationsChanged(const std::vector<Highlight>& highlights, const std::vector<Arrow>& arrows);
	void treeNodeSelected(NodeId id, const Position& position);	//board already shows the position
	void principleEnabledChanged(const std::string& title, bool enabled);	//user switched a principle on or off
	void explanationPicked(const ExplanationPick& pick);	//a principle row of the "why this move" card was clicked, move 0: unpicked
	void engineMoveRequested(const Position& position);	//play view: the engine's side is to move, search (limit from the play view) and answer like a user move

private:
	template <typename Function>
	void runInGuiThread(Function&& function);

	void showTreeNode(NodeId id);
	void rememberBoardState();
	void storePrincipleFlag(const std::string& title, bool Principle::* flag, bool value);
	void applyTheme();
	void applyColors();

	QPointer<BoardWidget> board;
	QPointer<MoveTreeOverlay> moveTree;
	QPointer<EvalScoreWidget> evalScore;
	QPointer<EvalCriteriaWidget> evalCriteria;
	QPointer<MoveExplanationWidget> moveExplanation;
	QPointer<PrincipleDrawer> principleDrawer;

	std::atomic<NodeId> nextNodeId{ROOT_NODE + 1};

	mutable std::mutex stateMutex;
	Position currentPosition{};
	NodeId currentNode = ROOT_NODE;
	GameStatus gameStatus{};
	std::vector<Highlight> userHighlights;
	std::vector<Arrow> userArrows;
	SquareValues controlValues{};	//GUI thread: the latest board control values, shown when the tint is on
	float controlBalance = 0;
	bool controlTintShown = false;
	qreal controlTintStrength = DEFAULT_CONTROL_TINT_PERCENT / 100.0;
	ThemeMode themeMode = ThemeMode::SYSTEM;
	bool darkTheme = false;
	std::array<std::optional<ColorValue>, COLOR_ROLE_COUNT> customColors;
	std::vector<Principle> principles;
};

template <typename Function>
void Doorman::runInGuiThread(Function&& function) {
	if (QThread::currentThread() == thread()) {
		function();
	} else {
		QMetaObject::invokeMethod(this, std::forward<Function>(function), Qt::QueuedConnection);
	}
}

#endif
