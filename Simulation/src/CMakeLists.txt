add_library(SimulationLib STATIC Grid.cpp Grid_Terrain.cpp Simulation.cpp Rabbit.cpp)
target_include_directories(SimulationLib PUBLIC "${CMAKE_SOURCE_DIR}/Simulation/include")
