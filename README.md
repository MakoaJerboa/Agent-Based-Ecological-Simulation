# Agent Based Ecological Simulation

This project is used to run different ecological simulations with rabbits and various predators.

To build the project you must install Catch2 and MatPlot++ (a local installation of MatPlot++ can also be used) and then run:
`cmake -B build` and `cmake --build build`

Various parameters of the simulation can be changed. To see more details use the `-h` flag to view help for either executable.

The program will save to a default output directory by default as long as it exists. You can also specify your own directory but make sure to create it first.