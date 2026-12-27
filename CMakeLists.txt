cmake_minimum_required(VERSION 3.28)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(THREADS_PREFER_PTHREAD_FLAG TRUE)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

project(minecraft_server LANGUAGES CXX)

find_package(Threads REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(nlohmann_json REQUIRED)

add_library(ms_options INTERFACE)
target_compile_options(ms_options INTERFACE -Wall -Wextra -Werror=return-type -Wpedantic -Wold-style-cast)
target_include_directories(ms_options INTERFACE include)

add_library(ms_log STATIC src/logger/logger.cpp)
add_library(ms_config STATIC src/config/config.cpp)
add_library(ms_io STATIC
    src/io/epoll.cpp
    src/io/event_fd.cpp
    src/io/unique_fd.cpp
    src/io/signal_handler.cpp
    src/io/timer.cpp
)
add_library(ms_network STATIC
    src/network/tcp_connection.cpp
    src/network/tcp_server.cpp
)
add_library(ms_protocol STATIC
    src/protocol/byte_reader.cpp
    src/protocol/byte_writer.cpp
    src/protocol/client_session.cpp
)
add_library(ms_game STATIC
    src/game/game_server.cpp
    src/game/player_manager.cpp
    src/game/player.cpp
)
add_library(ms_world STATIC
    src/world/world.cpp
    src/world/chunk.cpp
    src/world/chunk_storage.cpp
)

add_executable(minecraft_server
    src/application.cpp
    src/main.cpp
)

target_link_libraries(ms_log
    PUBLIC ms_options
    PRIVATE Threads::Threads
)
target_link_libraries(ms_config
    PUBLIC ms_options
)
target_link_libraries(ms_io
    PUBLIC ms_options
    PRIVATE ms_log
)
target_link_libraries(ms_network
    PUBLIC ms_options ms_io
    PRIVATE ms_log
)
target_link_libraries(ms_protocol
    PUBLIC ms_options ms_network
    PRIVATE ms_log
)
target_link_libraries(ms_game
    PUBLIC ms_options ms_protocol ms_io ms_config
    PRIVATE ms_log ms_world OpenSSL::Crypto nlohmann_json::nlohmann_json
)
target_link_libraries(ms_world
    PUBLIC ms_options ms_protocol ms_io
    PRIVATE ms_log Threads::Threads
)

target_link_libraries(minecraft_server
    PRIVATE ms_game ms_network ms_io ms_protocol ms_config
)

include(CTest)
if(BUILD_TESTING)
    find_package(GTest REQUIRED)
    include(GoogleTest)

    add_executable(ms_tests
        tests/byte_codec_test.cpp
        tests/unique_fd_test.cpp
        tests/chunk_test.cpp
        tests/chunk_storage_test.cpp
        tests/world_encode_test.cpp
    )

    target_link_libraries(ms_tests
        PRIVATE GTest::gtest_main ms_protocol ms_io ms_world
    )

    gtest_discover_tests(ms_tests)
endif()
