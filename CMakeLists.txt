cmake_minimum_required(VERSION 3.30)
project(E-mess VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS
    Widgets
    Network
    # Sql
)

cmake_policy(SET CMP0167 NEW)

find_package(Boost REQUIRED)
if(NOT Boost_FOUND)
    message(FATAL_ERROR "Boost not found! Install: sudo apt install libboost-all-dev")
endif()

find_package(Threads REQUIRED)

set(E_PROTOCOL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../E-protocol" CACHE PATH
    "E-protocol sources: the code shared by the client and the server")
set(E_PROTOCOL_GIT_TAG "main" CACHE STRING "E-protocol version to download when E_PROTOCOL_DIR has no sources")
if(EXISTS "${E_PROTOCOL_DIR}/CMakeLists.txt")
    add_subdirectory(${E_PROTOCOL_DIR} ${CMAKE_CURRENT_BINARY_DIR}/E-protocol)
else()
    message(STATUS "No E-protocol in ${E_PROTOCOL_DIR}, downloading ${E_PROTOCOL_GIT_TAG} from GitHub")
    include(FetchContent)
    FetchContent_Declare(
        e_protocol
        GIT_REPOSITORY https://github.com/alexefimov99/E-protocol.git
        GIT_TAG        ${E_PROTOCOL_GIT_TAG}
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(e_protocol)
endif()

find_package(OpenSSL REQUIRED)
if (NOT OpenSSL_FOUND)
    message(FATAL_ERROR "OpenSSL not found! Install: sudo apt install openssl")
endif()

set(PROJECT_SOURCES
    src/ui/mainwindow/widget.ui

    src/ui/mainwindow/widget.cpp
    src/ui/mainwindow/widget.h

    src/ui/sidebar/sidebar.cpp
    src/ui/sidebar/sidebar.h

    src/ui/chats/chats_common.cpp
    src/ui/chats/chats_common.h
    src/ui/chats/user_message_box.cpp
    src/ui/chats/user_message_box.h

    src/ui/dialogs/open_link_dialog.cpp
    src/ui/dialogs/open_link_dialog.h
    src/ui/dialogs/profile_dialog.cpp
    src/ui/dialogs/profile_dialog.h

    src/core/network/network_client.cpp
    src/core/network/network_client.h
    src/core/network/server_session.cpp
    src/core/network/server_session.h
    src/core/network/tcp_client.cpp
    src/core/network/tcp_client.h

    src/core/identity/identity_storage.cpp
    src/core/identity/identity_storage.h

    src/core/notifications/notification_manager.cpp
    src/core/notifications/notification_manager.h

    src/core/settings/settings.cpp
    src/core/settings/settings.h

    src/utils/own_utils.cpp
    src/utils/own_utils.h
    src/utils/logger.cpp
    src/utils/logger.h
)

add_library(${PROJECT_NAME}_lib STATIC ${PROJECT_SOURCES})

qt_add_resources(${PROJECT_NAME}_lib "icons"
    PREFIX "/"
    BASE "resources"
    FILES
        resources/icons/contact_list.png
        resources/icons/contact_settings.png
        resources/icons/self_chat.png
        resources/icons/user_settings.png
)

target_include_directories(${PROJECT_NAME}_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${Boost_INCLUDE_DIRS}
)

target_link_libraries(${PROJECT_NAME}_lib PUBLIC
    E-protocol
    Qt6::Widgets
    Qt6::Network
    ${Boost_LIBRARIES}
    Threads::Threads
    OpenSSL::SSL
    OpenSSL::Crypto
)

qt_add_executable(${PROJECT_NAME}
    MANUAL_FINALIZATION
    src/main.cpp
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    ${PROJECT_NAME}_lib
)

option(BUILD_TESTS "Build tests" ON)

if(BUILD_TESTS)
    find_package(Qt6 REQUIRED COMPONENTS Test)

    include(FetchContent)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG        v1.15.2
    )

    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    enable_testing()

    set(TEST_SOURCES
        tests/main_tests.cpp
        tests/network/server_session_tests.cpp
        tests/identity/identity_storage_tests.cpp
        tests/network/network_client_tests.cpp
        tests/network/tcp_client_tests.cpp
        tests/settings/settings_tests.cpp
        tests/ui/chat_flow_tests.cpp
        tests/ui/dialogs_tests.cpp
        tests/ui/main_window_tests.cpp
        tests/ui/user_message_box_tests.cpp
        tests/utils/logger_tests.cpp
        tests/utils/time_utils_tests.cpp
    )

    add_executable(${PROJECT_NAME}_tests ${TEST_SOURCES})

    target_compile_definitions(${PROJECT_NAME}_tests PRIVATE
        TESTS_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests"
    )

    target_link_libraries(${PROJECT_NAME}_tests PRIVATE
        ${PROJECT_NAME}_lib
        Qt6::Test
        GTest::gtest_main
        GTest::gmock
    )

    include(GoogleTest)
    gtest_discover_tests(${PROJECT_NAME}_tests)

    add_custom_target(run_tests
        COMMAND ${PROJECT_NAME}_tests
        DEPENDS ${PROJECT_NAME}_tests
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        COMMENT "Running all tests..."
        USES_TERMINAL
    )
endif()

if(WIN32)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        WIN32_EXECUTABLE TRUE
    )
endif()

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(${PROJECT_NAME})
endif()

message(STATUS "Qt Version: ${Qt6_VERSION}")
