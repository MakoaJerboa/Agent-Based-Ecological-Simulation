#include "Simulation.hpp"
#include <iostream>
#include <ostream>

namespace {
    // ANSI codes for coloured output.
    constexpr const char* C_RESET = "\033[0m";     // Reset colour
    constexpr const char* C_GROUND = "\033[33m";   // Ground
    constexpr const char* C_WATER  = "\033[34m";   // Water
    constexpr const char* C_SHRUB  = "\033[32m";   // Shrubbery
    constexpr const char* C_GRASS  = "\033[92m";   // Grass
}

Simulation::Simulation(Grid grid, bool useColour, std::size_t outputInterval)
    : m_grid(std::move(grid)), m_colour(useColour),
      m_outputInterval(outputInterval == 0 ? 1 : outputInterval) {}

void Simulation::run(std::size_t totalSteps, std::ostream& os) {
    // Print initial step/state (t = 0).
    print(0, totalSteps, os);

    for (std::size_t t = 1; t <= totalSteps; ++t) {
        // Advance the grid to the next step.
        m_grid.step();

        // Check if this step should be printed.
        const bool shouldPrint = (t % m_outputInterval == 0) || (t == totalSteps);
        if (shouldPrint) {
            // If it should then print it.
            print(t, totalSteps, os);
        }
    }
}

std::string Simulation::glyphFor(Grid::TileType t) const {
    // Return the glyph representation of the tile type.
    if (!m_colour) {
        switch (t) {
            case Grid::TileType::Ground:    return "..";
            case Grid::TileType::Water:     return "~~";
            case Grid::TileType::Shrubbery: return "vv";
            case Grid::TileType::Grass:     return "^^";
        }
    } else {
        // Return the coloured glyph representation.
        // Resets are used to prevent bleeding.
        switch (t) {
            case Grid::TileType::Ground:    return std::string(C_GROUND) + ".." + C_RESET;
            case Grid::TileType::Water:     return std::string(C_WATER)  + "~~" + C_RESET;
            case Grid::TileType::Shrubbery: return std::string(C_SHRUB)  + "vv" + C_RESET;
            case Grid::TileType::Grass:     return std::string(C_GRASS)  + "^^" + C_RESET;
        }
    }
    // This should never occur but is included for completeness.
    throw std::logic_error("Unknown Grid::TileType in glyphFor()");
}

void Simulation::print(std::size_t currentStep, std::size_t totalSteps, std::ostream& os) const {
    // \n is used for rows to avoid flicker.
    // The output is flushed once at the end.
    for (std::size_t y = 0; y < m_grid.height(); ++y) {
        for (std::size_t x = 0; x < m_grid.width(); ++x) {
            os << glyphFor(m_grid.tileAt(x, y));
        }
        os << '\n';
    }
    os << "Food: " << m_grid.foodAvailable()
       << ", t = " << currentStep << "/" << totalSteps
       << std::endl; // Flush output
}
