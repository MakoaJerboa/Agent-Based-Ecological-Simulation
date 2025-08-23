#include "Rabbit.hpp"
#include "Grid.hpp"
#include <algorithm>
#include <array>
#include <random>
#include <functional>
#include <cmath>
#include <climits>

// Helpers to sanitise values.
double Rabbit::clamp01(double v) {
    return std::max(0.0, std::min(1.0, v)); // Ensure value is 0-1.
}

double Rabbit::thruClamp01(double v) {
    if (v < 0.0 || v > 1.0) return clamp01(v); // Clamp values outside 0-1.
    return v; // Pass through values 0-1.
}

// Initialise Rabbit.
Rabbit::Rabbit(std::size_t x,
               std::size_t y,
               int actionDelay,
               double energyThreshold,
               double thirstThreshold,
               double libidoThreshold,
               double libidoGainPerStep,
               double restlessness,
               double energy,
               double thirst,
               double libido,
               int waitTime,
               State state)
    : m_x(x), m_y(y),
      m_actionDelay(actionDelay < 0 ? 0 : actionDelay),
      m_waitTime(waitTime < 0 ? 0 : waitTime),
      m_energy(thruClamp01(energy)),
      m_thirst(thruClamp01(thirst)),
      m_libido(thruClamp01(libido)),
      m_energyThreshold(thruClamp01(energyThreshold)),
      m_thirstThreshold(thruClamp01(thirstThreshold)),
      m_libidoThreshold(thruClamp01(libidoThreshold)),
      m_libidoGain(thruClamp01(libidoGainPerStep)),
      m_restlessness(thruClamp01(restlessness)),
      m_state(state)
{}

// Update Rabbit's state each timestep.
void Rabbit::update() {
    if (m_state == State::Dead) return;

    // Update internal meters each step.
    m_thirst = clamp01(m_thirst + ThirstGainPerStep);
    m_energy = clamp01(m_energy - MetabolicEnergyLoss);

    // Libido grows only when thirst and energy thresholds are met.
    if (m_thirst < m_thirstThreshold && m_energy > m_energyThreshold) {
        m_libido = clamp01(m_libido + m_libidoGain);
    }

    // Check and mark dead if necessary.
    checkAndMarkDead();

    // Wait for the specified time.
    if (m_waitTime > 0) --m_waitTime;
}

// Check if Rabbit is ready to act.
bool Rabbit::readyToAct() const { return m_state != State::Dead && m_waitTime == 0; }
void Rabbit::consumeAction() { m_waitTime = m_actionDelay; }

// Idle behaviours
bool Rabbit::validDestination(std::size_t nx, std::size_t ny, 
    const Grid& grid, const OccupancyQuery& isOccupied) const {
    if (nx >= grid.width() || ny >= grid.height()) return false; // OOB destinations are invalid
    if (grid.tileAt(nx, ny) == Grid::TileType::Water) return false; // Water tiles are invalid
    if (isOccupied && isOccupied(nx, ny)) return false; // Occupied cells are invalid
    return true;
}

/**
 * @brief Perform the idle action for the rabbit.
 * @param grid The grid the rabbit is on.
 * @param rng The random number generator.
 * @param isOccupied A query function to check if a cell is occupied.
 * @return True if the rabbit moved, false otherwise.
 **/
bool Rabbit::actIdle(const Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied) {
    if (!readyToAct()) return false;

    // Decide whether to move this action
    std::uniform_real_distribution<double> U(0.0, 1.0);
    const bool wantsMove = (U(rng) < m_restlessness);

    bool moved = false;
    if (wantsMove) {
        // Try to move in the 4 cardinal directions.
        std::array<std::pair<int,int>,4> dirs{{ {+1,0},{-1,0},{0,+1},{0,-1} }};
        std::shuffle(dirs.begin(), dirs.end(), rng);

        // Try each direction until finding a valid move.
        for (auto [dx, dy] : dirs) {
            const std::size_t nx = static_cast<std::size_t>(static_cast<long long>(m_x) + dx);
            const std::size_t ny = static_cast<std::size_t>(static_cast<long long>(m_y) + dy);
            if (validDestination(nx, ny, grid, isOccupied)) {
                // Move to the valid cell and lose energy.
                m_x = nx; m_y = ny;
                m_energy = clamp01(m_energy - MovementEnergyPenalty);
                checkAndMarkDead();
                moved = true;
                break;
            }
        }
        // If no moves are valid, stay in place.
    }

    // Take an action and return whether the rabbit moved.
    consumeAction();
    return moved;
}

// Convenience Overload for idle actions.
bool Rabbit::actIdle(const Grid& grid, std::mt19937& rng) {
    return actIdle(grid, rng, OccupancyQuery{});
}

// Checks if a cell is within the rabbit's sense radius.
bool Rabbit::inSenseRadius(std::size_t tx, std::size_t ty) const {
    const long long dx = static_cast<long long>(tx) - static_cast<long long>(m_x);
    const long long dy = static_cast<long long>(ty) - static_cast<long long>(m_y);
    const long long dist2 = dx*dx + dy*dy;
    const long long r2 = static_cast<long long>(SenseRadius) * static_cast<long long>(SenseRadius);
    return dist2 <= r2; // Returns true if cell in sense radius.
}

/**
 * @brief Calls a handler for each cell in the rabbit's sense radius.
 * @param grid The grid the rabbit is on.
 * @param visit The handler to call for each cell.
 **/
void Rabbit::forEachInSenseRadius(const Grid& grid, const CellHandler& visit) const {
    // If handler is not valid, return early.
    if (!visit) return;

    // Reject zero values to avoid underflow when subtracting
    if (grid.width() == 0 || grid.height() == 0) return;

    // Calculate the bounds of the sense radius.
    const std::size_t r = static_cast<std::size_t>(SenseRadius);

    // Ensure search radius is in bounds.
    const std::size_t x0 = (m_x > r) ? (m_x - r) : 0;
    const std::size_t y0 = (m_y > r) ? (m_y - r) : 0;
    const std::size_t x1 = std::min<std::size_t>(m_x + r, grid.width()  - 1);
    const std::size_t y1 = std::min<std::size_t>(m_y + r, grid.height() - 1);

    // Iterate over all cells in the sense radius.
    for (std::size_t y = y0; y <= y1; ++y) {
        for (std::size_t x = x0; x <= x1; ++x) {
            // Calculate the distance
            const long long dx = static_cast<long long>(x) - static_cast<long long>(m_x);
            const long long dy = static_cast<long long>(y) - static_cast<long long>(m_y);

            // Calculate the squared distance and compare to squared radius
            const long long dist2 = dx*dx + dy*dy;
            const long long r2 = static_cast<long long>(SenseRadius) * static_cast<long long>(SenseRadius);

            // Check if cell is within sense radius
            if (dist2 <= r2) {
                // Call the handler with the cell coordinates and distance squared
                visit(x, y, static_cast<int>(dist2));
            }
        }
    }
}

// Checks the rabbit's state (hunger, energy etc.)
Rabbit::State Rabbit::checkState() const {
    if (m_state == State::Dead) return State::Dead;
    if (m_predatorNearby && !(m_thirst >= CriticalThirst || m_energy <= CriticalHunger))
    return State::Scared;
    if (m_thirst > m_thirstThreshold) return State::Thirsty;
    if (m_energy <= m_energyThreshold) return State::Hungry;
    if (m_libido > m_libidoThreshold) return State::Libidinous;
    return State::Idle;
}

// Checks if two cells are adjacent
bool Rabbit::isAdjacent(std::size_t ax, std::size_t ay,
                        std::size_t bx, std::size_t by) {
    const long long dx = static_cast<long long>(ax) - static_cast<long long>(bx);
    const long long dy = static_cast<long long>(ay) - static_cast<long long>(by);
    return (std::llabs(dx) + std::llabs(dy)) == 1;
}

// Finds the nearest water tile.
bool Rabbit::findNearestWater(const Grid& grid,
                              std::size_t& outX, std::size_t& outY, int& outDist2) const {
    bool found = false; // Return false if no water is found.
    int best = std::numeric_limits<int>::max();
    forEachInSenseRadius(grid, [&](std::size_t x, std::size_t y, int d2){
        if (grid.tileAt(x,y) == Grid::TileType::Water) {
            if (d2 < best) { best = d2; outX = x; outY = y; outDist2 = d2; found = true; }
        }
    });
    return found;
}

// Finds the nearest edible grass tile.
bool Rabbit::findNearestGrass(const Grid& grid,
                              std::size_t& outX, std::size_t& outY, int& outDist2) const {
    bool found = false; // Return false if no grass is found.
    int best = std::numeric_limits<int>::max();
    forEachInSenseRadius(grid, [&](std::size_t x, std::size_t y, int d2){
        if (grid.tileAt(x,y) == Grid::TileType::Grass && grid.isGrassActive(x,y)) {
            if (d2 < best) { best = d2; outX = x; outY = y; outDist2 = d2; found = true; }
        }
    });
    return found;
}

/**
 * @brief Thirsty behaviour for the rabbit
 * @param grid The grid the rabbit is on.
 * @param rng Random number generator for any stochastic behaviour.
 * @param isOccupied Query function to check if a cell is occupied.
 */
bool Rabbit::actThirsty(const Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied) {
    if (!readyToAct()) return false;

    bool moved = false;
    bool drank = false;

    // Look for nearest water within sense radius.
    std::size_t wx = 0, wy = 0; int d2 = 0;
    const bool hasWater = findNearestWater(grid, wx, wy, d2);

    if (!hasWater) {
        // If no water is in range, move randomly and return early.
        return moved = stepRandomly(grid, rng, isOccupied);
    }

    // If adjacent to water then drink without moving.
    if (isAdjacent(m_x, m_y, wx, wy)) {
        m_thirst = 0.0; // Thirst should be reset from drinking.
        drank = true; // Mark that the rabbit drank water.
        consumeAction();
        return true; // Action was taken so return true.
    }

    // If not adjacent to water, move to the closest water tile.
    // Uses same logic as hunger path finding.
    std::array<std::pair<int,int>,4> dirs{{ {+1,0},{-1,0},{0,+1},{0,-1} }};
    std::sort(dirs.begin(), dirs.end(), [&](auto a, auto b){
        const long long nxA = static_cast<long long>(m_x) + a.first;
        const long long nyA = static_cast<long long>(m_y) + a.second;
        const long long dxA = static_cast<long long>(wx) - nxA;
        const long long dyA = static_cast<long long>(wy) - nyA;
        const long long dist2A = dxA*dxA + dyA*dyA;

        const long long nxB = static_cast<long long>(m_x) + b.first;
        const long long nyB = static_cast<long long>(m_y) + b.second;
        const long long dxB = static_cast<long long>(wx) - nxB;
        const long long dyB = static_cast<long long>(wy) - nyB;
        const long long dist2B = dxB*dxB + dyB*dyB;

        return dist2A < dist2B;
    });

    // Move to valid positions the same as for hunger.
    for (auto [dx, dy] : dirs) {
        const std::size_t nx = static_cast<std::size_t>(static_cast<long long>(m_x) + dx);
        const std::size_t ny = static_cast<std::size_t>(static_cast<long long>(m_y) + dy);
        if (validDestination(nx, ny, grid, isOccupied)) { 
            m_x = nx; m_y = ny;
            m_energy = clamp01(m_energy - MovementEnergyPenalty);
            moved = true;
            break;
        }
    }

    // If the move killed the rabbit, skip drinking
    checkAndMarkDead();

    // If moving places the rabbit adjacent to water, it may drink in the same action.
    if (moved && !isDead() && isAdjacent(m_x, m_y, wx, wy)) {
        m_thirst = 0.0;
        drank = true; // Mark that the rabbit drank water.
    }

    consumeAction();
    return moved || drank; // Return true if the rabbit moved or drank.
}

/**
 * @brief Hungry behaviour for the rabbit.
 * @param grid The grid the rabbit is on.
 * @param rng Random number generator for any stochastic behaviour.
 * @param isOccupied Query function to check if a cell is occupied.
 */
bool Rabbit::actHungry(Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied) {
    if (!readyToAct()) return false;

    // Look for nearest food within sense radius. 
    std::size_t gx = 0, gy = 0; int d2 = 0;
    const bool hasFood = findNearestGrass(grid, gx, gy, d2);

    bool moved = false;
    bool ate   = false;

    if (!hasFood) {
        // If no food in range then idle and return early.
        moved = stepRandomly(grid, rng, isOccupied);
        return moved;
    }

    // If adjacent to food then eat without moving.
    if (isAdjacent(m_x, m_y, gx, gy)) {
        // Ensure grass is active before eating
        if (grid.isGrassActive(gx, gy)) {
            // Consume grass (starts respawn) and restore energy to 100%
            (void)grid.eatGrassAt(gx, gy);
            m_energy = 1.0;
            ate = true;
        }
        consumeAction();
        return ate;
    }
    // If not adjacent to food, we need to move.
    // Prioritise closest food source.
    std::array<std::pair<int,int>,4> dirs{{ {+1,0},{-1,0},{0,+1},{0,-1} }};
    std::sort(dirs.begin(), dirs.end(), [&](auto a, auto b){
        // Calculate the squared distance for the first path.
        const long long nxA = static_cast<long long>(m_x) + a.first;
        const long long nyA = static_cast<long long>(m_y) + a.second;
        const long long dxA = static_cast<long long>(gx) - nxA;
        const long long dyA = static_cast<long long>(gy) - nyA;
        const long long dist2A = dxA*dxA + dyA*dyA;

        // Calculate the squared distance for the second path.
        const long long nxB = static_cast<long long>(m_x) + b.first;
        const long long nyB = static_cast<long long>(m_y) + b.second;
        const long long dxB = static_cast<long long>(gx) - nxB;
        const long long dyB = static_cast<long long>(gy) - nyB;
        const long long dist2B = dxB*dxB + dyB*dyB;

        // Compare distances
        return dist2A < dist2B;
    });

    // Move towards the food.
    for (auto [dx, dy] : dirs) {
        const std::size_t nx = static_cast<std::size_t>(static_cast<long long>(m_x) + dx);
        const std::size_t ny = static_cast<std::size_t>(static_cast<long long>(m_y) + dy);
        // Ensure valid destination before moving.
        if (validDestination(nx, ny, grid, isOccupied)) {
            m_x = nx; m_y = ny;
            m_energy = clamp01(m_energy - MovementEnergyPenalty); // Lose energy from moving.
            checkAndMarkDead();
            moved = true;
            break;
        }
    }

    // If moving places the rabbit adjacent to a food source, it may eat in the same action.
    if (moved && isAdjacent(m_x, m_y, gx, gy) && grid.isGrassActive(gx, gy)) {
        (void)grid.eatGrassAt(gx, gy);
        m_energy = 1.0;
        ate = true;
    }

    // If an action is taken, consume it.
    consumeAction();
    return moved || ate;
}

// Convenience overload which assumes no occupancy to consider.
bool Rabbit::actHungry(Grid& grid, std::mt19937& rng) {
    return actHungry(grid, rng, OccupancyQuery{});
}

// Convenience overload which assumes no occupancy to consider.
bool Rabbit::actThirsty(const Grid& grid, std::mt19937& rng) {
    return actThirsty(grid, rng, OccupancyQuery{});
}

// Helper to check if rabbit is dead.
bool Rabbit::isDead() const { return m_state == State::Dead; }

// Mark a rabbit as dead if it runs out of energy or thirst.
void Rabbit::checkAndMarkDead() {
    if (m_energy <= 0.0 || m_thirst >= 1.0) {
        m_state = State::Dead;
    }
}

/**
 * @brief Sample a value from a Gaussian distribution and clamps it to a given range.
 * @param mean The mean of the Gaussian distribution.
 * @param sd The standard deviation of the Gaussian distribution.
 * @param lo The lower bound of the clamping range.
 * @param hi The upper bound of the clamping range.
 * @param rng A pointer to a random number generator.
 */
double Rabbit::sampleGaussianClamped(double mean, double sd,
                                    double lo, double hi,
                                    std::mt19937* rng)
{
    if (!rng || sd <= 0.0) {
        return std::min(hi, std::max(lo, mean));
    }
    std::normal_distribution<double> dist(mean, sd);
    return std::min(hi, std::max(lo, dist(*rng)));
}

/**
 * @brief Create a new Rabbit offspring from two parents.
 * @param a The first parent rabbit.
 * @param b The second parent rabbit.
 * @param x The x-coordinate of the offspring.
 * @param y The y-coordinate of the offspring.
 * @param rng A reference to a random number generator.
 * @return A new Rabbit object representing the offspring.
 */
Rabbit Rabbit::makeOffspring(const Rabbit& a, const Rabbit& b,
                             std::size_t x, std::size_t y, std::mt19937& rng)
{
    // Means of parental parameters.
    const double meanAD   = 0.5 * (static_cast<double>(a.actionDelay()) + static_cast<double>(b.actionDelay()));
    const double meanLG   = 0.5 * (a.libidoGainPerStep() + b.libidoGainPerStep());
    const double meanThT  = 0.5 * (a.thirstThreshold()   + b.thirstThreshold());
    const double meanEnT  = 0.5 * (a.energyThreshold()   + b.energyThreshold());
    const double meanLbT  = 0.5 * (a.libidoThreshold()   + b.libidoThreshold());
    const double meanRest = 0.5 * (a.restlessness()      + b.restlessness());

    // SDs are 20% of the mean and then clamped.
    const double adSD   = std::max(0.0, 0.2 * meanAD);
    const double lgSD   = std::max(0.0, 0.2 * meanLG);
    const double thtSD  = std::max(0.0, 0.2 * meanThT);
    const double entSD  = std::max(0.0, 0.2 * meanEnT);
    const double lbtSD  = std::max(0.0, 0.2 * meanLbT);
    const double rstSD  = std::max(0.0, 0.2 * meanRest);

    // Sample child parameters and clamp them.
    int    childAD   = static_cast<int>(std::lround(sampleGaussianClamped(meanAD, adSD, 1.0, 1000.0, &rng)));
    double childLG   = sampleGaussianClamped(meanLG,   lgSD,  0.0, 1.0, &rng);
    double childThT  = sampleGaussianClamped(meanThT,  thtSD, 0.0, 1.0, &rng);
    double childEnT  = sampleGaussianClamped(meanEnT,  entSD, 0.0, 1.0, &rng);
    double childLbT  = sampleGaussianClamped(meanLbT,  lbtSD, 0.0, 1.0, &rng);
    double childRest = sampleGaussianClamped(meanRest, rstSD, 0.0, 1.0, &rng);

    // Return offspring with sampled parameters.
    return Rabbit(
        x, y,
        /*actionDelay*/ childAD,
        /*energyThreshold*/ childEnT,
        /*thirstThreshold*/ childThT,
        /*libidoThreshold*/ childLbT,
        /*libidoGainPerStep*/ childLG,
        /*restlessness*/ childRest,
        /*energy*/ 0.6,
        /*thirst*/ 0.0,
        /*libido*/ 0.0,
        /*waitTime*/ 0,
        /*state*/ State::Idle
    );
}

/**
 * @brief Attempt to step in a direction.
 * @param dx The change in x-coordinate.
 * @param dy The change in y-coordinate.
 * @param grid The grid the rabbit is on.
 * @param occ A query function to check occupancy.
 * @return True if the step was successful, false otherwise.
 */
bool Rabbit::tryStep(int dx, int dy, const Grid& grid, OccupancyQuery occ) {
    long long tx = static_cast<long long>(x()) + dx;
    long long ty = static_cast<long long>(y()) + dy;
    if (tx < 0 || ty < 0) return false;

    std::size_t nx = static_cast<std::size_t>(tx);
    std::size_t ny = static_cast<std::size_t>(ty);

    if (!validDestination(nx, ny, grid, occ)) return false;

    setLocation(nx, ny);
    setEnergy(energy() - MovementEnergyPenalty);
    if (energy() <= 0.0) setDead();
    return true;
}

// Helper to move randomly.
bool Rabbit::stepRandomly(const Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied) {
    if (isDead() || m_waitTime != 0) return false;

    std::array<std::pair<int,int>,4> dirs{{ {+1,0},{-1,0},{0,+1},{0,-1} }};
    std::shuffle(dirs.begin(), dirs.end(), rng);

    bool moved = false;
    for (auto [dx, dy] : dirs) {
        if (tryStep(dx, dy, grid, isOccupied)) { moved = true; break; }
    }

    // A turn will always be consumed.
    checkAndMarkDead();
    consumeAction();
    return moved;
}

// Helper to check if the rabbit is in a bush.
bool Rabbit::isInBush(const Grid& grid) const {
    return grid.tileAt(m_x, m_y) == Grid::TileType::Shrubbery;
}

/***
 * @brief Scared behaviour for the rabbit.
 * @param grid The grid the rabbit is on.
 * @param rng The random number generator.
 * @param isOccupied A query function to check occupancy.
 * @param nearestPredator A query function to find the nearest predator.
 */
bool Rabbit::actScared(const Grid& grid, std::mt19937& rng,
                       const OccupancyQuery& isOccupied,
                       const PredatorQuery& nearestPredator)
{
    if (!readyToAct()) return false;

    // Ignore fear if critically thirsty or starving.
    if (m_thirst >= CriticalThirst || m_energy <= CriticalHunger) {
        consumeAction();
        return false;
    }

    // If in a bush stay hidden.
    if (isInBush(grid)) {
        consumeAction();
        return false;
    }

    // If not hidden move towards the nearest bush.
    bool foundBush = false;
    std::size_t bx = 0, by = 0;
    int bestD2 = INT_MAX;

    // Find the nearest unoccupied bush within the sense radius.
    forEachInSenseRadius(grid, [&](std::size_t x, std::size_t y, int d2) {
        if (d2 >= bestD2) return;
        if (grid.tileAt(x, y) != Grid::TileType::Shrubbery) return;
        if (isOccupied && isOccupied(x, y)) return; // If the bush is full skip it.
        foundBush = true; bestD2 = d2; bx = x; by = y;
    });

    // Look for the best direction to move towards the bush.
    auto stepToward = [&](std::size_t tx, std::size_t ty) -> bool {
        std::array<std::pair<int,int>,4> dirs{{ {+1,0},{-1,0},{0,+1},{0,-1} }};
        std::sort(dirs.begin(), dirs.end(), [&](auto a, auto b){
            long long nxA = (long long)m_x + a.first, nyA = (long long)m_y + a.second;
            long long dxA = (long long)tx - nxA,      dyA = (long long)ty - nyA;
            long long d2A = dxA*dxA + dyA*dyA;
            long long nxB = (long long)m_x + b.first, nyB = (long long)m_y + b.second;
            long long dxB = (long long)tx - nxB,      dyB = (long long)ty - nyB;
            long long d2B = dxB*dxB + dyB*dyB;
            return d2A < d2B;
        });
        for (auto [dx,dy] : dirs) {
            const std::size_t nx = (std::size_t)((long long)m_x + dx);
            const std::size_t ny = (std::size_t)((long long)m_y + dy);
            if (validDestination(nx, ny, grid, isOccupied)) {
                m_x = nx; m_y = ny;
                m_energy = clamp01(m_energy - MovementEnergyPenalty);
                return true;
            }
        }
        return false;
    };

    bool moved = false;


    // Step towards the bush.
    if (foundBush) {
        moved = stepToward(bx, by);
        consumeAction();
        return moved;
    }

    // If no bush found, run (step) away from predator.
    std::size_t px = 0, py = 0; int pd2 = 0;
    if (nearestPredator && nearestPredator(m_x, m_y, px, py, pd2)) {
        std::array<std::pair<int,int>,4> dirs{{ {+1,0},{-1,0},{0,+1},{0,-1} }};
        // Sort distances from predator for each movement option.
        std::sort(dirs.begin(), dirs.end(), [&](auto a, auto b){
            long long nxA = (long long)m_x + a.first, nyA = (long long)m_y + a.second;
            long long dxA = (long long)px - nxA,      dyA = (long long)py - nyA;
            long long d2A = dxA*dxA + dyA*dyA;
            long long nxB = (long long)m_x + b.first, nyB = (long long)m_y + b.second;
            long long dxB = (long long)px - nxB,      dyB = (long long)py - nyB;
            long long d2B = dxB*dxB + dyB*dyB;
            return d2A > d2B; // Longest distance should be chosen.
        });

        // Try to step in the best direction found.
        for (auto [dx,dy] : dirs) {
            const std::size_t nx = (std::size_t)((long long)m_x + dx);
            const std::size_t ny = (std::size_t)((long long)m_y + dy);
            if (validDestination(nx, ny, grid, isOccupied)) {
                m_x = nx; m_y = ny;
                m_energy = clamp01(m_energy - MovementEnergyPenalty);
                moved = true; break;
            }
        }
        consumeAction(); // Consume action regardless of movement.
        return moved;
    }

    // If no predator is seen default to idle behaviour.
    // This should never happen but it's here for safety.
    const bool acted = actIdle(grid, rng, isOccupied);
    return acted;
}

/**
 * @brief Update the rabbit's threat status based on nearby predators.
 * @param nearestPredator A query function to find the nearest predator.
 */
void Rabbit::updateThreat(const PredatorQuery& nearestPredator) {
    bool near = false;
    if (nearestPredator) {
        std::size_t px=0, py=0; int d2=0;
        near = nearestPredator(m_x, m_y, px, py, d2); // True if a predator is in sense radius
    }
    m_predatorNearby = near;
}

// Getters
std::size_t Rabbit::x() const { return m_x; }
std::size_t Rabbit::y() const { return m_y; }
int Rabbit::actionDelay() const { return m_actionDelay; }
int Rabbit::waitTime() const { return m_waitTime; }
double Rabbit::energy() const { return m_energy; }
double Rabbit::thirst() const { return m_thirst; }
double Rabbit::libido() const { return m_libido; }
double Rabbit::energyThreshold() const { return m_energyThreshold; }
double Rabbit::thirstThreshold() const { return m_thirstThreshold; }
double Rabbit::libidoThreshold() const { return m_libidoThreshold; }
double Rabbit::restlessness() const { return m_restlessness; }
double Rabbit::libidoGainPerStep() const { return m_libidoGain; }
Rabbit::State Rabbit::state() const { return m_state; }

// Setters and mutators
void Rabbit::setLocation(std::size_t nx, std::size_t ny) { m_x = nx; m_y = ny; }
void Rabbit::resetWaitTime() { m_waitTime = m_actionDelay; }
void Rabbit::setState(State s) { m_state = s; }
void Rabbit::setDead() { m_state = State::Dead; }
void Rabbit::setEnergy(double v) { m_energy = clamp01(v); }
void Rabbit::setLibido(double v) { m_libido = clamp01(v); }
void Rabbit::resetLibido() { m_libido = 0.0; }
