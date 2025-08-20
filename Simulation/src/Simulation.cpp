#include "Simulation.hpp"
#include <iostream>
#include <ostream>
#include <algorithm>

namespace {
    // ANSI codes for coloured output.
    constexpr const char* C_RESET = "\033[0m";     // Reset colour
    constexpr const char* C_GROUND = "\033[33m";   // Ground
    constexpr const char* C_WATER  = "\033[34m";   // Water
    constexpr const char* C_SHRUB  = "\033[32m";   // Shrubbery
    constexpr const char* C_GRASS  = "\033[92m";   // Grass
    constexpr const char* C_RABBIT = "\033[97m";   // Rabbit
}

Simulation::Simulation(Grid grid, bool useColour, std::size_t outputInterval)
    : m_grid(std::move(grid)), m_colour(useColour),
      m_outputInterval(outputInterval == 0 ? 1 : outputInterval),
      m_rng(std::random_device{}())
      {}

/**
 * @brief Run the simulation for 'totalSteps' timesteps.
 * @param totalSteps The total number of timesteps to run.
 * @param os The output stream to print the simulation state.
 */
void Simulation::run(std::size_t totalSteps, std::ostream& os) {
    // Print initial step/state (t = 0).
    print(0, totalSteps, os);

    for (std::size_t t = 1; t <= totalSteps; ++t) {
        // Advance the grid to the next step.
        m_grid.step();

        // Update rabbit states and actions.
        stepRabbits();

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

/*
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
*/

void Simulation::print(std::size_t currentStep, std::size_t totalSteps, std::ostream& os) const {
    // \n used for rows to avoid flicker.
    for (std::size_t y = 0; y < m_grid.height(); ++y) {
        for (std::size_t x = 0; x < m_grid.width(); ++x) {
            // Check if a rabbit is present at the current position.
            bool rabbitHere = false;
            for (const auto& r : m_rabbits) {
                if (!r.isDead() && r.x() == x && r.y() == y) { rabbitHere = true; break; }
            }
            if (rabbitHere) { // Draw a coloured rabbit if present
                if (!m_colour) {
                    os << "db";
                } else {
                    os << C_RABBIT << "db" << C_RESET;
                }
            } else {
                os << glyphFor(m_grid.tileAt(x, y)); // Otherwise draw terrain
            }
        }
        os << '\n';
    }
    os << "Food: " << m_grid.foodAvailable()
       << ", Rabbits: " << rabbitCount()
       << ", t = " << currentStep << "/" << totalSteps
       << std::endl; // Flush output
}

// Helper function to count the number of rabbits.
std::size_t Simulation::rabbitCount() const noexcept {
    std::size_t n = 0;
    for (const auto& r : m_rabbits) if (!r.isDead()) ++n;
    return n;
}

// Helper function to check if a cell is occupied by any rabbit except itself.
bool Simulation::isOccupiedExcept(std::size_t x, std::size_t y, std::size_t exceptIdx) const {
    for (std::size_t i = 0; i < m_rabbits.size(); ++i) {
        if (i == exceptIdx) continue;
        if (m_rabbits[i].isDead()) continue;
        if (m_rabbits[i].x() == x && m_rabbits[i].y() == y) return true;
    }
    return false;
}

/**
 * @brief Advance the state of all rabbits by one timestep.
 */

void Simulation::stepRabbits() {
    // Updates each rabbits internal stats each step.
    for (auto& r : m_rabbits) r.update();

    // Iterates through each rabbit
    for (std::size_t i = 0; i < m_rabbits.size(); ++i) {
        Rabbit& r = m_rabbits[i];
        if (r.isDead()) continue; // Dead rabbits don't act

        // Ensures rabbits cannot move into spaces occupied by other rabbits.
        Rabbit::OccupancyQuery occ = [&](std::size_t x, std::size_t y){
            return isOccupiedExcept(x, y, i);
        };

        // Selects and stores current state of the rabbit.
        Rabbit::State s = r.checkState();
        r.setState(s);

        // Choose action based on current state of rabbit.
        switch (s) {
            case Rabbit::State::Thirsty:
                (void)r.actThirsty(m_grid, m_rng, occ);
                break;
            case Rabbit::State::Hungry:
                (void)r.actHungry(m_grid, m_rng, occ);
                break;
            case Rabbit::State::Idle:
                (void)r.actIdle(m_grid, m_rng, occ);
                break;
            case Rabbit::State::Libidinous:
                // Breeding will be added later so for now default to idle behaviour.
                (void)r.actIdle(m_grid, m_rng, occ);
                break;
            case Rabbit::State::Dead:
                break;
        }
    }

    // Dead rabbits are removed at the end of thte step.
    m_rabbits.erase(
        std::remove_if(m_rabbits.begin(), m_rabbits.end(),
                       [](const Rabbit& r){ return r.isDead(); }),
        m_rabbits.end());

    // Population history is updated
    m_rabbitHistory.push_back(rabbitCount());
}