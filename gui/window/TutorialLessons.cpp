#include "TutorialOverlay.hpp"

#include <QObject>

//the tutorial, in order: each lesson switches to its view, leaves its target undimmed and shows its text next to it
//
//	text		markdown (headings, **bold**, *italic*, lists, [links](https://...)); empty: only the buttons are shown
//				{key:ACTION} shows the action's current key as a key cap (ACTION as in KeyAction, e.g. {key:MOVE_TREE})
//				{wip} shows an orange "under construction" tag
//	view		ANALYSIS or PLAY, switched to before the lesson shows
//	target		which part stays clear, see TutorialTarget; the drawer, the eval sidebar and the game list are opened for
//				their lessons, sidebar parts are scrolled into view
//	customArea	with target CUSTOM: the clear area in fractions of the window, e.g. {0.5, 0.0, 0.5, 0.25} is the top right quarter
//	padding		grows the clear area around the target on each side (left, top, right, bottom), negative values shrink it
//
//the order follows a chess.com habit: play a game, then review it; only what differs from chess.com gets a lesson
//
//changing anything here does not show the tutorial again by itself; for that, the text in the marker file
//(MARKER_TEXT in TutorialOverlay.cpp) has to change, or the file has to be deleted
std::vector<TutorialLesson> buildTutorialLessons() {
	return {
		//welcome
		{
			.text = QObject::tr(
				"### Greetings!\n"
				"This is **Rhea**, an engine you can play and analyse games with.\n"
				"\n"
				"If you know chess.com *Game Review*, this tour only shows what's different."),
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::NONE,
		},

		//--- play: the game

		//engine settings: depth is the engine's strength, there's no bot list
		{
			.text = QObject::tr(
				"### Strength\n"
				"For now, **search depth** is the only way to set the engine's strength.\n"
				"\n"
				"Taking too long? Limit its thinking *Time*, or press *Move now*. *Captures after that* lets it play out trades a few half-moves further, so it doesn't stop in the middle of one."),
			.view = ViewMode::PLAY,
			.target = TutorialTarget::ENGINE_SETTINGS,
			.padding = {10, 10, 10, 10},
		},

		//new game: pick a side; finished games end in a card that leads to the analysis
		{
			.text = QObject::tr(
				"### New game\n"
				"Start a game against the engine here and pick your colour."),
			.view = ViewMode::PLAY,
			.target = TutorialTarget::NEW_GAME_BUTTON,
		},

		//play / analysis switch: one board and one game in both views
		{
			.text = QObject::tr(
				"### Analysis\n"
				"Press {key:SWITCH_MODE} or click the pill to switch to your engine-assisted playground.\n"
				"\n"
				"It's the **same board and the same game**, so your game is already there. Expect more here in the future."),
			.view = ViewMode::PLAY,
			.target = TutorialTarget::MODE_SWITCH,
		},

		//--- analysis: the review

		//saved games: finished games land here, stars, PGN import (chess.com games)
		{
			.text = QObject::tr(
				"### Saved games\n"
				"Your finished games land here automatically. *Import PGN* brings in games from other sites: PGN is the standard game format that every major chess site offers.\n"
				"\n"
				"Show or hide this list with {key:GAME_LIST}."),
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::GAME_LIST,
		},

		//the overall score: a plain number from white's view, no bar
		{
			.text = QObject::tr(
				"### Evaluation\n"
				"The position's score. Pretty straightforward, innit?"),
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::SCORE_CARD,
		},

		//"Why": the score split into criteria
		{
			.text = QObject::tr(
				"### Why {wip}\n"
				"General positional insights about the score."),
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::CRITERIA_CARD,
		},

		//display: board control tint, its strength, the engine's arrow
		{
			.text = QObject::tr(
				"### Board control\n"
				"Tint the board to see **who controls which area**, and how that is about to shift down the engine's best line."),
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::DISPLAY_SETTINGS,
		},

		//engine: the analysis has its own depth/time, separate from play
		{
			.text = QObject::tr(
				"### Analysis depth\n"
				"Analysis has its own depth, separate from Play."),
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::ANALYSIS_ENGINE,
		},

		//"Positional insights": the strongest principles for and against, and what a move changes
		{
			.text = QObject::tr(
				"### Positional insights\n"
				"The principles that help and hurt you most right now, and what the last move or an arrow you draw **changes**.\n"
				"\n"
				"Click one to open it, then hover over its parts to see on the board what they are about."),
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::INSIGHTS_CARD,
		},

		//M for the move tree: it takes over the mouse when open, so this one is text only
		{
			.text = QObject::tr(
				"### Move tree\n"
				"Press and hold {key:MOVE_TREE} to open the move tree.\n"
				"\n"
				"The cursor disappears: move the mouse to pan around the game graph, and **let go to jump** to the move in the middle. {key:TREE_BACK} {key:TREE_FORWARD} step through the moves."),
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::NONE,
		},

		//content drawer with the principles
		//TODO: once the principles are rebuilt, the text for later (and bump MARKER_TEXT so everyone sees it):
		//	### Principles / All the chess principles the engine can use. Open this drawer with {key:PRINCIPLE_DRAWER}. /
		//	Set the *Target Elo* slider to **your chess.com rapid rating**, or switch single principles on and off.
		{
			.text = QObject::tr(
				"### Principles {wip}\n"
				"Rhea's principles are being rebuilt from the ground up right now. They'll be back, and better than before."),
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::PRINCIPLE_DRAWER,
			.padding = {0, 0, 0, 0},
		},

		//goodbye: where to find the tutorial again, the Keys menu, A hides the sidebar, W the search window
		{
			.text = QObject::tr(
				"### That's all for now!\n"
				"- The toolbar at the top has more options\n"
				"- {key:TOGGLE_SIDEBAR} hides the sidebar\n"
				"- {key:FOCUS_MODE} in Play enters focus mode\n"
				"- {key:SEARCH_WINDOW} lets you watch the engine think in real time"),
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::TUTORIAL_BUTTON,
		},
	};
}
