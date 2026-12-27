qt_add_library(ChessGui STATIC
    #common
    common/GuiTypes.hpp
    common/MoveBits.hpp
    common/Theme.hpp                        common/Theme.cpp
    common/KeyBindings.hpp                  common/KeyBindings.cpp
    common/Doorman.hpp                      common/Doorman.cpp
    #board
    board/BoardWidget.hpp                   board/BoardWidget.cpp
    board/TreeLayout.hpp
    board/MoveTreeOverlay.hpp               board/MoveTreeOverlay.cpp
    board/ControlField.hpp                  board/ControlField.cpp
    #analysis
    analysis/PrincipleDrawer.hpp            analysis/PrincipleDrawer.cpp
    analysis/EvalScoreWidget.hpp            analysis/EvalScoreWidget.cpp
    analysis/EvalCriteriaWidget.hpp         analysis/EvalCriteriaWidget.cpp
    analysis/PositionalInsightsWidget.hpp   analysis/PositionalInsightsWidget.cpp
    analysis/AnalysisSidebar.hpp            analysis/AnalysisSidebar.cpp
    #search
    search/SearchRecorder.hpp               search/SearchRecorder.cpp
    search/SearchTreeModel.hpp              search/SearchTreeModel.cpp
    search/SearchTreeView.hpp               search/SearchTreeView.cpp
    search/SearchWindow.hpp                 search/SearchWindow.cpp
    search/SearchStatusLine.hpp             search/SearchStatusLine.cpp
    search/SearchSettingsWidget.hpp         search/SearchSettingsWidget.cpp
    #play
    play/PlayView.hpp                       play/PlayView.cpp
    play/PlayGameOverlay.hpp                play/PlayGameOverlay.cpp
    #games
    games/GameLibrary.hpp                   games/GameLibrary.cpp
    games/GameListSidebar.hpp               games/GameListSidebar.cpp
    #window
    window/ToolBarWidget.hpp                window/ToolBarWidget.cpp
    window/PillSwitch.hpp                   window/PillSwitch.cpp
    window/ModeSwitch.hpp                   window/ModeSwitch.cpp
    window/TutorialOverlay.hpp              window/TutorialOverlay.cpp
    window/TutorialLessons.cpp
    window/MainWindow.hpp                   window/MainWindow.cpp
    window/FlightSchoolDialog.hpp           window/FlightSchoolDialog.cpp
    window/FenDialog.hpp                    window/FenDialog.cpp
)

#every folder is an include directory, so headers are included by name alone ("BoardWidget.hpp")
target_include_directories(ChessGui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/common
    ${CMAKE_CURRENT_SOURCE_DIR}/board
    ${CMAKE_CURRENT_SOURCE_DIR}/analysis
    ${CMAKE_CURRENT_SOURCE_DIR}/search
    ${CMAKE_CURRENT_SOURCE_DIR}/play
    ${CMAKE_CURRENT_SOURCE_DIR}/games
    ${CMAKE_CURRENT_SOURCE_DIR}/window
)

target_link_libraries(ChessGui PUBLIC
    ChessCore
    ChessUtil
    ChessEngine
    ChessFlightSchool
    Qt::Core
    Qt::Widgets
)
