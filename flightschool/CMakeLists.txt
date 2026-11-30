#Flight School: Rhea's test suite, a library (used by the GUI's launcher) and a command line runner
add_library(ChessFlightSchool STATIC
    FlightSchool.hpp        FlightSchool.cpp
    Results.hpp
    Internal.hpp            Internal.cpp
    Fen.hpp                 Fen.cpp
    Positions.hpp           Positions.cpp
    Report.hpp              Report.cpp
    checks/MoveGenChecks.cpp
    checks/RulesChecks.cpp
    checks/EvalChecks.cpp
    checks/SearchChecks.cpp
    checks/TacticsChecks.cpp
)

target_include_directories(ChessFlightSchool PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ChessFlightSchool PUBLIC ChessCore ChessEngine ChessUtil)

add_executable(flightschool main.cpp)
target_link_libraries(flightschool PRIVATE ChessFlightSchool)

if(MSVC)
    target_compile_options(ChessFlightSchool PRIVATE /W4)
else()
    target_compile_options(ChessFlightSchool PRIVATE -Wall -Wextra)
endif()
