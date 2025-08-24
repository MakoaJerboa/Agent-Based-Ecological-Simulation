#include "Simulation.hpp"

#include <iostream>
#include <ostream>
#include <algorithm>
#include <cmath>

namespace {
    // ANSI codes for coloured output.
    constexpr const char* C_RESET = "\033[0m";     // Reset colour
    constexpr const char* C_GROUND = "\033[33m";   // Ground
    constexpr const char* C_WATER  = "\033[34m";   // Water
    constexpr const char* C_SHRUB  = "\033[32m";   // Shrubbery
    constexpr const char* C_GRASS  = "\033[92m";   // Grass
    constexpr const char* C_RABBIT = "\033[97m";   // Rabbit
    constexpr const char* C_FOX    = "\033[91m";   // Fox
    constexpr const char* C_HAWK   = "\033[95m";   // Hawk
}

// Helper for eating one adjacent rabbit
bool Simulation::eatOneAdjacentRabbit(std::size_t fx, std::size_t fy) {
    for (auto& r : m_rabbits) {
        if (r.isDead()) continue;
        // Ignore hiddens rabbits.
        if (m_grid.tileAt(r.x(), r.y()) == Grid::TileType::Shrubbery) continue;
        if (Fox::isAdjacent(fx, fy, r.x(), r.y())) { 
            r.setDead();
            return true;
        }
    }
    return false;
}

/**
 * @brief Helper function to find nearest fox within rabbit's sense radius.
 * @param rx The x position of the rabbit.
 * @param ry The y position of the rabbit.
 * @param fx The x position of the nearest fox.
 * @param fy The y position of the nearest fox.
 * @param bestD2 The squared distance to the nearest fox.
 * @return True if a fox was found false if not.
 */
bool Simulation::findNearestFox(std::size_t rx, std::size_t ry,
                                std::size_t& fx, std::size_t& fy, int& bestD2) const
{
    bool found = false;
    const int r2 = Rabbit::SenseRadius * Rabbit::SenseRadius;
    int best = r2 + 1;
    std::size_t bx = 0, by = 0;

    for (const auto& f : m_foxes) {
        if (f.isDead()) continue;
        long long dx = (long long)f.x() - (long long)rx;
        long long dy = (long long)f.y() - (long long)ry;
        long long d2 = dx*dx + dy*dy;
        if (d2 <= r2 && d2 < best) { best = (int)d2; bx = f.x(); by = f.y(); found = true; }
    }
    if (found) { fx = bx; fy = by; bestD2 = best; }
    return found;
}

/**
 * @brief Constructor for the simulation class.
 * @param grid The initial grid state.
 * @param useColour Whether to use coloured output.
 * @param outputInterval The interval at which to output the simulation state.
 */
Simulation::Simulation(Grid grid, bool useColour, std::size_t outputInterval)
    : m_grid(std::move(grid)), m_colour(useColour),
      m_outputInterval(outputInterval == 0 ? 1 : outputInterval),
      m_rng(std::random_device{}())
      {}

/**
 * @brief Deterministic constructor for testing.
 * @param grid The initial grid state.
 * @param useColour Whether to use coloured output.
 * @param outputInterval The interval at which to output the simulation state.
 * @param rngSeed The seed for the random number generator.
 */
Simulation::Simulation(Grid grid, bool useColour, std::size_t outputInterval, unsigned rngSeed)
    : m_grid(std::move(grid)), m_colour(useColour),
      m_outputInterval(outputInterval == 0 ? 1 : outputInterval),
      m_rng(rngSeed) {}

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

        // Update fox states and actions.
        stepFoxes();

        // Update hawk states and actions.
        stepHawks();

        // Sample stats each timestep
        if (m_stepCallback) m_stepCallback(t, *this);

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
    // \n used for rows to avoid flicker.
    for (std::size_t y = 0; y < m_grid.height(); ++y) {
        for (std::size_t x = 0; x < m_grid.width(); ++x) {

            // Check if a hawk is present at the current position.
            bool hawkHere = false;
            for (const auto& h : m_hawks) {
                if (!h.isDead() && h.x() == x && h.y() == y) { hawkHere = true; break; }
            }

            if (hawkHere) { // Draw a coloured hawk if present
                if (!m_colour) os << "o>";
                else           os << C_HAWK << "o>" << C_RESET;
                continue;
            }

            // Check if a fox is present at the current position.
            bool foxHere = false;
            for (const auto& f : m_foxes) {
                if (!f.isDead() && f.x() == x && f.y() == y) { foxHere = true; break; }
            }
            if (foxHere) { // Draw a coloured fox if present
                if (!m_colour) os << "\\/";
                else           os << C_FOX << "\\/" << C_RESET;
                continue;
            }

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
       << ", Foxes: " << foxCount()
       << ", Hawks: " << hawkCount()
       << ", t = " << currentStep << "/" << totalSteps
       << std::endl; // Flush output
}

// Helper function to count the number of foxes.
std::size_t Simulation::foxCount() const noexcept {
    std::size_t n = 0;
    for (const auto& f : m_foxes) if (!f.isDead()) ++n;
    return n;
}

/// Helper function to count the number of hawks.
std::size_t Simulation::hawkCount() const noexcept {
    std::size_t n = 0;
    for (const auto& h : m_hawks) if (!h.isDead()) ++n;
    return n;
}

// Helper function to check if a cell is occupied by any rabbit.
bool Simulation::isOccupiedByRabbit(std::size_t x, std::size_t y) const {
    for (const auto& r : m_rabbits)
        if (!r.isDead() && r.x() == x && r.y() == y) return true;
    return false;
}

// Helper function to check if a cell is occupied by any fox except itself.
bool Simulation::isOccupiedByFox(std::size_t x, std::size_t y, std::optional<std::size_t> exceptIdx) const {
    for (std::size_t i = 0; i < m_foxes.size(); ++i) {
        if (exceptIdx && *exceptIdx == i) continue;
        const auto& f = m_foxes[i];
        if (!f.isDead() && f.x() == x && f.y() == y) return true;
    }
    return false;
}

// Helper function to check if a cell is occupied by any hawk.
bool Simulation::isOccupiedByHawk(std::size_t x, std::size_t y,
                                  std::optional<std::size_t> ignore) const {
    for (std::size_t k = 0; k < m_hawks.size(); ++k) {
        if (ignore && *ignore == k) continue;
        const auto& h = m_hawks[k];
        if (!h.isDead() && h.x() == x && h.y() == y) return true;
    }
    return false;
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

/// Check if a rabbit is present at the given coordinates.
std::optional<std::size_t>
Simulation::rabbitIndexAt(std::size_t x, std::size_t y,
                          std::optional<std::size_t> ignore) const {
    for (std::size_t i = 0; i < m_rabbits.size(); ++i) {
        if (ignore && *ignore == i) continue;
        const auto& r = m_rabbits[i];
        if (!r.isDead() && r.x() == x && r.y() == y) return i;
    }
    return std::nullopt;
}

/// Check if a fox is present at the given coordinates.
std::optional<std::size_t>
Simulation::foxIndexAt(std::size_t x, std::size_t y,
                       std::optional<std::size_t> ignore) const {
    for (std::size_t i = 0; i < m_foxes.size(); ++i) {
        if (ignore && *ignore == i) continue;
        const auto& r = m_foxes[i];
        if (!r.isDead() && r.x() == x && r.y() == y) return i;
    }
    return std::nullopt;
}

/// Check if a hawk is present at the given coordinates.
std::optional<std::size_t>
Simulation::hawkIndexAt(std::size_t x, std::size_t y,
                       std::optional<std::size_t> ignore) const {
    for (std::size_t i = 0; i < m_hawks.size(); ++i) {
        if (ignore && *ignore == i) continue;
        const auto& r = m_hawks[i];
        if (!r.isDead() && r.x() == x && r.y() == y) return i;
    }
    return std::nullopt;
}

/// Check if a cell is occupied by any rabbit.
bool Simulation::isOccupied(std::size_t x, std::size_t y) const {
    return rabbitIndexAt(x, y).has_value(); // Returns true if a rabbit is present.
}

/**
 * @brief Attempt mating for a libidinous rabbit.
 * @param i The index of the rabbit attempting to mate.
 * @param newborns A vector to store any newborn rabbits produced.
 */
void Simulation::attemptMating(std::size_t i, std::vector<Rabbit>& newborns) {
    Rabbit& self = m_rabbits[i];
    if (!self.readyToAct()) return;

    // Check if the rabbit is in a valid position to mate.
    Rabbit::OccupancyQuery occExceptSelf = [&](std::size_t x, std::size_t y) {
        return isOccupiedExcept(x, y, i);
    };

    // Find closest compatible mate
    bool found = false;
    std::size_t mx = 0, my = 0;
    std::size_t mateIdx = std::numeric_limits<std::size_t>::max();
    int bestD2 = std::numeric_limits<int>::max();

    // Check entire sense radius for potential mates.
    self.forEachInSenseRadius(m_grid, [&](std::size_t x, std::size_t y, int d2) {
        if (d2 >= bestD2) return;
        auto j = rabbitIndexAt(x, y, i);
        if (!j) return;
        const Rabbit& other = m_rabbits[*j];
        // Compare mates and check for compatibility
        if (other.isDead() || other.state() != Rabbit::State::Libidinous) return;
        // If a better mate is found, update the best match.
        found   = true;
        bestD2  = d2;
        mx      = x;  my = y;
        mateIdx = *j;
    });

    if (!found) {
        // If no options found, default to idle behaviour.
        (void)self.actIdle(m_grid, m_rng, occExceptSelf);
        return;
    }

    bool produced = false;

    // If not adjacent yet, take a step towards the mate.
    if (!Rabbit::isAdjacent(self.x(), self.y(), mx, my)) {
        std::array<std::pair<int,int>,4> dirs{{ {+1,0},{-1,0},{0,+1},{0,-1} }};
        std::sort(dirs.begin(), dirs.end(), [&](auto a, auto b){
            const long long nxA = static_cast<long long>(self.x()) + a.first;
            const long long nyA = static_cast<long long>(self.y()) + a.second;
            const long long d2A = (static_cast<long long>(mx) - nxA) * (static_cast<long long>(mx) - nxA)
                                + (static_cast<long long>(my) - nyA) * (static_cast<long long>(my) - nyA);

            const long long nxB = static_cast<long long>(self.x()) + b.first;
            const long long nyB = static_cast<long long>(self.y()) + b.second;
            const long long d2B = (static_cast<long long>(mx) - nxB) * (static_cast<long long>(mx) - nxB)
                                + (static_cast<long long>(my) - nyB) * (static_cast<long long>(my) - nyB);

            return d2A < d2B;
        });

        for (auto [dx, dy] : dirs) {
            if (self.tryStep(dx, dy, m_grid, occExceptSelf)) break;
        }
    }

    // If now adjacent, attempt to produce offspring this action.
    if (!self.isDead() && mateIdx != std::numeric_limits<std::size_t>::max()
        && Rabbit::isAdjacent(self.x(), self.y(),
                              m_rabbits[mateIdx].x(), m_rabbits[mateIdx].y()))
        {
        // Check if there is a valid spot to place the baby.
        auto validBabyPosition = [&](std::size_t x, std::size_t y) -> bool {
            if (x >= m_grid.width() || y >= m_grid.height()) return false;
            const auto t = m_grid.tileAt(x, y);
            if (t == Grid::TileType::Water) return false;
            if (isOccupied(x, y)) return false;
            return true;
        };

        // Collect valid birth tiles adjacent to either parent (no water, not occupied)
        std::vector<std::pair<std::size_t,std::size_t>> candidates;
        auto collectAdj = [&](const Rabbit& r){
            constexpr std::pair<int,int> dirs[4]{{+1,0},{-1,0},{0,+1},{0,-1}};
            for (auto [dx,dy] : dirs) {
                long long nx = (long long)r.x() + dx, ny = (long long)r.y() + dy;
                if (nx >= 0 && ny >= 0 && validBabyPosition((std::size_t)nx, (std::size_t)ny))
                    candidates.emplace_back((std::size_t)nx, (std::size_t)ny);
            }
        };
        collectAdj(self);
        collectAdj(m_rabbits[mateIdx]);

        // If found valid candidates, pick one
        if (!candidates.empty()) {
            // Pick random birth tile
            std::uniform_int_distribution<std::size_t> pick(0, candidates.size()-1);
            auto [bx, by] = candidates[pick(m_rng)];

            // Create baby and add after loop
            Rabbit baby = Rabbit::makeOffspring(self, m_rabbits[mateIdx], bx, by, m_rng);
            newborns.push_back(baby);

            // Parents should perform an action, reset libido and lose energy.
            self.resetLibido();
            self.setEnergy(self.energy() - 0.4);
            if (self.energy() <= 0.0) self.setDead();
            self.resetWaitTime();

            // Reset partner's state
            Rabbit& partner = m_rabbits[mateIdx];
            if (!partner.isDead()) {
                partner.resetLibido();
                partner.setEnergy(partner.energy() - 0.4);
                if (partner.energy() <= 0.0) partner.setDead();
                partner.resetWaitTime();
            }
        }
    }

    // Rabbit's action should be consumed.
    self.resetWaitTime();
}

/**
 * @brief Attempt mating for a libidinous fox.
 * @param i The index of the fox attempting to mate.
 * @param newborns A vector to store any newborn foxes produced.
 */
void Simulation::attemptMatingFox(std::size_t i, std::vector<Fox>& newborns) {
    Fox& self = m_foxes[i];
    if (!self.readyToAct()) return;

    // Occupancy excluding fox and avoid rabbits and hawks.
    Fox::OccupancyQuery occExceptSelf = [&](std::size_t x, std::size_t y) {
        return isOccupiedByRabbit(x, y) || isOccupiedByFox(x, y, i) || isOccupiedByHawk(x, y);
    };

    // Find closest compatible mate
    bool found = false;
    std::size_t mx = 0, my = 0;
    std::size_t mateIdx = std::numeric_limits<std::size_t>::max();
    int bestD2 = std::numeric_limits<int>::max();

    self.forEachInSenseRadius(m_grid, [&](std::size_t x, std::size_t y, int d2) {
        if (d2 >= bestD2) return;
        auto j = foxIndexAt(x, y, i);
        if (!j) return;
        const Fox& other = m_foxes[*j];
        if (other.isDead() || other.state() != Fox::State::Libidinous) return;
        found = true; bestD2 = d2; mx = x; my = y; mateIdx = *j;
    });

    if (!found) { (void)self.actIdle(m_grid, m_rng, occExceptSelf); return; }

    // Step toward mate if not adjacent
    if (!Fox::isAdjacent(self.x(), self.y(), mx, my)) {
        std::array<std::pair<int,int>,4> dirs{{ {+1,0},{-1,0},{0,+1},{0,-1} }};
        std::sort(dirs.begin(), dirs.end(), [&](auto a, auto b){
            const long long nxA = (long long)self.x() + a.first;
            const long long nyA = (long long)self.y() + a.second;
            const long long d2A = ((long long)mx - nxA)*((long long)mx - nxA)
                                + ((long long)my - nyA)*((long long)my - nyA);
            const long long nxB = (long long)self.x() + b.first;
            const long long nyB = (long long)self.y() + b.second;
            const long long d2B = ((long long)mx - nxB)*((long long)mx - nxB)
                                + ((long long)my - nyB)*((long long)my - nyB);
            return d2A < d2B;
        });
        for (auto [dx, dy] : dirs) {
            if (self.tryStep(dx, dy, m_grid, occExceptSelf)) break;
        }
    }

    // If adjacent now, try to produce offspring
    if (!self.isDead() && mateIdx != std::numeric_limits<std::size_t>::max()
        && Fox::isAdjacent(self.x(), self.y(), m_foxes[mateIdx].x(), m_foxes[mateIdx].y())) {

        auto validBabyPosition = [&](std::size_t x, std::size_t y) -> bool {
            if (x >= m_grid.width() || y >= m_grid.height()) return false;
            const auto t = m_grid.tileAt(x, y);
            if (t == Grid::TileType::Water)     return false; // Foxes can't stand in water.
            if (t == Grid::TileType::Shrubbery) return false; // Foxes can’t stand in bushes.
            if (isOccupiedByRabbit(x, y) || isOccupiedByFox(x, y) || isOccupiedByHawk(x, y)) return false;
            return true;
        };

        std::vector<std::pair<std::size_t,std::size_t>> candidates;
        auto collectAdj = [&](const Fox& r){
            constexpr std::pair<int,int> dirs[4]{{+1,0},{-1,0},{0,+1},{0,-1}};
            for (auto [dx,dy] : dirs) {
                long long nx = (long long)r.x() + dx, ny = (long long)r.y() + dy;
                if (nx >= 0 && ny >= 0 && validBabyPosition((std::size_t)nx, (std::size_t)ny))
                    candidates.emplace_back((std::size_t)nx, (std::size_t)ny);
            }
        };
        collectAdj(self);
        collectAdj(m_foxes[mateIdx]);

        if (!candidates.empty()) {
            std::uniform_int_distribution<std::size_t> pick(0, candidates.size()-1);
            auto [bx, by] = candidates[pick(m_rng)];

            Fox baby = Fox::makeOffspring(self, m_foxes[mateIdx], bx, by, m_rng);
            newborns.push_back(baby);

            self.resetLibido();
            self.setEnergy(self.energy() - 0.4);
            if (self.energy() <= 0.0) self.setDead();
            self.resetWaitTime();

            Fox& partner = m_foxes[mateIdx];
            if (!partner.isDead()) {
                partner.resetLibido();
                partner.setEnergy(partner.energy() - 0.4);
                if (partner.energy() <= 0.0) partner.setDead();
                partner.resetWaitTime();
            }
        }
    }

    self.resetWaitTime(); // Consume action from breeding
}

/// Attempt making for a libidinous hawk
void Simulation::attemptMatingHawk(std::size_t i, std::vector<Hawk>& newborns) {
    Hawk& self = m_hawks[i];
    if (!self.readyToAct()) return;

    // Hawks can be on any unoccupied tile.
    Hawk::OccupancyQuery occExceptSelf = [&](std::size_t x, std::size_t y) {
        return isOccupiedByRabbit(x, y) || isOccupiedByFox(x, y) || isOccupiedByHawk(x, y, i);
    };

    // Find closest compatible mate
    bool found = false;
    std::size_t mx = 0, my = 0;
    std::size_t mateIdx = std::numeric_limits<std::size_t>::max();
    int bestD2 = std::numeric_limits<int>::max();

    self.forEachInSenseRadius(m_grid, [&](std::size_t x, std::size_t y, int d2) {
        if (d2 >= bestD2) return;
        auto j = hawkIndexAt(x, y, i);
        if (!j) return;
        const Hawk& other = m_hawks[*j];
        if (other.isDead() || other.state() != Hawk::State::Libidinous) return;
        found   = true;
        bestD2  = d2;
        mx      = x;  my = y;
        mateIdx = *j;
    });

    if (!found) { (void)self.actIdle(m_grid, m_rng, occExceptSelf); return; }

    // Step toward mate if not adjacent
    if (!Hawk::isAdjacent(self.x(), self.y(), mx, my)) {
        std::array<std::pair<int,int>,4> dirs{{ {+1,0},{-1,0},{0,+1},{0,-1} }};
        std::sort(dirs.begin(), dirs.end(), [&](auto a, auto b){
            const long long nxA = (long long)self.x() + a.first;
            const long long nyA = (long long)self.y() + a.second;
            const long long d2A = ((long long)mx - nxA)*((long long)mx - nxA)
                                + ((long long)my - nyA)*((long long)my - nyA);
            const long long nxB = (long long)self.x() + b.first;
            const long long nyB = (long long)self.y() + b.second;
            const long long d2B = ((long long)mx - nxB)*((long long)mx - nxB)
                                + ((long long)my - nyB)*((long long)my - nyB);
            return d2A < d2B;
        });
        for (auto [dx, dy] : dirs) {
            if (self.tryStep(dx, dy, m_grid, occExceptSelf)) break;
        }
    }

    // If adjacent try to mate
    if (!self.isDead() && mateIdx != std::numeric_limits<std::size_t>::max()
        && Hawk::isAdjacent(self.x(), self.y(), m_hawks[mateIdx].x(), m_hawks[mateIdx].y())) {

        // Hawks can place babies on any open tile.
        auto validBabyPosition = [&](std::size_t x, std::size_t y) -> bool {
            if (x >= m_grid.width() || y >= m_grid.height()) return false;
            if (isOccupiedByRabbit(x, y) || isOccupiedByFox(x, y) || isOccupiedByHawk(x, y)) return false;
            return true;
        };

        std::vector<std::pair<std::size_t,std::size_t>> candidates;
        auto collectAdj = [&](const Hawk& r){
            constexpr std::pair<int,int> dirs[4]{{+1,0},{-1,0},{0,+1},{0,-1}};
            for (auto [dx,dy] : dirs) {
                long long nx = (long long)r.x() + dx, ny = (long long)r.y() + dy;
                if (nx >= 0 && ny >= 0 && validBabyPosition((std::size_t)nx, (std::size_t)ny))
                    candidates.emplace_back((std::size_t)nx, (std::size_t)ny);
            }
        };
        collectAdj(self);
        collectAdj(m_hawks[mateIdx]);

        if (!candidates.empty()) {
            std::uniform_int_distribution<std::size_t> pick(0, candidates.size()-1);
            auto [bx, by] = candidates[pick(m_rng)];

            Hawk baby = Hawk::makeOffspring(self, m_hawks[mateIdx], bx, by, m_rng);
            newborns.push_back(baby);

            self.resetLibido();
            self.setEnergy(self.energy() - 0.4);
            if (self.energy() <= 0.0) self.setDead();
            self.resetWaitTime();

            Hawk& partner = m_hawks[mateIdx];
            if (!partner.isDead()) {
                partner.resetLibido();
                partner.setEnergy(partner.energy() - 0.4);
                if (partner.energy() <= 0.0) partner.setDead();
                partner.resetWaitTime();
            }
        }
    }

    self.resetWaitTime(); // consume action
}

/**
 * @brief Advance the state of all rabbits by one timestep.
 */
void Simulation::stepRabbits() {
    // Updates each rabbits internal stats each step.
    for (auto& r : m_rabbits) r.update();

    // Store newborn rabbits
    std::vector<Rabbit> newborns;

    // Iterates through each rabbit
    for (std::size_t i = 0; i < m_rabbits.size(); ++i) {
        Rabbit& r = m_rabbits[i];
        if (r.isDead()) continue; // Dead rabbits don't act

        // Ensures rabbits cannot move into spaces occupied by other animals.
        Rabbit::OccupancyQuery occ = [&](std::size_t x, std::size_t y){
            return isOccupiedExcept(x, y, i) || isOccupiedByFox(x, y) || isOccupiedByHawk(x, y);
        };

        // Provide the predator query
        Rabbit::PredatorQuery predQuery = [&](std::size_t rx, std::size_t ry,
                                          std::size_t& px, std::size_t& py, int& d2){
            return this->findNearestPredator(rx, ry, px, py, d2);
        };

        // Update threat status.
        r.updateThreat(predQuery);

        // Selects and stores current state of the rabbit.
        Rabbit::State s = r.checkState();
        r.setState(s);

        // Choose action based on current state of rabbit.
        switch (s) {
            case Rabbit::State::Scared:
                (void)r.actScared(m_grid, m_rng, occ, predQuery);
                break;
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
                attemptMating(i, newborns);
                break;
            case Rabbit::State::Dead:
                break;
        }
    }

    /// Add newborn rabbits to the simulation.
    if (!newborns.empty()) {
        m_rabbits.insert(m_rabbits.end(), newborns.begin(), newborns.end());
    }

    // Dead rabbits are removed at the end of the step.
    m_rabbits.erase(
        std::remove_if(m_rabbits.begin(), m_rabbits.end(),
                       [](const Rabbit& r){ return r.isDead(); }),
        m_rabbits.end());

    // Population history is updated
    m_rabbitHistory.push_back(rabbitCount());
}

/**
 * @brief Helper function to find nearest live rabbit.
 * @param px The x position of the predator.
 * @param py The y position of the predator.
 * @param rx The x position of the nearest rabbit.
 * @param ry The y position of the nearest rabbit.
 * @param r The distance of the search radius.
 * @param bestD2 The squared distance to the nearest rabbit.
 * @return True if a rabbit was found false if not.
 */
bool Simulation::findNearestLiveRabbit(std::size_t px, std::size_t py, int r,
                                       std::size_t& rx, std::size_t& ry, int& bestD2) const
{
    bool found = false;
    const int r2 = r * r;
    int best = r2 + 1;
    std::size_t bx = 0, by = 0;

    for (const auto& r : m_rabbits) {
        if (r.isDead()) continue;
        // Predators should not be able to sense hidden rabbits.
        if (m_grid.tileAt(r.x(), r.y()) == Grid::TileType::Shrubbery) continue;

        long long dx = (long long)r.x() - (long long)px;
        long long dy = (long long)r.y() - (long long)py;
        long long d2 = dx*dx + dy*dy;
        if (d2 <= r2 && d2 < best) { best = (int)d2; bx = r.x(); by = r.y(); found = true; }
    }
    if (found) { rx = bx; ry = by; bestD2 = best; }
    return found;
}


/**
 * @brief Advance the state of all foxes by one timestep.
 */
void Simulation::stepFoxes() {
    // Define hunt API for foxes
    Fox::HuntAPI api{
        [this](std::size_t fx, std::size_t fy,
            std::size_t& rx, std::size_t& ry, int& d2) {
            return this->findNearestLiveRabbit(fx, fy, Fox::SenseRadius, rx, ry, d2);
        },
        [this](std::size_t fx, std::size_t fy) {
            return this->eatOneAdjacentRabbit(fx, fy);
        }
    };

    // Vector to hold newly created fox offspring
    std::vector<Fox> newbornFoxes;

    // Updates each foxes internal stats each step.
    for (auto& f : m_foxes) f.update();

    // Iterates through each fox
    for (std::size_t i = 0; i < m_foxes.size(); ++i) {
        Fox& f = m_foxes[i];
        if (f.isDead()) continue; // Dead foxes don't act

        // Ensures foxes cannot move into spaces occupied by other animals.
        Fox::OccupancyQuery occ = [&](std::size_t x, std::size_t y){
            return isOccupiedByRabbit(x, y) || isOccupiedByFox(x, y, i) || isOccupiedByHawk(x, y);
        };

        // Selects and stores current state of the fox.
        Fox::State s = f.checkState();
        f.setState(s);

        // Choose action based on current state of fox.
        switch (s) {
            case Fox::State::Thirsty:
                (void)f.actThirsty(m_grid, m_rng, occ);
                break;
            case Fox::State::Hungry:
                (void)f.actHungry(m_grid, m_rng, occ, api);
                break;
            case Fox::State::Idle:
                (void)f.actIdle(m_grid, m_rng, occ);
                break;
            case Fox::State::Libidinous:
                attemptMatingFox(i, newbornFoxes);
                break;
            case Fox::State::Dead:
                break;
            }
        }

    // If any new foxes were born, add them to the simulation.
    if (!newbornFoxes.empty()) {
        m_foxes.insert(m_foxes.end(), newbornFoxes.begin(), newbornFoxes.end());
    }

    // Dead foxes are removed at the end of the step.
    m_foxes.erase(
        std::remove_if(m_foxes.begin(), m_foxes.end(),
                       [](const Fox& f){ return f.isDead(); }),
        m_foxes.end());
}

/**
 * @brief Advance the state of all hawks by one timestep.
 */
void Simulation::stepHawks() {
    // Define hunt API for hawks
    Hawk::HuntAPI api{
        [this](std::size_t hx, std::size_t hy,
            std::size_t& rx, std::size_t& ry, int& d2) {
            return this->findNearestLiveRabbit(hx, hy, Hawk::SenseRadius, rx, ry, d2);
        },
        [this](std::size_t hx, std::size_t hy) {
            return this->eatOneAdjacentRabbit(hx, hy);
        }
    };

    /// Vector to hold newly created hawk offspring
    std::vector<Hawk> newbornHawks;

    // Updates each hawks internal stats each step.
    for (auto& h : m_hawks) h.update();

    // Iterates through each hawk
    for (std::size_t i = 0; i < m_hawks.size(); ++i) {
        Hawk& h = m_hawks[i];
        if (h.isDead()) continue; // Dead hawks don't act


        // Ensure hawks can't move into spaces occupied by other animals.
        Hawk::OccupancyQuery occ = [&](std::size_t x, std::size_t y){
            return isOccupiedByRabbit(x, y)
                || isOccupiedByFox(x, y)
                || isOccupiedByHawk(x, y, i);
        };

        // Selects and stores current state of the hawk.
        Hawk::State s = h.checkState();
        h.setState(s);

        // Choose action based on current state of hawk.
        switch (s) {
            case Hawk::State::Thirsty:
                (void)h.actThirsty(m_grid, m_rng, occ);
                break;
            case Hawk::State::Hungry:
                (void)h.actHungry(m_grid, m_rng, occ, api);
                break;
            case Hawk::State::Idle:
                (void)h.actIdle(m_grid, m_rng, occ);
                break;
            case Hawk::State::Libidinous:
                attemptMatingHawk(i, newbornHawks);
                break;
            case Hawk::State::Dead:
                break;
            }
        }

    // If any new hawks were born, add them to the simulation.
    if (!newbornHawks.empty()) {
    m_hawks.insert(m_hawks.end(), newbornHawks.begin(), newbornHawks.end());
    }

    // Dead hawks are removed at the end of the step.
    m_hawks.erase(
        std::remove_if(m_hawks.begin(), m_hawks.end(),
                       [](const Hawk& h){ return h.isDead(); }),
        m_hawks.end());
}

/**
 * @brief Helper function to find nearest predator (fox or hawk) within rabbit's sense radius.
 * @param rx The x position of the rabbit.
 * @param ry The y position of the rabbit.
 * @param px The x position of the nearest predator.
 * @param py The y position of the nearest predator.
 * @param bestD2 The squared distance to the nearest predator.
 * @return True if a predator was found, false otherwise.
 */
bool Simulation::findNearestPredator(std::size_t rx, std::size_t ry,
                                     std::size_t& px, std::size_t& py, int& bestD2) const {
    const int r2 = Rabbit::SenseRadius * Rabbit::SenseRadius;
    bool found = false;
    int best = r2 + 1;
    std::size_t bx = 0, by = 0;

    auto consider = [&](std::size_t x, std::size_t y){
        long long dx = (long long)x - (long long)rx;
        long long dy = (long long)y - (long long)ry;
        long long d2 = dx*dx + dy*dy;
        if (d2 <= r2 && d2 < best) { best = (int)d2; bx = x; by = y; found = true; }
    };

    for (const auto& f : m_foxes)  if (!f.isDead()) consider(f.x(), f.y());
    for (const auto& h : m_hawks)  if (!h.isDead()) consider(h.x(), h.y());

    if (found) { px = bx; py = by; bestD2 = best; }
    return found;
}

/// @brief Set the step callback for the simulation.
/// @param cb The callback to invoke on each simulation step.
void Simulation::setStepCallback(StepCallback cb) { m_stepCallback = std::move(cb); }