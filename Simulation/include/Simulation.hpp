#pragma once

#include "Grid.hpp"
#include "Rabbit.hpp"
#include "Fox.hpp"
#include "Hawk.hpp"
#include <cstddef>
#include <iosfwd>
#include <string>
#include <vector>
#include <random>
#include <optional>
#include <functional>

/// Runs the grid and prints it.
class Simulation {
public:
    friend struct SimulationTestAccess;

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

    /// Add and count foxes.
    void addFox(const Fox& f) { m_foxes.push_back(f); }
    std::size_t foxCount() const noexcept;
    const std::vector<Fox>& foxes() const { return m_foxes; }

    /// Find the nearest fox within rabbit's sense radius.
    bool findNearestFox(std::size_t rx, std::size_t ry,
                        std::size_t& fx, std::size_t& fy, int& bestD2) const;

    /// Add and count hawks.
    void addHawk(const Hawk& h) { m_hawks.push_back(h); }
    std::size_t hawkCount() const noexcept;
    const std::vector<Hawk>& hawks() const { return m_hawks; }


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

    // Predator helpers for searching and mating
    std::optional<std::size_t> foxIndexAt(std::size_t x, std::size_t y,
                                          std::optional<std::size_t> ignore = std::nullopt) const;
    void attemptMatingFox(std::size_t i, std::vector<Fox>& newborns);
    std::optional<std::size_t> hawkIndexAt(std::size_t x, std::size_t y,
                                           std::optional<std::size_t> ignore = std::nullopt) const;
    void attemptMatingHawk(std::size_t i, std::vector<Hawk>& newborns);

    /// Step callback for each rabbit.
    StepCallback m_stepCallback;

    /// Advance the state of all foxes by one timestep.
    void stepFoxes();

    /// Advance the state of all hawks by one timestep.
    void stepHawks();

    /// Check if a cell is occupied by a rabbit.
    bool isOccupiedByRabbit(std::size_t x, std::size_t y) const;

    /// Check if a cell is occupied by a fox except itself.
    bool isOccupiedByFox(std::size_t x, std::size_t y, std::optional<std::size_t> exceptIdx = std::nullopt) const;

    /// Check if a cell is occupied by a hawk.
    bool isOccupiedByHawk(std::size_t x, std::size_t y,
                      std::optional<std::size_t> ignore = std::nullopt) const;

    /// The list of foxes in the simulation.
    std::vector<Fox> m_foxes;

    /// The list of hawks in the simulation.
    std::vector<Hawk> m_hawks;

    // Finds nearest live rabbit within sense radius.
    bool findNearestLiveRabbit(std::size_t px, std::size_t py, int r,
                                std::size_t& rx, std::size_t& ry, int& bestD2) const;

    // If a live rabbit is adjacent kill exactly 1.
    bool eatOneAdjacentRabbit(std::size_t fx, std::size_t fy);

    /// Make a HuntAPI structure.
    Fox::HuntAPI makeFoxHuntAPI();

    // Rabbits should fear both foxes and hawks
    bool findNearestPredator(std::size_t rx, std::size_t ry,
                             std::size_t& px, std::size_t& py, int& bestD2) const;
};
