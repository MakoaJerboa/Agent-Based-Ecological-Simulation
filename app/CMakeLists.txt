add_executable(RabbitSim RabbitSim.cpp)
target_link_libraries(RabbitSim PUBLIC SimulationLib)
target_link_libraries(RabbitSim PRIVATE Matplot++::matplot)

add_executable(EcoSim EcoSim.cpp)
target_link_libraries(EcoSim PUBLIC SimulationLib)
target_link_libraries(EcoSim PRIVATE Matplot++::matplot)