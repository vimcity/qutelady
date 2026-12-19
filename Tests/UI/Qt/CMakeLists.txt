if (NOT Qt6_FOUND)
    return()
endif()

add_library(QtTestMain OBJECT
    QtTestMain.cpp
    "${LADYBIRD_SOURCE_DIR}/Libraries/LibTest/AssertionHandler.cpp"
)
target_link_libraries(QtTestMain PRIVATE AK LibCore LibTest Qt::Core Qt::Gui Qt::Widgets)
ladybird_test_suite(UI/Qt NO_TEST CUSTOM_MAIN "$<TARGET_OBJECTS:QtTestMain>")
target_link_libraries(TestUIQt PRIVATE LibCore LibDatabase LibFileSystem LibGfx LibIPC LibURL LibWeb LibWebCommon LibWebView ladybird_impl)

add_library(QtEventLoopTestMain OBJECT
    QtEventLoopTestMain.cpp
    "${LADYBIRD_SOURCE_DIR}/Libraries/LibTest/AssertionHandler.cpp"
)
target_link_libraries(QtEventLoopTestMain PRIVATE AK LibCore LibTest Qt::Core)

ladybird_test("TestEventLoopImplementation.cpp" UI/Qt
    CUSTOM_MAIN "$<TARGET_OBJECTS:QtEventLoopTestMain>"
    LIBS LibThreading ladybird_impl
)

ladybird_test("TestFullscreenDebounce.cpp" UI/Qt
    CUSTOM_MAIN "$<TARGET_OBJECTS:QtEventLoopTestMain>"
    LIBS LibThreading ladybird_impl
)

ladybird_test("TestKeyEventModifiers.cpp" UI/Qt LIBS ladybird_impl)
ladybird_test("TestVulkanWindowGeometry.cpp" UI/Qt LIBS Qt::Core)
ladybird_test("TestWaylandSurfaceGeometry.cpp" UI/Qt LIBS Qt::Core)

set(TEST_SOURCES
    TestBackingStoreRelease.cpp
    TestBookmarkStore.cpp
    TestChromeIcons.cpp
    TestClipboardItem.cpp
    TestDownloadPresentation.cpp
    TestHiddenPageSizing.cpp
    TestJavaScriptDialog.cpp
    TestKeyboardBindings.cpp
    TestKeyboardRecovery.cpp
    TestKeyboardUserscript.cpp
    TestLadybirdMenu.cpp
    TestLocationEdit.cpp
    TestNativeTextEditingLineEdit.cpp
    TestNativeWindowContainerFocus.cpp
    TestPageCover.cpp
    TestPasskeyPopover.cpp
    TestPermissionPromptPopover.cpp
    TestPopoverFading.cpp
    TestPopoverScrolling.cpp
    TestProcessManagerWindow.cpp
    TestScreenshotSelectionOverlay.cpp
    TestScreenshotViewer.cpp
    TestSelectDropdown.cpp
    TestSessionHistorySnapshotStorage.cpp
    TestSessionStore.cpp
    TestSiteSettingsPopover.cpp
    TestStringUtils.cpp
    TestTabBar.cpp
    TestWebCompatReportReview.cpp
    TestWebContentViewInputMethod.cpp
    TestWheelInput.cpp
    TestWindowCloseCoordinator.cpp
)

# Crash reports are only saved on macOS and Linux.
if (APPLE OR LINUX)
    list(APPEND TEST_SOURCES
        TestCrashReportReviewWidget.cpp
    )
endif()

# Only Linux reads the system's settings from the desktop's settings portal.
if (LINUX AND NOT ANDROID)
    list(APPEND TEST_SOURCES
        TestSystemAppearance.cpp
    )
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(WAYLAND_TEST IMPORTED_TARGET wayland-client wayland-scanner wayland-server)
    if (WAYLAND_TEST_FOUND)
        ladybird_test("TestWaylandOutputScale.cpp" UI/Qt LIBS LibThreading ladybird_impl PkgConfig::WAYLAND_TEST)
        set_tests_properties(TestWaylandOutputScale PROPERTIES TIMEOUT 30)
    endif()
endif()

target_sources(TestUIQt PRIVATE ${TEST_SOURCES})
set_property(SOURCE TestProcessManagerWindow.cpp APPEND PROPERTY COMPILE_DEFINITIONS TEST_RESOURCE_ROOT="${LADYBIRD_SOURCE_DIR}/Base/res")

# QtTestMain runs on the offscreen platform plugin. Static Qt needs it imported explicitly, and Windows needs it
# copied alongside the default platform plugin deployed by the ladybird target.
ladybird_import_qt_plugin(TestUIQt QOffscreenIntegrationPlugin)
if (TARGET Qt6::QOffscreenIntegrationPlugin)
    add_test(NAME TestUIQt COMMAND TestUIQt WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

    if (LINUX AND NOT ANDROID)
        find_program(DBUS_DAEMON dbus-daemon)
        if (DBUS_DAEMON)
            ladybird_test("TestSettingsPortal.cpp" UI/Qt LIBS ladybird_impl Qt::DBus)
            ladybird_import_qt_plugin(TestSettingsPortal QOffscreenIntegrationPlugin)
            ladybird_test("TestExternalURLHandler.cpp" UI/Qt
                CUSTOM_MAIN "$<TARGET_OBJECTS:QtEventLoopTestMain>"
                LIBS LibThreading LibURL LibWebView ladybird_impl Qt::DBus
            )
        endif()
    endif()

    if (WIN32)
        add_custom_command(TARGET TestUIQt POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:TestUIQt>/platforms"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:Qt6::QOffscreenIntegrationPlugin>"
                "$<TARGET_FILE_DIR:TestUIQt>/platforms/"
            VERBATIM
        )
    endif()

    # FIXME: On Windows, UBSan stops browser startup when Qt stores a captureless action callback.
    if (APPLE OR LINUX)
        foreach(target IN ITEMS TestBrowserUI TestBrowserPermissions)
            ladybird_test("${target}.cpp" UI/Qt CUSTOM_MAIN LibMain LIBS ladybird_impl)
            ladybird_import_qt_plugin(${target} QOffscreenIntegrationPlugin)
            add_dependencies(${target} ladybird_build_resource_files ${ladybird_helper_processes})
            if (APPLE)
                target_compile_definitions(${target} PRIVATE LADYBIRD_BINARY_PATH="$<TARGET_FILE_DIR:ladybird>")
            endif()
        endforeach()

        add_test(NAME TestBrowserWithoutLocationSource COMMAND TestBrowserPermissions initial_geolocation_permission)
        set_tests_properties(TestBrowserWithoutLocationSource PROPERTIES ENVIRONMENT "LADYBIRD_TEST_NO_LOCATION_SOURCE=1")

        target_sources(TestUIQt PRIVATE TestNewPrivateWindow.cpp)
        set_property(SOURCE TestNewPrivateWindow.cpp APPEND PROPERTY COMPILE_DEFINITIONS LADYBIRD_EXECUTABLE="$<TARGET_FILE:ladybird>")
        add_dependencies(TestUIQt ladybird)
    endif()
endif()

if (APPLE)
    target_sources(TestUIQt PRIVATE TestMacWindow.mm)
    ladybird_test("TestAppKitView.mm" UI/Qt LIBS ladybird_impl)

    add_library(NativeTextEditingTestMain OBJECT
        NativeTextEditingTestMain.mm
        "${LADYBIRD_SOURCE_DIR}/Libraries/LibTest/AssertionHandler.cpp"
    )
    target_link_libraries(NativeTextEditingTestMain PRIVATE AK LibTest "-framework AppKit")
    ladybird_test("TestNativeTextEditingBindings.mm" UI/Qt
        NO_TEST
        CUSTOM_MAIN "$<TARGET_OBJECTS:NativeTextEditingTestMain>"
        LIBS LibWebCommon Qt::Widgets "-framework AppKit"
    )
    foreach(mode default custom)
        ladybird_python_test(run-native-text-editing-tests.py
            NAME TestNativeTextEditingBindings-${mode}
            ARGS $<TARGET_FILE:TestNativeTextEditingBindings> ${mode})
    endforeach()
endif()

# The tests link Sparkle through ladybird_impl, but run from the build directory rather than from the app bundle that
# carries Sparkle.framework, so they find it where vcpkg installed it.
if (APPLE AND LADYBIRD_ENABLE_SPARKLE)
    find_package(unofficial-sparkle CONFIG REQUIRED)
    get_target_property(sparkle_framework unofficial::sparkle::Sparkle IMPORTED_LOCATION)
    get_filename_component(sparkle_frameworks_directory "${sparkle_framework}" DIRECTORY)
    set_property(TARGET TestUIQt TestEventLoopImplementation TestFullscreenDebounce TestAppKitView TestKeyEventModifiers
        APPEND PROPERTY BUILD_RPATH "${sparkle_frameworks_directory}")
    foreach(target IN ITEMS TestBrowserUI TestBrowserPermissions)
        if (TARGET ${target})
            set_property(TARGET ${target} APPEND PROPERTY BUILD_RPATH "${sparkle_frameworks_directory}")
        endif()
    endforeach()
endif()

if (LINUX AND NOT ANDROID AND NOT TARGET Qt6::GuiPrivate)
    find_package(Qt6GuiPrivate QUIET)
endif()
if ((APPLE OR LINUX) AND TARGET Qt6::GuiPrivate)
    find_package(Qt6 REQUIRED COMPONENTS Network)
    add_executable(TestKeyboardBrowser EXCLUDE_FROM_ALL TestKeyboardBrowser.cpp)
    target_link_libraries(TestKeyboardBrowser PRIVATE ladybird_impl Qt6::GuiPrivate Qt6::Network)
    target_compile_definitions(TestKeyboardBrowser PRIVATE KEYBOARD_HELPER_DIR="$<TARGET_FILE_DIR:ladybird>")
    add_dependencies(TestKeyboardBrowser ladybird)
endif()
if (APPLE AND TARGET TestKeyboardBrowser)
    target_sources(TestKeyboardBrowser PRIVATE KeyboardWindowControls.mm)
    # The Qt UI finds its resources relative to the executable, as in the shipping app.
    # Give the test its own layout so building it cannot alter the signed browser bundle.
    set(keyboard_test_contents "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/KeyboardTest/Contents")
    set_target_properties(TestKeyboardBrowser PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${keyboard_test_contents}/MacOS")
    add_custom_command(TARGET TestKeyboardBrowser POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E create_symlink "$<TARGET_FILE_DIR:ladybird>/../Resources" "${keyboard_test_contents}/Resources"
        VERBATIM)
endif()
