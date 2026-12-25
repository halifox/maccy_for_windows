cmake_minimum_required(VERSION 3.25)

set(_MACCY_VERSION_FILE "${CMAKE_CURRENT_LIST_DIR}/version.txt")
if(NOT EXISTS "${_MACCY_VERSION_FILE}")
    message(FATAL_ERROR "Missing version file: ${_MACCY_VERSION_FILE}")
endif()
file(STRINGS "${_MACCY_VERSION_FILE}" _MACCY_VERSION_FROM_FILE LIMIT_COUNT 1)
if(NOT DEFINED MACCY_VERSION OR MACCY_VERSION STREQUAL "")
    set(MACCY_VERSION "${_MACCY_VERSION_FROM_FILE}")
endif()
if(NOT MACCY_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "MACCY_VERSION must be a numeric semantic version such as 1.0.0")
endif()

project(maccy VERSION "${MACCY_VERSION}" LANGUAGES C CXX)

if(NOT WIN32)
    message(FATAL_ERROR "maccy is a Windows application.")
endif()

find_package(unofficial-sqlite3 CONFIG REQUIRED)
find_path(WTL_INCLUDE_DIR NAMES atlapp.h REQUIRED)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

option(MACCY_REQUIRE_BUNDLED_MSVC_RUNTIME "Fail if MSVC runtime DLLs cannot be bundled" OFF)

if(MSVC)
    # CMake must know the localized /showIncludes prefix so Ninja can track
    # headers when the installed Visual Studio language is not English.
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/clipboard_include_probe.h" "\n")
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/clipboard_include_probe.cpp" "#include \"clipboard_include_probe.h\"\n")
    execute_process(COMMAND "${CMAKE_CXX_COMPILER}" /nologo /showIncludes /EP /utf-8
        "${CMAKE_CURRENT_BINARY_DIR}/clipboard_include_probe.cpp"
        OUTPUT_VARIABLE _clipboard_include_output ERROR_VARIABLE _clipboard_include_error ENCODING NONE)
    string(APPEND _clipboard_include_output "${_clipboard_include_error}")
    string(REGEX MATCH "[^\r\n]*[A-Za-z]:[/\\\\][^\r\n]*clipboard_include_probe.h" _clipboard_include_line "${_clipboard_include_output}")
    if(_clipboard_include_line)
        string(REGEX REPLACE "[A-Za-z]:[/\\\\].*" "" CMAKE_CL_SHOWINCLUDES_PREFIX "${_clipboard_include_line}")
    endif()
endif()

set(MACCY_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")
set(MACCY_ASSET_DIR "${MACCY_SOURCE_DIR}/assets")
set(MACCY_APP_ICON_PNG "${MACCY_ASSET_DIR}/app/maccy.png")
set(MACCY_APP_ICON_ICO "${MACCY_ASSET_DIR}/app/maccy.ico")
set(MACCY_PROJECT_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(MACCY_PROJECT_README "${CMAKE_CURRENT_SOURCE_DIR}/README.md")
set(MACCY_PROJECT_SECURITY "${CMAKE_CURRENT_SOURCE_DIR}/SECURITY.md")
set(MACCY_PROJECT_PRIVACY "${CMAKE_CURRENT_SOURCE_DIR}/PRIVACY.md")
set(MACCY_PROJECT_CHANGELOG "${CMAKE_CURRENT_SOURCE_DIR}/CHANGELOG.md")
set(MACCY_PROJECT_CONTRIBUTING "${CMAKE_CURRENT_SOURCE_DIR}/CONTRIBUTING.md")
set(MACCY_PROJECT_CODE_OF_CONDUCT "${CMAKE_CURRENT_SOURCE_DIR}/CODE_OF_CONDUCT.md")
set(MACCY_THIRD_PARTY_INDEX "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES/README.md")
set(MACCY_THIRD_PARTY_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES/Maccy-LICENSE.txt")
set(MACCY_RESOURCE_FILE "${MACCY_SOURCE_DIR}/TrayIcon.rc")

set(MACCY_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(MACCY_VERSION_HEADER "${MACCY_GENERATED_DIR}/Version.h")
set(MACCY_VERSION_RESOURCE "${MACCY_GENERATED_DIR}/VersionInfo.rc")
configure_file(
        "${MACCY_SOURCE_DIR}/Version.h.in"
        "${MACCY_VERSION_HEADER}"
        @ONLY
)
configure_file(
        "${MACCY_SOURCE_DIR}/VersionInfo.rc.in"
        "${MACCY_VERSION_RESOURCE}"
        @ONLY
)

set(MACCY_SOURCES
        "${MACCY_SOURCE_DIR}/ApplicationController.cpp"
        "${MACCY_SOURCE_DIR}/Localization.cpp"
        "${MACCY_SOURCE_DIR}/main.cpp"
        "${MACCY_SOURCE_DIR}/MainWindow.cpp"
        "${MACCY_SOURCE_DIR}/HistoryListControls.cpp"
        "${MACCY_SOURCE_DIR}/ClipboardMonitor.cpp"
        "${MACCY_SOURCE_DIR}/ClipboardRules.cpp"
        "${MACCY_SOURCE_DIR}/PasteController.cpp"
        "${MACCY_SOURCE_DIR}/PreviewDecoder.cpp"
        "${MACCY_SOURCE_DIR}/PreviewWorker.cpp"
        "${MACCY_SOURCE_DIR}/HistoryRenderer.cpp"
        "${MACCY_SOURCE_DIR}/KeyboardHandler.cpp"
        "${MACCY_SOURCE_DIR}/Database.cpp"
        "${MACCY_SOURCE_DIR}/StorageWorker.cpp"
        "${MACCY_SOURCE_DIR}/ThumbnailWorker.cpp"
        "${MACCY_SOURCE_DIR}/PinKeys.cpp"
        "${MACCY_SOURCE_DIR}/Settings.cpp"
        "${MACCY_SOURCE_DIR}/SettingsWindow.cpp"
        "${MACCY_SOURCE_DIR}/PreviewWindow.cpp"
        "${MACCY_SOURCE_DIR}/TrayIcon.cpp"
        "${MACCY_SOURCE_DIR}/UpdateChecker.cpp"
        "${MACCY_SOURCE_DIR}/SettingsWindow.rc"
        "${MACCY_SOURCE_DIR}/MainWindow.rc"
        "${MACCY_SOURCE_DIR}/Localization.rc"
        "${MACCY_RESOURCE_FILE}"
        "${MACCY_VERSION_RESOURCE}"
)

set(MACCY_RESOURCE_ASSETS
        "${MACCY_APP_ICON_PNG}"
        "${MACCY_APP_ICON_ICO}"
        "${MACCY_ASSET_DIR}/tray/scissors_light_32.png"
        "${MACCY_ASSET_DIR}/tray/scissors_light_16.png"
        "${MACCY_ASSET_DIR}/tray/scissors_dark_32.png"
        "${MACCY_ASSET_DIR}/tray/scissors_dark_16.png"
        "${MACCY_ASSET_DIR}/tray/paperclip_light_32.png"
        "${MACCY_ASSET_DIR}/tray/paperclip_light_16.png"
        "${MACCY_ASSET_DIR}/tray/paperclip_dark_32.png"
        "${MACCY_ASSET_DIR}/tray/paperclip_dark_16.png"
        "${MACCY_ASSET_DIR}/tray/maccy_light_32.png"
        "${MACCY_ASSET_DIR}/tray/maccy_light_16.png"
        "${MACCY_ASSET_DIR}/tray/maccy_dark_32.png"
        "${MACCY_ASSET_DIR}/tray/maccy_dark_16.png"
        "${MACCY_ASSET_DIR}/tray/clipboard_light_32.png"
        "${MACCY_ASSET_DIR}/tray/clipboard_light_16.png"
        "${MACCY_ASSET_DIR}/tray/clipboard_dark_32.png"
        "${MACCY_ASSET_DIR}/tray/clipboard_dark_16.png"
)

foreach(MACCY_ASSET IN LISTS MACCY_RESOURCE_ASSETS)
    if(NOT EXISTS "${MACCY_ASSET}")
        message(FATAL_ERROR "Missing application resource: ${MACCY_ASSET}")
    endif()
endforeach()

set_source_files_properties(
        "${MACCY_RESOURCE_FILE}"
        PROPERTIES OBJECT_DEPENDS "${MACCY_RESOURCE_ASSETS}"
)

add_executable(maccy WIN32 ${MACCY_SOURCES})

target_include_directories(maccy PRIVATE
        "${MACCY_GENERATED_DIR}"
        "${MACCY_SOURCE_DIR}"
        "${WTL_INCLUDE_DIR}"
)

target_link_libraries(maccy PRIVATE
        unofficial::sqlite3::sqlite3
        winhttp
        windowsapp
        user32
        imm32
        gdi32
        shell32
        advapi32
        comdlg32
        comctl32
        dwmapi
        shcore
        windowscodecs
        ole32
)

target_compile_definitions(maccy PRIVATE UNICODE _UNICODE)

if(MSVC)
    target_compile_options(maccy PRIVATE /utf-8)
    target_link_options(maccy PRIVATE
        "/MANIFEST:EMBED"
        "/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/src/maccy.manifest"
    )
endif()

enable_testing()

add_executable(maccy_update_checker_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/UpdateCheckerTests.cpp"
        "${MACCY_SOURCE_DIR}/Localization.cpp"
        "${MACCY_SOURCE_DIR}/UpdateChecker.cpp"
        "${MACCY_SOURCE_DIR}/Localization.rc"
)
target_include_directories(maccy_update_checker_tests PRIVATE
        "${MACCY_GENERATED_DIR}"
        "${MACCY_SOURCE_DIR}"
)
target_compile_definitions(maccy_update_checker_tests PRIVATE UNICODE _UNICODE)
target_link_libraries(maccy_update_checker_tests PRIVATE
        user32
        winhttp
        windowsapp
)
if(MSVC)
    target_compile_options(maccy_update_checker_tests PRIVATE /utf-8)
endif()
add_test(NAME maccy_update_checker_tests COMMAND maccy_update_checker_tests)

add_executable(maccy_core_rules_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/CoreRulesTests.cpp"
        "${MACCY_SOURCE_DIR}/ClipboardRules.cpp"
        "${MACCY_SOURCE_DIR}/PinKeys.cpp"
)
target_include_directories(maccy_core_rules_tests PRIVATE
        "${MACCY_GENERATED_DIR}"
        "${MACCY_SOURCE_DIR}"
)
target_compile_definitions(maccy_core_rules_tests PRIVATE UNICODE _UNICODE)
target_link_libraries(maccy_core_rules_tests PRIVATE
        unofficial::sqlite3::sqlite3
        user32
        shell32
)
if(MSVC)
    target_compile_options(maccy_core_rules_tests PRIVATE /utf-8)
endif()
add_test(NAME maccy_core_rules_tests COMMAND maccy_core_rules_tests)

add_executable(maccy_file_history_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/FileHistoryTests.cpp"
        "${MACCY_SOURCE_DIR}/ClipboardRules.cpp"
        "${MACCY_SOURCE_DIR}/Database.cpp"
        "${MACCY_SOURCE_DIR}/HistoryRenderer.cpp"
        "${MACCY_SOURCE_DIR}/Localization.cpp"
        "${MACCY_SOURCE_DIR}/Localization.rc"
        "${MACCY_SOURCE_DIR}/PreviewDecoder.cpp"
)
target_include_directories(maccy_file_history_tests PRIVATE
        "${MACCY_GENERATED_DIR}" "${MACCY_SOURCE_DIR}" "${WTL_INCLUDE_DIR}")
target_compile_definitions(maccy_file_history_tests PRIVATE UNICODE _UNICODE)
target_link_libraries(maccy_file_history_tests PRIVATE
        unofficial::sqlite3::sqlite3 user32 gdi32 shell32 windowscodecs ole32)
if(MSVC)
    target_compile_options(maccy_file_history_tests PRIVATE /utf-8)
endif()
add_test(NAME maccy_file_history_tests COMMAND maccy_file_history_tests)

add_executable(maccy_storage_worker_tests
        tests/StorageWorkerTests.cpp
        src/ClipboardRules.cpp
        src/Database.cpp
        src/Localization.cpp
        src/Localization.rc
        src/Settings.cpp
        src/StorageWorker.cpp
)
target_include_directories(maccy_storage_worker_tests PRIVATE "${MACCY_GENERATED_DIR}" "${MACCY_SOURCE_DIR}")
target_compile_definitions(maccy_storage_worker_tests PRIVATE UNICODE _UNICODE)
target_link_libraries(maccy_storage_worker_tests PRIVATE unofficial::sqlite3::sqlite3 user32 shell32)
if(MSVC)
    target_compile_options(maccy_storage_worker_tests PRIVATE /utf-8)
endif()
add_test(NAME maccy_storage_worker_tests COMMAND maccy_storage_worker_tests)
set_tests_properties(maccy_storage_worker_tests PROPERTIES TIMEOUT 30)

add_executable(maccy_search_benchmark EXCLUDE_FROM_ALL
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/SearchBenchmark.cpp"
        "${MACCY_SOURCE_DIR}/ClipboardRules.cpp"
        "${MACCY_SOURCE_DIR}/Database.cpp"
)
target_include_directories(maccy_search_benchmark PRIVATE
        "${MACCY_GENERATED_DIR}" "${MACCY_SOURCE_DIR}")
target_compile_definitions(maccy_search_benchmark PRIVATE UNICODE _UNICODE)
target_link_libraries(maccy_search_benchmark PRIVATE unofficial::sqlite3::sqlite3 user32)
if(MSVC)
    target_compile_options(maccy_search_benchmark PRIVATE /utf-8)
endif()

include(GNUInstallDirs)

install(TARGETS maccy
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

install(FILES
        "${MACCY_PROJECT_LICENSE}"
        "${MACCY_PROJECT_README}"
        "${MACCY_PROJECT_SECURITY}"
        "${MACCY_PROJECT_PRIVACY}"
        "${MACCY_PROJECT_CHANGELOG}"
        "${MACCY_PROJECT_CONTRIBUTING}"
        "${MACCY_PROJECT_CODE_OF_CONDUCT}"
        DESTINATION "."
)

install(FILES
        "${MACCY_THIRD_PARTY_INDEX}"
        "${MACCY_THIRD_PARTY_LICENSE}"
        DESTINATION "THIRD_PARTY_NOTICES"
)

set(MACCY_VCPKG_SHARE_DIR "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share")
foreach(MACCY_VCPKG_LICENSE_PORT IN ITEMS sqlite3 wtl)
    install(FILES "${MACCY_VCPKG_SHARE_DIR}/${MACCY_VCPKG_LICENSE_PORT}/copyright"
            DESTINATION "licenses/${MACCY_VCPKG_LICENSE_PORT}")
endforeach()

if(MSVC)
    # The bundled CMake module can assume an older VC redist folder name, so
    # locate the runtime next to the active compiler toolset instead.
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        set(MACCY_MSVC_ARCH "x64")
    else()
        set(MACCY_MSVC_ARCH "x86")
    endif()

    get_filename_component(MACCY_MSVC_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
    get_filename_component(MACCY_MSVC_HOST_BIN_DIR "${MACCY_MSVC_BIN_DIR}" DIRECTORY)
    get_filename_component(MACCY_MSVC_TOOLSET_BIN_DIR "${MACCY_MSVC_HOST_BIN_DIR}" DIRECTORY)
    get_filename_component(MACCY_MSVC_TOOLSET_DIR "${MACCY_MSVC_TOOLSET_BIN_DIR}" DIRECTORY)
    get_filename_component(MACCY_MSVC_TOOLS_DIR "${MACCY_MSVC_TOOLSET_DIR}" DIRECTORY)
    get_filename_component(MACCY_VC_TOOLS_DIR "${MACCY_MSVC_TOOLS_DIR}" DIRECTORY)
    get_filename_component(MACCY_VC_DIR "${MACCY_VC_TOOLS_DIR}" DIRECTORY)

    file(GLOB MACCY_MSVC_RUNTIME_DIRS LIST_DIRECTORIES true
         "${MACCY_VC_DIR}/Redist/MSVC/*/${MACCY_MSVC_ARCH}/Microsoft.VC*.CRT")
    # file(GLOB) sorts lexicographically, which can put an older 14.29 runtime
    # before 14.50. Sort by numeric version, newest first, before selecting.
    list(SORT MACCY_MSVC_RUNTIME_DIRS COMPARE NATURAL ORDER DESCENDING)

    set(MACCY_MSVC_RUNTIME_DIR "")
    foreach(MACCY_RUNTIME_DIR IN LISTS MACCY_MSVC_RUNTIME_DIRS)
        if(EXISTS "${MACCY_RUNTIME_DIR}/vcruntime140.dll")
            set(MACCY_MSVC_RUNTIME_DIR "${MACCY_RUNTIME_DIR}")
            break()
        endif()
    endforeach()

    if(MACCY_MSVC_RUNTIME_DIR)
        get_filename_component(MACCY_MSVC_RUNTIME_ARCH_DIR "${MACCY_MSVC_RUNTIME_DIR}" DIRECTORY)
        get_filename_component(MACCY_MSVC_RUNTIME_VERSION_DIR "${MACCY_MSVC_RUNTIME_ARCH_DIR}" DIRECTORY)
        get_filename_component(MACCY_MSVC_RUNTIME_VERSION "${MACCY_MSVC_RUNTIME_VERSION_DIR}" NAME)
        get_filename_component(MACCY_MSVC_TOOLSET_VERSION "${MACCY_MSVC_TOOLSET_DIR}" NAME)
        if(MACCY_MSVC_RUNTIME_VERSION VERSION_LESS MACCY_MSVC_TOOLSET_VERSION)
            set(MACCY_MSVC_RUNTIME_PROBLEM
                "Selected MSVC runtime ${MACCY_MSVC_RUNTIME_VERSION} is older than compiler toolset ${MACCY_MSVC_TOOLSET_VERSION}.")
            set(MACCY_MSVC_RUNTIME_DIR "")
        endif()
    else()
        set(MACCY_MSVC_RUNTIME_PROBLEM "MSVC runtime redistributable DLLs were not found.")
    endif()
    if(MACCY_MSVC_RUNTIME_DIR)
        message(STATUS "Bundling MSVC runtime ${MACCY_MSVC_RUNTIME_VERSION} from ${MACCY_MSVC_RUNTIME_DIR}")
        file(GLOB MACCY_MSVC_RUNTIME_FILES LIST_DIRECTORIES false
             "${MACCY_MSVC_RUNTIME_DIR}/concrt140*.dll"
             "${MACCY_MSVC_RUNTIME_DIR}/msvcp140*.dll"
             "${MACCY_MSVC_RUNTIME_DIR}/vcruntime140*.dll")
        install(FILES ${MACCY_MSVC_RUNTIME_FILES}
                DESTINATION "${CMAKE_INSTALL_BINDIR}"
        )
    else()
        if(MACCY_REQUIRE_BUNDLED_MSVC_RUNTIME)
            message(FATAL_ERROR "${MACCY_MSVC_RUNTIME_PROBLEM} Refusing to create a self-contained package.")
        else()
            message(WARNING "${MACCY_MSVC_RUNTIME_PROBLEM} Skipping runtime bundling. The target machine needs a compatible Visual C++ runtime.")
        endif()
    endif()
endif()

set(CPACK_PACKAGE_NAME "${PROJECT_NAME}")
set(CPACK_PACKAGE_VENDOR "maccy")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_NAME} system tray application")
set(CPACK_PACKAGE_CONTACT "https://github.com/halifox/maccy_for_windows")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_RESOURCE_FILE_LICENSE "${MACCY_PROJECT_LICENSE}")
set(CPACK_RESOURCE_FILE_README "${MACCY_PROJECT_README}")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "${PROJECT_NAME}")
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(_app_package_platform "x64")
else()
    set(_app_package_platform "x86")
endif()
set(CPACK_PACKAGE_FILE_NAME "MaccyForWindows-${PROJECT_VERSION}-${_app_package_platform}")

set(CPACK_GENERATOR "NSIS")
set(CPACK_NSIS_DISPLAY_NAME "${PROJECT_NAME}")
set(CPACK_NSIS_PACKAGE_NAME "${PROJECT_NAME}")
set(CPACK_NSIS_EXECUTABLES_DIRECTORY "${CMAKE_INSTALL_BINDIR}")
set(CPACK_NSIS_INSTALLED_ICON_NAME "${CMAKE_INSTALL_BINDIR}/maccy.exe")
set(CPACK_NSIS_MUI_ICON "${MACCY_APP_ICON_ICO}")
set(CPACK_NSIS_MUI_UNIICON "${MACCY_APP_ICON_ICO}")
set(CPACK_NSIS_URL_INFO_ABOUT "https://github.com/halifox/maccy_for_windows")
set(CPACK_NSIS_HELP_LINK "https://github.com/halifox/maccy_for_windows/issues")
set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL OFF)
set(CPACK_NSIS_MODIFY_PATH OFF)
set(CPACK_NSIS_MUI_FINISHPAGE_RUN "maccy.exe")
set(CPACK_NSIS_INSTALL_ROOT "$LOCALAPPDATA\\\\Programs")

# Updates replace the registered per-user installation in place. The installer's
# preinstall hook closes Maccy before removing its old, app-owned bin directory.
set(CPACK_NSIS_EXTRA_PREINSTALL_COMMANDS
    "Call MaccyStopRunningApp\nStrCmp \\\"$MACCY_UPGRADE_FOUND\\\" \\\"1\\\" 0 maccy_preinstall_done\nClearErrors\nRMDir /r \\\"$INSTDIR\\\\bin\\\"\nmaccy_preinstall_done:")

# Full uninstall always removes this user's logon entry. User data is deleted only
# when the uninstaller page's checkbox is selected.
set(CPACK_NSIS_EXTRA_UNINSTALL_COMMANDS
    "Call un.MaccyStopRunningApp\nDeleteRegValue HKCU \\\"Software\\\\Microsoft\\\\Windows\\\\CurrentVersion\\\\Run\\\" \\\"maccy\\\"\nStrCmp \\\"$MACCY_DELETE_USER_DATA\\\" \\\"1\\\" 0 maccy_uninstall_done\nClearErrors\nRMDir /r \\\"$LOCALAPPDATA\\\\maccy\\\"\nIfFileExists \\\"$LOCALAPPDATA\\\\maccy\\\\*.*\\\" 0 maccy_uninstall_done\nmaccy_data_delete_failed:\nMessageBox MB_OK|MB_ICONEXCLAMATION \\\"$(MACCY_UNINSTALL_DATA_DELETE_FAILED)\\\"\nmaccy_uninstall_done:")

# Create Start Menu and desktop shortcuts that use the icon embedded in maccy.exe.
set(CPACK_PACKAGE_EXECUTABLES "${PROJECT_NAME};${PROJECT_NAME}")
set(CPACK_CREATE_DESKTOP_LINKS "${PROJECT_NAME}")

include(cmake/PrepareNsisTemplate.cmake)
include(CPack)
