add_executable(RabbitSim RabbitSim.cpp)
target_link_libraries(RabbitSim PUBLIC SimulationLib)
target_link_libraries(RabbitSim PRIVATE Matplot++::matplot)