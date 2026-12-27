#ifndef INCLUDED__CHESS_ENGINE__PRINCIPLE_FUNCTINOS_HPP
#define INCLUDED__CHESS_ENGINE__PRINCIPLE_FUNCTINOS_HPP

#include "EngineTypes.hpp"

namespace principles {
	//DevelopmentPrinciples.cpp
	PrincipleResult developKnightsBeforeBishops(const ComponentResults& components);
	PrincipleResult dontMoveSamePieceTwice(const ComponentResults& components);
	PrincipleResult noEarlyQueenMoves(const ComponentResults& components);
	PrincipleResult castleOftenEarly(const ComponentResults& components);
	PrincipleResult centralizeRooks(const ComponentResults& components);
	PrincipleResult unpinKnightsWithBishops(const ComponentResults& components);
	PrincipleResult fianchettoSquares(const ComponentResults& components);

	//CenterPrinciples.cpp
	PrincipleResult contestTheCenter(const ComponentResults& components);
	PrincipleResult kickOutPieces(const ComponentResults& components);
	PrincipleResult takePawnSpace(const ComponentResults& components);
	PrincipleResult cAndDPawnsTogether(const ComponentResults& components);

	//PawnStructurePrinciples.cpp
	PrincipleResult strongPawnChains(const ComponentResults& components);
	PrincipleResult avoidUninfluentialDoubledPawns(const ComponentResults& components);
	PrincipleResult allowInfluentialDoubledPawns(const ComponentResults& components);
	PrincipleResult pawnBreaks(const ComponentResults& components);
	PrincipleResult attackBackwardsPawns(const ComponentResults& components);
	PrincipleResult blockIsolatedPawns(const ComponentResults& components);
	PrincipleResult keepKingFilesClosed(const ComponentResults& components);
	PrincipleResult createKingLuft(const ComponentResults& components);

	//PieceActivityPrinciples.cpp
	PrincipleResult outpostSquares(const ComponentResults& components);
	PrincipleResult knightReroutes(const ComponentResults& components);
	PrincipleResult bishopQueenBatteries(const ComponentResults& components);
	PrincipleResult createPins(const ComponentResults& components);
	PrincipleResult rooksOnOpenFiles(const ComponentResults& components);
	PrincipleResult rooksOnSemiOpenFiles(const ComponentResults& components);

	//AttackPrinciples.cpp
	PrincipleResult createThreats(const ComponentResults& components);
	PrincipleResult tempoWinningMoves(const ComponentResults& components);
	PrincipleResult ruleOfPlusTwo(const ComponentResults& components);
	PrincipleResult keepAttackers(const ComponentResults& components);
	PrincipleResult coordinateAttackers(const ComponentResults& components);
	PrincipleResult lockDownCenter(const ComponentResults& components);
	PrincipleResult openUpCenter(const ComponentResults& components);
	PrincipleResult rookLifts(const ComponentResults& components);
	PrincipleResult fAndHPawnStorms(const ComponentResults& components);

	//EndgamePrinciples.cpp
	PrincipleResult tradeWhenUpMaterial(const ComponentResults& components);
	PrincipleResult activateKingWithoutQueens(const ComponentResults& components);
	PrincipleResult kingOffBackRank(const ComponentResults& components);
	PrincipleResult createPassedPawns(const ComponentResults& components);
	PrincipleResult pushPassedPawns(const ComponentResults& components);
	PrincipleResult rooksBehindPassedPawns(const ComponentResults& components);
	PrincipleResult blockadeSquares(const ComponentResults& components);
	PrincipleResult bishopBlockadeSquares(const ComponentResults& components);
	PrincipleResult pushBadBishopPawns(const ComponentResults& components);
}

#endif //!INCLUDED__CHESS_ENGINE__PRINCIPLE_FUNCTINOS_HPP
