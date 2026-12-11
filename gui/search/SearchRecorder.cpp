#include "SearchRecorder.hpp"

#include <algorithm>

#include "Searcher.hpp"

SearchRecorder::SearchRecorder() {
	nodes.reserve(NODE_BUDGET + 1);
	frames.resize(SearchLimits::MAX_DEPTH + SearchLimits::MAX_QUIESCENCE_DEPTH + 2);	//quiescence goes on behind the horizon
}

void SearchRecorder::begin(const BoardState& rootBoard, int searchTargetDepth, NodeId searchOrigin, unsigned searchTag,
	const std::vector<Move>& searchedRootMoves, int searchQuiescenceDepth, int searchTimeLimitMs) {
	root = rootBoard;
	depth = 1;	//the first iteration; beginIteration follows the deepening from here
	targetDepth = searchTargetDepth;
	timeLimitMs = searchTimeLimitMs;
	quiescenceDepth = searchQuiescenceDepth;
	completedNodes.clear();
	completedDepth = 0;
	deepestPly = 0;
	totalNodes = 1;
	bestMove = 0;
	bestScore = 0;
	bestMoveSoFar = 0;
	bestScoreSoFar = 0;
	origin = searchOrigin;
	tag = searchTag;
	rootMoves = searchedRootMoves;
	startTime = std::chrono::steady_clock::now();
	startTree();
	publish(false);	//the window shows the new search right away
}

void SearchRecorder::startTree() {
	nodes.clear();
	nodes.reserve(NODE_BUDGET + 1);	//no-op once the buffer has the room (it swaps with completedNodes)
	truncated = false;
	++searchId;

	SearchTreeNode rootNode;
	rootNode.alpha = SearchLimits::MINUS_INFINITY;
	rootNode.beta = SearchLimits::PLUS_INFINITY;
	nodes.push_back(rootNode);
	top = 0;
	frames[0] = {};
	frames[0].node = 0;
}

void SearchRecorder::finishRoot(EvalValue score) {
	SearchTreeNode& rootNode = nodes.front();
	rootNode.score = score;
	rootNode.subtreeNodes = frames[0].subtreeNodes;
	rootNode.searchedChildren = frames[0].searchedChildren;
	rootNode.finished = true;
	recordLine(frames[0]);
}

void SearchRecorder::beginIteration(int iterationDepth) {
	if (top != 0) {
		return;	//only between two searches of the root
	}
	if (nodes.size() > 1) {	//the iteration before is complete: keep it aside, the next one gets a fresh tree
		finishRoot(bestScoreSoFar);
		completedNodes.swap(nodes);
		completedDepth = depth;
		completedTruncated = truncated;
		startTree();
	}
	depth = iterationDepth;
	publish(false);
}

void SearchRecorder::finish(const SearchResult& result) {
	bestMove = result.bestMove;
	bestScore = result.evaluation;
	bestMoveSoFar = result.bestMove;
	bestScoreSoFar = result.evaluation;
	cutShort = false;
	if (top >= 0) {
		cutShort = top > 0;	//stopped: the nodes on the way down never got their leaveNode
		finishRoot(result.evaluation);
		if (cutShort) {
			dropUnfinishedNodes();
		}
	}
	//stopped before this tree had a result: the answer comes from an earlier iteration
	cutShort = cutShort || result.calculatedDepth < depth;
	//stopped before the last iteration had anything to say: its complete predecessor is the result
	if (result.calculatedDepth < depth && !completedNodes.empty()) {
		nodes.swap(completedNodes);
		depth = completedDepth;
		nodes.front().score = result.evaluation;
		truncated = completedTruncated;
		cutShort = false;
		++searchId;
	}
	completedNodes.clear();
	top = -1;
	publish(true);
}

void SearchRecorder::dropUnfinishedNodes() {
	//parents come before their children: one pass, every node knows by then whether its parent stays
	std::vector<std::int32_t> newIndex(nodes.size(), -1);
	std::size_t kept = 0;
	for (std::size_t index = 0; index < nodes.size(); ++index) {
		SearchTreeNode node = nodes[index];
		if (index > 0) {
			const std::int32_t parent = newIndex[static_cast<std::size_t>(node.parent)];
			if (!node.finished || parent < 0) {
				continue;
			}
			node.parent = parent;
		}
		newIndex[index] = static_cast<std::int32_t>(kept);
		nodes[kept++] = node;
	}
	nodes.resize(kept);
	std::uint16_t rootChildren = 0;
	for (std::size_t index = 1; index < nodes.size(); ++index) {
		rootChildren += nodes[index].parent == 0;
	}
	nodes.front().searchedChildren = std::max(rootChildren, nodes.front().searchedChildren > 0
		? static_cast<std::uint16_t>(nodes.front().searchedChildren - 1) : std::uint16_t{0});	//the cut-off one doesn't count
}

void SearchRecorder::enterNode(Move move, const SearchInfo& childInfo) {
	++totalNodes;
	Frame& parent = frames[static_cast<std::size_t>(top)];
	++parent.searchedChildren;
	const auto order = static_cast<std::uint16_t>(parent.searchedChildren - 1);
	const int ply = top + 1;
	deepestPly = std::max(deepestPly, ply);

	std::int32_t index = -1;
	//quiescence nodes (behind the horizon) don't eat the budget: only their best lines get recorded, see recordLine()
	if (parent.node >= 0 && ply <= depth) {
		if (ply <= ALWAYS_RECORDED_PLY || nodes.size() < NODE_BUDGET) {
			SearchTreeNode node;
			node.parent = parent.node;
			node.move = move;
			node.alpha = childInfo.minGuaranteedScore;
			node.beta = childInfo.mostAllowedScore;
			node.order = order;
			node.ply = static_cast<std::uint8_t>(std::min(ply, 255));
			nodes.push_back(node);
			index = static_cast<std::int32_t>(nodes.size() - 1);
		} else {
			truncated = true;
		}
	}

	Frame& frame = frames[static_cast<std::size_t>(++top)];
	frame.node = index;
	frame.move = move;
	frame.alpha = childInfo.minGuaranteedScore;
	frame.beta = childInfo.mostAllowedScore;
	frame.subtreeNodes = 1;
	frame.searchedChildren = 0;
	frame.order = order;
	frame.lineLength = 0;

	if (snapshotRequested.load(std::memory_order_relaxed)) {
		publish(false);
	}
}

void SearchRecorder::leaveNode(EvalValue score) {
	Frame& frame = frames[static_cast<std::size_t>(top)];
	Frame& parent = frames[static_cast<std::size_t>(top - 1)];

	SearchTreeNode result;
	result.move = frame.move;
	result.alpha = frame.alpha;
	result.beta = frame.beta;
	result.score = score;
	result.subtreeNodes = frame.subtreeNodes;
	result.searchedChildren = frame.searchedChildren;
	result.order = frame.order;
	result.ply = static_cast<std::uint8_t>(std::min(top, 255));
	result.finished = true;

	if (frame.node >= 0) {
		result.parent = nodes[static_cast<std::size_t>(frame.node)].parent;
		nodes[static_cast<std::size_t>(frame.node)] = result;
		recordLine(frame);
	}

	//better than the parent's alpha (-beta from here): the parent's best continuation goes through this move now
	if (score > -frame.beta) {
		const int length = std::min(frame.lineLength, MAX_LINE - 1);
		parent.line[0] = {result, frame.node};
		std::copy_n(frame.line.begin(), length, parent.line.begin() + 1);
		parent.lineLength = length + 1;
	}

	if (top == 1 && score > -frame.beta) {	//a new best root move
		bestMoveSoFar = frame.move;
		bestScoreSoFar = score;
	}

	parent.subtreeNodes += frame.subtreeNodes;
	--top;
}

void SearchRecorder::recordLine(Frame& frame) {
	std::int32_t parent = frame.node;
	for (int index = 0; index < frame.lineLength; ++index) {
		LineEntry& entry = frame.line[static_cast<std::size_t>(index)];
		if (entry.recorded < 0) {
			entry.node.parent = parent;
			nodes.push_back(entry.node);
			entry.recorded = static_cast<std::int32_t>(nodes.size() - 1);
		}
		parent = entry.recorded;
	}
}

void SearchRecorder::requestSnapshot() {
	snapshotRequested.store(true, std::memory_order_relaxed);
}

std::shared_ptr<const SearchSnapshot> SearchRecorder::takeSnapshot(std::uint64_t newerThan) const {
	const std::lock_guard lock(snapshotMutex);
	return snapshot && snapshot->generation > newerThan ? snapshot : nullptr;
}

//engine thread: copies the recording, the nodes still being searched get their counts so far
void SearchRecorder::publish(bool finished) {
	snapshotRequested.store(false, std::memory_order_relaxed);

	auto copy = std::make_shared<SearchSnapshot>();
	copy->searchId = searchId;
	copy->generation = ++generation;
	copy->origin = origin;
	copy->tag = tag;
	copy->root = root;
	copy->depth = depth;
	copy->targetDepth = targetDepth;
	copy->timeLimitMs = timeLimitMs;
	copy->quiescenceDepth = quiescenceDepth;
	copy->rootMoves = rootMoves;
	copy->nodes = nodes;
	for (int ply = 0; ply <= top; ++ply) {
		const Frame& frame = frames[static_cast<std::size_t>(ply)];
		if (frame.node < 0) {
			break;
		}
		SearchTreeNode& node = copy->nodes[static_cast<std::size_t>(frame.node)];
		node.subtreeNodes = frame.subtreeNodes;
		node.searchedChildren = frame.searchedChildren;
		copy->currentPath.push_back(frame.node);
	}
	copy->currentPly = std::max(top, 0);
	copy->deepestPly = deepestPly;
	copy->totalNodes = totalNodes;
	copy->seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();
	copy->finished = finished;
	copy->truncated = truncated;
	copy->cutShort = finished && cutShort;
	copy->bestMove = bestMove;
	copy->bestScore = bestScore;
	copy->bestMoveSoFar = bestMoveSoFar;
	copy->bestScoreSoFar = bestScoreSoFar;

	const std::lock_guard lock(snapshotMutex);
	snapshot = std::move(copy);
}
