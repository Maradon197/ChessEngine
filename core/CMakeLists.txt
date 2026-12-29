add_library(ChessCore STATIC
    types/DataTypes.hpp
    types/Bitboard.hpp
    attacks/AttackTables.hpp                attacks/AttackTables.cpp
    attacks/MagicBitboards.hpp              attacks/MagicBitboards.cpp
    attacks/AttackDetector.hpp              attacks/AttackDetector.cpp
    board/BoardState.hpp                    board/BoardState.cpp
    board/Zobrist.hpp                       board/Zobrist.cpp
    movegen/PseudoLegalMoveGenerator.hpp    movegen/PseudoLegalMoveGenerator.cpp
    movegen/LegalMoveGenerator.hpp          movegen/LegalMoveGenerator.cpp
    io/IOHandler.hpp                        io/IOHandler.cpp
)

target_include_directories(ChessCore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/types
    ${CMAKE_CURRENT_SOURCE_DIR}/attacks
    ${CMAKE_CURRENT_SOURCE_DIR}/board
    ${CMAKE_CURRENT_SOURCE_DIR}/movegen
    ${CMAKE_CURRENT_SOURCE_DIR}/io
)
