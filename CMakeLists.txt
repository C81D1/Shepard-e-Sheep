cmake_minimum_required(VERSION 3.21)

project(eSheepShepard VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick Sql Test)

qt_standard_project_setup()

enable_testing()

# Core modules. The app and the tests both link this library.
add_library(eSheepCore STATIC
    src/core/BackgroundService.cpp
    src/core/BackgroundService.h
    src/core/FileWorker.cpp
    src/core/FileWorker.h
    src/core/Handoff.cpp
    src/core/Handoff.h
    src/core/HandoffDocs.cpp
    src/core/HandoffDocs.h
    src/core/HelpOptions.cpp
    src/core/HelpOptions.h
    src/core/KiroRunner.cpp
    src/core/KiroRunner.h
    src/core/UiSettings.cpp
    src/core/UiSettings.h
    src/core/ViewModels.cpp
    src/core/ViewModels.h
    src/filesystem/DuplicateDetector.cpp
    src/filesystem/DuplicateDetector.h
    src/filesystem/FileOrganizer.cpp
    src/filesystem/FileOrganizer.h
    src/filesystem/FileScanner.cpp
    src/filesystem/FileScanner.h
    src/intelligence/DecisionEngine.cpp
    src/intelligence/DecisionEngine.h
    src/intelligence/LearningGraph.cpp
    src/intelligence/LearningGraph.h
    src/intelligence/PatternLearner.cpp
    src/intelligence/PatternLearner.h
    src/intelligence/PreferenceEngine.cpp
    src/intelligence/PreferenceEngine.h
    src/intelligence/RuleImport.cpp
    src/intelligence/RuleImport.h
    src/memory/Database.cpp
    src/memory/Database.h
    src/security/PermissionPolicy.cpp
    src/security/PermissionPolicy.h
    src/security/SecurityMonitor.cpp
    src/security/SecurityMonitor.h
    src/system/SystemMonitor.cpp
    src/system/SystemMonitor.h
)
target_include_directories(eSheepCore PUBLIC src)
target_link_libraries(eSheepCore PUBLIC Qt6::Core Qt6::Sql)
target_compile_options(eSheepCore PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

qt_add_executable(eSheepShepard
    src/main.cpp
    src/Backend.cpp
    src/Backend.h
    src/MusicBridge.cpp
    src/MusicBridge.h
)

qt_add_resources(eSheepShepard "ui"
    PREFIX "/"
    BASE "src/ui"
    FILES
        src/ui/Sheep.qml
        src/ui/Settings.qml
        src/ui/ActivityHistory.qml
        src/ui/Shepard.qml
        src/ui/components/qmldir
        src/ui/components/Theme.qml
        src/ui/components/SheepArt.qml
        src/ui/components/SheepCharacter.qml
        src/ui/components/MenuGlyph.qml
        src/ui/components/PetalMenu.qml
        src/ui/components/SpeechBubble.qml
        src/ui/components/PaperPanel.qml
        src/ui/components/NotebookTabs.qml
        src/ui/components/PaperButton.qml
        src/ui/components/PaperToggle.qml
        src/ui/components/StitchedSlider.qml
        src/ui/components/PaperCard.qml
        src/ui/components/HandoffView.qml
        src/ui/components/PatternRuleEditor.qml
        src/ui/components/ExpandableCard.qml
        src/ui/components/LearningMap.qml
)

target_link_libraries(eSheepShepard PRIVATE eSheepCore Qt6::Quick)

set_target_properties(eSheepShepard PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)

# Console tool that writes the Kiro handoff from a terminal. Qt Core and SQL
# only, so it needs no GUI libraries.
add_executable(eSheepHandoff src/tools/handoff_cli.cpp)
set_target_properties(eSheepHandoff PROPERTIES OUTPUT_NAME esheep-handoff)
target_compile_definitions(eSheepHandoff PRIVATE ESHEEP_VERSION="${PROJECT_VERSION}")
target_link_libraries(eSheepHandoff PRIVATE eSheepCore)

# Audio helper: listens to what the computer is playing (WASAPI loopback) and
# reports beats and tempo so the sheep can dance. Plain C++, no Qt, so it can
# also be built and tested without Qt installed (see tools/build_audio.ps1).
if(WIN32)
    add_library(eSheepBeat STATIC src/audio/BeatAnalyzer.cpp src/audio/BeatAnalyzer.h)

    add_executable(eSheepAudio
        src/audio/audio_probe.cpp
        src/audio/LoopbackCapture.cpp
        src/audio/LoopbackCapture.h
    )
    target_link_libraries(eSheepAudio PRIVATE eSheepBeat ole32 uuid)
    target_include_directories(eSheepAudio PRIVATE src/audio)
    add_dependencies(eSheepShepard eSheepAudio)

    add_executable(eSheepAudioTests tests/audio/test_analyzer.cpp)
    target_link_libraries(eSheepAudioTests PRIVATE eSheepBeat)
    target_include_directories(eSheepAudioTests PRIVATE src/audio)
    add_test(NAME audio_analyzer COMMAND eSheepAudioTests)

    install(TARGETS eSheepAudio RUNTIME DESTINATION bin)
endif()

add_subdirectory(tests)

install(TARGETS eSheepShepard
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin
)
