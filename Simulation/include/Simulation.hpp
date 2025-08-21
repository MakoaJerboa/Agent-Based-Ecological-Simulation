#pragma once

#include "Grid.hpp"
#include "Rabbit.hpp"
#include <cstddef>
#include <iosfwd>
#include <string>
#include <vector>
#include <random>
#include <optional>
#include <functional>

/// Contains the environment and animals (animals will be fully implemented later) 
/// Runs the grid and prints it.
class Simulation {
public:
    /// Construct by taking the pre-existing grid.
    explicit Simulation(Grid grid, bool useColour = true, std::size_t outputInterval = 1);

    /// Deterministic constructor for testing.
    explicit Simulation(Grid grid, bool useColour, std::size_t outputInterval, unsigned rngSeed);

    /// Run the simulation for 'totalSteps' timesteps.
    /// Prints the state every 'outputInterval' steps and on the final step.
    void run(std::size_t totalSteps, std::ostream& os);

    /// Add and count rabbits
    void addRabbit(const Rabbit& r) { m_rabbits.push_back(r); }
    std::size_t rabbitCount() const noexcept;
    const std::vector<Rabbit>& rabbits() const { return m_rabbits; }

    // Calculate stats for inherited traits. 
    struct TraitStats { double mean{0.0}; double stdev{0.0}; };
    struct RabbitTraitSummary {
        TraitStats actionDelay, libidoGain, thirstThreshold, energyThreshold, libidoThreshold, restlessness;
    };
    RabbitTraitSummary rabbitTraitSummary() const;

    /// Print the current grid and a readout of stats.
    void print(std::size_t currentStep, std::size_t totalSteps, std::ostream& os) const;

    /// Access the underlying grid.
    Grid& grid() { return m_grid; }
    const Grid& grid() const { return m_grid; }

    /// Set the output options.
    void setColour(bool on) { m_colour = on; }
    void setOutputInterval(std::size_t interval) { m_outputInterval = (interval == 0 ? 1 : interval); }

    // Animal management
    template <class It>
    void addRabbits(It begin, It end) { m_rabbits.insert(m_rabbits.end(), begin, end); } // Add a range of rabbits

    /// Get the history of rabbit counts.
    const std::vector<std::size_t>& rabbitHistory() const noexcept { return m_rabbitHistory; }

    /// Rabbit step callback.
    using StepCallback = std::function<void(std::size_t , const Simulation&)>;
    void setStepCallback(StepCallback cb);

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

    /// Helpers for searching and mating
    std::optional<std::size_t> rabbitIndexAt(std::size_t x, std::size_t y,
                                             std::optional<std::size_t> ignore = std::nullopt) const;
    bool isOccupied(std::size_t x, std::size_t y) const;
    void attemptMating(std::size_t i, std::vector<Rabbit>& newborns);

    /// Step callback for each rabbit.
    StepCallback m_stepCallback;
};
