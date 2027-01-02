#ChessUtil: used by the GUI, Flight School and the tools below
add_library(ChessUtil STATIC
    notation/Fen.hpp            notation/Fen.cpp
    notation/MoveNotation.hpp   notation/MoveNotation.cpp
    pgn/PgnWriter.hpp           pgn/PgnWriter.cpp
    pgn/PgnReader.hpp           pgn/PgnReader.cpp
)

target_include_directories(ChessUtil PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/notation
    ${CMAKE_CURRENT_SOURCE_DIR}/pgn
)

target_link_libraries(ChessUtil PUBLIC ChessCore)

#command line tools
find_package(Threads REQUIRED)

add_executable(rhea_cli rhea_cli/RheaCli.cpp)
target_link_libraries(rhea_cli PRIVATE ChessUtil ChessEngine)

add_executable(game_timer game_timer/GameTimer.cpp)
target_link_libraries(game_timer PRIVATE ChessUtil ChessEngine)

add_executable(position_extractor position_extractor/PositionExtractor.cpp)
target_link_libraries(position_extractor PRIVATE ChessUtil ChessEngine Threads::Threads)
