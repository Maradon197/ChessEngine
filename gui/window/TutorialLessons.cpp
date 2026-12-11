#include "TutorialOverlay.hpp"

#include <QObject>

//the tutorial, in order: each lesson switches to its view, leaves its target undimmed and shows its text next to it
//
//	text		markdown (headings, **bold**, *italic*, lists, [links](https://...)); empty: only the buttons are shown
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
		//welcome: an example of a finished lesson
		{
			.text = QObject::tr(
				"### Welcome!\n"
				"This is a short tour through the app. It takes about a minute.\n\n"
				"Click **Next** to go on, or **Skip** if you'd rather explore on your own."),
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::NONE,
		},

		//--- play: the game

		//engine settings: depth is the engine's strength, there's no bot list
		{
			.text = {},	//TODO
			.view = ViewMode::PLAY,
			.target = TutorialTarget::ENGINE_SETTINGS,
			.padding = {10, 10, 10, 10},
		},

		//new game: pick a side; finished games end in a card that leads to the analysis
		{
			.text = {},	//TODO
			.view = ViewMode::PLAY,
			.target = TutorialTarget::NEW_GAME_BUTTON,
		},

		//play / analysis switch: one board and one game in both views
		{
			.text = {},	//TODO
			.view = ViewMode::PLAY,
			.target = TutorialTarget::MODE_SWITCH,
		},

		//--- analysis: the review

		//saved games: finished games land here, stars, PGN import (chess.com games)
		{
			.text = {},	//TODO
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::GAME_LIST,
		},

		//the overall score: a plain number from white's view, no bar
		{
			.text = {},	//TODO
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::SCORE_CARD,
		},

		//"Why": the score split into criteria
		{
			.text = {},	//TODO
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::CRITERIA_CARD,
		},

		//display: board control tint, its strength, the engine's arrow
		{
			.text = {},	//TODO
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::DISPLAY_SETTINGS,
		},

		//engine: the analysis has its own depth/time, separate from play
		{
			.text = {},	//TODO
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::ANALYSIS_ENGINE,
		},

		//"Why this move": principles for and against the arrow's move
		{
			.text = {},	//TODO
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::EXPLANATION_CARD,
		},

		//M for the move tree: it takes over the mouse when open, so this one is text only
		{
			.text = {},	//TODO
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::NONE,
		},

		//content drawer with the principles
		//TODO: replace the note once the principles are rebuilt (and bump MARKER_TEXT so everyone sees it)
		{
			.text = QObject::tr(
				"### Principles: under construction\n"
				"Rhea's principles are being rebuilt from the ground up right now, so this drawer and the "
				"*Why this move* card have little to say for the moment.\n\n"
				"They'll be back, and better than before."),
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::PRINCIPLE_DRAWER,
			.padding = {0, 0, 0, 0},
		},

		//goodbye: where to find the tutorial again, the Keys menu, A hides the sidebar, W the search window
		{
			.text = {},	//TODO
			.view = ViewMode::ANALYSIS,
			.target = TutorialTarget::TUTORIAL_BUTTON,
		},
	};
}
