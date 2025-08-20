#pragma once

#include "Grid.hpp"
#include "Rabbit.hpp"
#include <cstddef>
#include <iosfwd>
#include <string>
#include <vector>
#include <random>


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

    // Animal management
    void addRabbit(const Rabbit& r) { m_rabbits.push_back(r); } // Add a single rabbit
    template <class It>
    void addRabbits(It begin, It end) { m_rabbits.insert(m_rabbits.end(), begin, end); } // Add a range of rabbits

    /// Get the current count of rabbits.
    std::size_t rabbitCount() const noexcept;
    /// Get the history of rabbit counts.
    const std::vector<std::size_t>& rabbitHistory() const noexcept { return m_rabbitHistory; }

private:
    /// The grid being simulated.
    Grid m_grid;
    /// Default values for options
    bool m_colour = true;
    std::size_t m_outputInterval = 1;

    /// Map tile types to their glyph representations.
    std::string glyphFor(Grid::TileType t) const;

    /// Advance the state of all rabbits by one timestep.
    void stepRabbits();

    /// Check if a cell is occupied by any rabbit except itself. 
    bool isOccupiedExcept(std::size_t x, std::size_t y, std::size_t exceptIdx) const;

    /// The list of rabbits in the simulation.
    std::vector<Rabbit> m_rabbits;

    /// History of rabbit counts over time.
    std::vector<std::size_t> m_rabbitHistory;

    /// Random number generator for the simulation.
    std::mt19937 m_rng;
};
