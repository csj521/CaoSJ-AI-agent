set(SOURCES
    main.cpp
    app/Application.cpp
    ui/MainWindow.cpp
    ui/TerminalWidget.cpp
    ui/SessionTabWidget.cpp
    ui/InstallerDialog.cpp
    ui/SettingsDialog.cpp
    ui/InputLineEdit.cpp
    ui/InputPanel.cpp
    core/TerminalProcess.cpp
    core/AnsiParser.cpp
    core/SessionManager.cpp
    core/InstallManager.cpp
    core/SettingsManager.cpp
    core/ThemeManager.cpp
    core/PlatformUtils.cpp
    models/SettingsModel.cpp
)

set(HEADERS
    app/Application.h
    ui/MainWindow.h
    ui/TerminalWidget.h
    ui/SessionTabWidget.h
    ui/InstallerDialog.h
    ui/SettingsDialog.h
    ui/InputLineEdit.h
    ui/InputPanel.h
    core/TerminalProcess.h
    core/AnsiParser.h
    core/SessionManager.h
    core/SessionInfo.h
    core/InstallManager.h
    core/SettingsManager.h
    core/ThemeManager.h
    core/PlatformUtils.h
    models/SettingsModel.h
)

qt_add_executable(CaosjAI WIN32 ${SOURCES} ${HEADERS}
    ${CMAKE_SOURCE_DIR}/resources/resources.qrc
    ${CMAKE_SOURCE_DIR}/resources/app.rc
)

target_include_directories(CaosjAI PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(CaosjAI PRIVATE
    Qt6::Core Qt6::Widgets Qt6::Network Qt6::Core5Compat
)

if(WIN32)
    target_link_libraries(CaosjAI PRIVATE kernel32 user32)
endif()

set_target_properties(CaosjAI PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

qt_generate_deploy_app_script(
    TARGET CaosjAI
    OUTPUT_SCRIPT deploy_script
)
install(SCRIPT ${deploy_script})
