add_library(ChessEngine STATIC
    EngineTypes.hpp
    RheaVersion.hpp
    eval/Evaluator.hpp                              eval/Evaluator.cpp
    eval/TunedWeights.hpp
    eval/PairTerms.hpp
    eval/principles/PrincipleFunctions.hpp
    eval/principles/PrincipleRegistry.hpp           eval/principles/PrincipleRegistry.cpp
    eval/principles/DevelopmentPrinciples.cpp
    eval/principles/CenterPrinciples.cpp
    eval/principles/PawnStructurePrinciples.cpp
    eval/principles/PieceActivityPrinciples.cpp
    eval/principles/AttackPrinciples.cpp
    eval/principles/EndgamePrinciples.cpp
    eval/components/ComponentFunctions.hpp
    eval/components/AllRawValues.hpp                eval/components/AllRawValues.cpp
    eval/components/ComponentRegistry.hpp           eval/components/ComponentRegistry.cpp
    eval/components/KingComponents.cpp
    eval/components/DevelopmentComponents.cpp
    eval/components/InitiativeComponents.cpp
    eval/components/SpaceComponents.cpp
    eval/components/PawnComponents.cpp
    eval/components/KnightComponents.cpp
    eval/components/BishopComponents.cpp
    eval/components/RookComponents.cpp
    eval/components/GeometryComponents.cpp
    eval/components/MiscComponents.cpp
    search/Searcher.hpp                             search/Searcher.cpp
    search/TranspositionTable.cpp                   search/TranspositionTable.hpp
    search/SearchObserver.hpp
 "search/Searcher.cpp" "search/TranspositionTable.cpp")

target_include_directories(ChessEngine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/eval
    ${CMAKE_CURRENT_SOURCE_DIR}/eval/principles
    ${CMAKE_CURRENT_SOURCE_DIR}/eval/components
    ${CMAKE_CURRENT_SOURCE_DIR}/search
)

target_link_libraries(ChessEngine PUBLIC ChessCore)
