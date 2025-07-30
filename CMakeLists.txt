cmake_minimum_required(VERSION 3.16)
project(eco_sim
  VERSION 0.0.1
  LANGUAGES CXX
)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# You can set this flag to `-g` when developing to enable debugging
# You should probably turn on optimisations when running large simulations for results
set(CMAKE_CXX_FLAGS "-g")

# Uncomment out the follow lines if you want to use MatPlot++ library
# find_package(Matplot++)
# if(NOT Matplot++_FOUND)
#     add_subdirectory(matplotplusplus)
# endif()

find_package(Catch2 3)
if(NOT Catch2_FOUND)
  FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.5.2)

  FetchContent_MakeAvailable(Catch2)
endif()

add_subdirectory(app)
add_subdirectory(Simulation)
add_subdirectory(test)
