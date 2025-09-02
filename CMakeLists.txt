cmake_minimum_required(VERSION 3.10)
project(DistributedHNSW)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find required packages
find_package(PkgConfig REQUIRED)

# Add include directories
include_directories(include)

# Add source files
set(SOURCES
    main.cpp
)

set(EXPERIMENT_SOURCES
    split_experiments.cpp
)

# Create executable
# Only build main if main.cpp exists
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp")
    add_executable(${PROJECT_NAME} main.cpp)
    target_compile_options(${PROJECT_NAME} PRIVATE -O3 -g)
    target_link_libraries(${PROJECT_NAME} pthread)
endif()

# Set compiler flags
target_compile_options(${PROJECT_NAME} PRIVATE -O3 -g)
# target_compile_options(SplitExperiments PRIVATE -O3 -g)

# Link libraries
target_link_libraries(${PROJECT_NAME} pthread)
# target_link_libraries(SplitExperiments pthread)
