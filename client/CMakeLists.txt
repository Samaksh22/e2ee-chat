
cmake_minimum_required(VERSION 3.10)

project(chat_client)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBSODIUM REQUIRED libsodium)
pkg_check_modules(SQLITE3 REQUIRED sqlite3)

find_package(Boost 1.71.0 REQUIRED COMPONENTS system)

add_executable(client src/main.cpp)

target_link_libraries(client
    PRIVATE
    ${LIBSODIUM_LIBRARIES}
    ${SQLITE3_LIBRARIES}
    Boost::system
)

target_include_directories(client
    PRIVATE
    ${LIBSODIUM_INCLUDE_DIRS}
    ${SQLITE3_INCLUDE_DIRS}
    ${Boost_INCLUDE_DIRS}
)