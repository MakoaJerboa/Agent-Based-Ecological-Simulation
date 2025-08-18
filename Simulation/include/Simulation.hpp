#pragma once
#include <cstddef>
#include <iosfwd>
#include <string>
#include "Grid.hpp"

/// Contains the environment and animals (animals will be fully implemented later) 
/// Runs the grid and prints it.
class Simulation {
public:
    /// Construct by taking the pre-existing grid.
    explicit Simulation(Grid grid, bool useColour = true, std::size_t outputInterval = 1);

    /// Run the simulation for 'totalSteps' timesteps.
    /// Prints the state every 'outputInterval' steps and on the final step.
    void run(std::size_t totalSteps, std::ostream& os);

    /// Print the current grid and a readout of stats.
    void print(std::size_t currentStep, std::size_t totalSteps, std::ostream& os) const;

    /// Access the underlying grid.
    Grid& grid() { return m_grid; }
    const Grid& grid() const { return m_grid; }

    /// Set the output options.
    void setColour(bool on) { m_colour = on; }
    void setOutputInterval(std::size_t interval) { m_outputInterval = (interval == 0 ? 1 : interval); }

private:
    /// The grid being simulated.
    Grid m_grid;
    /// Default values for options
    bool m_colour = true;
    std::size_t m_outputInterval = 1;

    /// Map tile types to their glyph representations.
    std::string glyphFor(Grid::TileType t) const;
};
