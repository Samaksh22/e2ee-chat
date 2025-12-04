# Set the minimum required version of CMake
cmake_minimum_required(VERSION 3.10)

# Set the project name
project(chat_server)

# Set the C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find required libraries using PkgConfig
find_package(PkgConfig REQUIRED)
pkg_check_modules(LEVELDB REQUIRED leveldb)

# Find the Boost library (for networking)
find_package(Boost 1.71.0 REQUIRED COMPONENTS system thread)

# Add the executable target
add_executable(server src/main.cpp)

# Link the libraries to our executable
target_link_libraries(server
    PRIVATE
    ${LEVELDB_LIBRARIES}
    Boost::system
    Boost::thread
)

# Include directories for the headers
target_include_directories(server
    PRIVATE
    ${LEVELDB_INCLUDE_DIRS}
    ${Boost_INCLUDE_DIRS}
)