#include "Hawk.hpp"
#include "Grid.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <random>

// Helper functions to clamp values
double Hawk::clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}
double Hawk::thruClamp01(double v) { return (v < 0.0 || v > 1.0) ? clamp01(v) : v; }

// Helper function to move in a random direction.
bool Hawk::stepRandomly(const Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied) {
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

// Constructor
Hawk::Hawk(std::size_t x,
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

/// Update hawk stats each timestep
void Hawk::update() {
    if (m_state == State::Dead) return;
    m_thirst = clamp01(m_thirst + ThirstGainPerStep); // Hawk should become thirstier
    m_energy = clamp01(m_energy - MetabolicEnergyLoss); // Hawk should lose energy

    // Libido should only increase when not hungry or thirsty.
    if (m_thirst < m_thirstThreshold && m_energy > m_energyThreshold) {
        m_libido = clamp01(m_libido + m_libidoGain);
    }

    checkAndMarkDead();
    if (m_waitTime > 0) --m_waitTime;
}

/// Helper function for clamping Gaussian samples
double Hawk::sampleGaussianClamped(double mean, double sd,
                                   double lo, double hi,
                                   std::mt19937* rng)
{
    if (!rng || sd <= 0.0) {
        return std::min(hi, std::max(lo, mean));
    }
    std::normal_distribution<double> dist(mean, sd);
    double v = dist(*rng);
    if (!std::isfinite(v)) v = mean;
    return std::min(hi, std::max(lo, v));
}

/// Create a new hawk offspring
Hawk Hawk::makeOffspring(const Hawk& a, const Hawk& b,
                         std::size_t x, std::size_t y, std::mt19937& rng)
{
    const double meanAD   = 0.5 * (double(a.actionDelay()) + double(b.actionDelay()));
    const double meanLG   = 0.5 * (a.libidoGainPerStep() + b.libidoGainPerStep());
    const double meanThT  = 0.5 * (a.thirstThreshold()   + b.thirstThreshold());
    const double meanEnT  = 0.5 * (a.energyThreshold()   + b.energyThreshold());
    const double meanLbT  = 0.5 * (a.libidoThreshold()   + b.libidoThreshold());
    const double meanRest = 0.5 * (a.restlessness()      + b.restlessness());

    const double adSD   = std::max(0.0, 0.2 * meanAD);
    const double lgSD   = std::max(0.0, 0.2 * meanLG);
    const double thtSD  = std::max(0.0, 0.2 * meanThT);
    const double entSD  = std::max(0.0, 0.2 * meanEnT);
    const double lbtSD  = std::max(0.0, 0.2 * meanLbT);
    const double rstSD  = std::max(0.0, 0.2 * meanRest);

    int    childAD   = (int)std::lround(sampleGaussianClamped(meanAD, adSD, 1.0, 1000.0, &rng));
    double childLG   =        sampleGaussianClamped(meanLG,   lgSD,  0.0, 1.0,    &rng);
    double childThT  =        sampleGaussianClamped(meanThT,  thtSD, 0.0, 1.0,    &rng);
    double childEnT  =        sampleGaussianClamped(meanEnT,  entSD, 0.0, 1.0,    &rng);
    double childLbT  =        sampleGaussianClamped(meanLbT,  lbtSD, 0.0, 1.0,    &rng);
    double childRest =        sampleGaussianClamped(meanRest, rstSD, 0.0, 1.0,    &rng);

    return Hawk(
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

// Helper for checking adjacency
bool Hawk::isAdjacent(std::size_t ax, std::size_t ay, std::size_t bx, std::size_t by) {
    const long long dx = static_cast<long long>(ax) - static_cast<long long>(bx);
    const long long dy = static_cast<long long>(ay) - static_cast<long long>(by);
    return (std::llabs(dx) + std::llabs(dy)) == 1;
}

// Hawk can fly anywhere.
bool Hawk::validDestination(std::size_t nx, std::size_t ny,
                           const Grid& grid, const OccupancyQuery& isOccupied) const {
    if (nx >= grid.width() || ny >= grid.height()) return false;
    if (isOccupied && isOccupied(nx, ny)) return false;
    return true;
}

// When an action is used wait time should be reset.
void Hawk::consumeAction() { m_waitTime = m_actionDelay; }

// Hawk is ready to act if not dead and wait time is 0.
bool Hawk::readyToAct() const { return m_state != State::Dead && m_waitTime == 0; }

// Mark hawk as dead
bool Hawk::isDead() const { return m_state == State::Dead; }

// Checks if hawk meets death conditions
void Hawk::checkAndMarkDead() {
    if (m_energy <= 0.0 || m_thirst >= 1.0) m_state = State::Dead;
}

// Try to step to a new location
bool Hawk::tryStep(int dx, int dy, const Grid& grid, OccupancyQuery occ) {
    long long tx = static_cast<long long>(x()) + dx;
    long long ty = static_cast<long long>(y()) + dy;
    if (tx < 0 || ty < 0) return false;
    std::size_t nx = static_cast<std::size_t>(tx);
    std::size_t ny = static_cast<std::size_t>(ty);
    if (!validDestination(nx, ny, grid, occ)) return false; // If no valid destination return false

    // Otherwise spend energy (and action) to move
    setLocation(nx, ny);
    setEnergy(energy() - MovementEnergyPenalty);
    if (energy() <= 0.0) setDead(); // If losing energy kills fox mark it as dead now
    return true;
}

// Alive restless hawks will idle into valid tiles.
bool Hawk::actIdle(const Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied) {
    if (isDead() || m_waitTime != 0) return false;

    // Check if the hawk wants to move based on its restlessness.
    std::uniform_real_distribution<double> U(0.0, 1.0);
    const bool wantsMove = (U(rng) < m_restlessness);
    const bool onPerch = (grid.tileAt(m_x, m_y) == Grid::TileType::Shrubbery);

    bool moved = false;
    if (wantsMove) {
        // Try moving in random directions to until a valid move is found
        std::array<std::pair<int,int>,4> dirs{{ {+1,0},{-1,0},{0,+1},{0,-1} }};
        std::shuffle(dirs.begin(), dirs.end(), rng);
        for (auto [dx, dy] : dirs) {
            if (tryStep(dx,dy,grid,isOccupied)) { consumeAction(); return true; }
        }
                    }
        return stepRandomly(grid, rng, isOccupied);

    // If not moving then perch.
    if (onPerch) {
        consumeAction();
        return true;
    }

    // Search for nearest bush (perch).
    bool found = false;
    std::size_t tx=0, ty=0; int best = std::numeric_limits<int>::max();
    forEachInSenseRadius(grid, [&](std::size_t x, std::size_t y, int d2){
        // Check if this tile is a valid perch.
        if (d2 >= best) return;
        if (grid.tileAt(x, y) != Grid::TileType::Shrubbery) return;
        if (isOccupied && isOccupied(x, y)) return;

        // If found set coordinates and mark found as true.
        found = true;
        best  = d2;
        tx    = x;
        ty    = y;
    });

    if (!found) {
        // If can't perch, take a random step to avoid hovering.
        std::array<std::pair<int,int>,4> dirs{{ {+1,0},{-1,0},{0,+1},{0,-1} }};
        std::shuffle(dirs.begin(), dirs.end(), rng);
        for (auto [dx,dy] : dirs) if (tryStep(dx,dy,grid,isOccupied)) { consumeAction(); return true; }
        return false;
    }

    // If a perch was found, move toward it.
    std::array<std::pair<int,int>,4> dirs{{ {+1,0},{-1,0},{0,+1},{0,-1} }};
    std::sort(dirs.begin(), dirs.end(), [&](auto a, auto b){
        long long ax = static_cast<long long>(m_x) + a.first;
        long long ay = static_cast<long long>(m_y) + a.second;
        long long bx = static_cast<long long>(m_x) + b.first;
        long long by = static_cast<long long>(m_y) + b.second;
        long long d2a = (static_cast<long long>(tx)-ax)*(static_cast<long long>(tx)-ax)
                      + (static_cast<long long>(ty)-ay)*(static_cast<long long>(ty)-ay);
        long long d2b = (static_cast<long long>(tx)-bx)*(static_cast<long long>(tx)-bx)
                      + (static_cast<long long>(ty)-by)*(static_cast<long long>(ty)-by);
        return d2a < d2b;
    });
    for (auto [dx,dy] : dirs) if (tryStep(dx,dy,grid,isOccupied)) { consumeAction(); return true; }
    return false;
}

// Search helpers
void Hawk::forEachInSenseRadius(const Grid& grid, const CellHandler& visit) const {
    if (!visit) return;
    if (grid.width() == 0 || grid.height() == 0) return; // Reject 0 values to avoid underflow

    const std::size_t r = static_cast<std::size_t>(SenseRadius);
    const std::size_t x0 = (m_x > r) ? (m_x - r) : 0;
    const std::size_t y0 = (m_y > r) ? (m_y - r) : 0;
    const std::size_t x1 = std::min<std::size_t>(m_x + r, grid.width()  - 1);
    const std::size_t y1 = std::min<std::size_t>(m_y + r, grid.height() - 1);

    for (std::size_t y = y0; y <= y1; ++y) {
        for (std::size_t x = x0; x <= x1; ++x) {
            const long long dx = static_cast<long long>(x) - static_cast<long long>(m_x);
            const long long dy = static_cast<long long>(y) - static_cast<long long>(m_y);
            const long long d2 = dx*dx + dy*dy;
            const long long r2 = static_cast<long long>(SenseRadius) * static_cast<long long>(SenseRadius);
            if (d2 <= r2) visit(x, y, static_cast<int>(d2));
        }
    }
}

// Helper function to find nearby water tiles
bool Hawk::findNearestWater(const Grid& grid,
                           std::size_t& outX, std::size_t& outY, int& outDist2) const {
    bool found = false;
    int best = std::numeric_limits<int>::max();
    forEachInSenseRadius(grid, [&](std::size_t x, std::size_t y, int d2){
        if (grid.tileAt(x,y) == Grid::TileType::Water) {
            if (d2 < best) { best = d2; outX = x; outY = y; outDist2 = d2; found = true; }
        }
    });
    return found;
}

/**
 * @brief Fox action when thirsty
 * @param grid The game grid
 * @param rng Random number generator
 * @param isOccupied Occupancy query for checking tile occupancy
 */
bool Hawk::actThirsty(const Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied) {
    if (isDead() || m_waitTime != 0) return false;

    bool moved = false, drank = false;
    std::size_t wx = 0, wy = 0; int d2 = 0;
    const bool hasWater = findNearestWater(grid, wx, wy, d2);

    // If no water is nearby move randomly.
    if (!hasWater) {
        const bool acted = stepRandomly(grid, rng, isOccupied);
        return acted;
    }

    // If adjacent to water drink immediately without moving
    if (isAdjacent(m_x, m_y, wx, wy)) {
        // Reset thirst, mark as drank and consume action.
        m_thirst = 0.0;
        drank = true;
        consumeAction();
        return true;
    }

    // If movement is needed prioritise closest water tile.
    std::array<std::pair<int,int>,4> dirs{{ {+1,0},{-1,0},{0,+1},{0,-1} }};
    std::sort(dirs.begin(), dirs.end(), [&](auto a, auto b){
        const long long nxA = static_cast<long long>(m_x) + a.first;
        const long long nyA = static_cast<long long>(m_y) + a.second;
        const long long dxA = static_cast<long long>(wx) - nxA;
        const long long dyA = static_cast<long long>(wy) - nyA;
        const long long d2A = dxA*dxA + dyA*dyA;

        const long long nxB = static_cast<long long>(m_x) + b.first;
        const long long nyB = static_cast<long long>(m_y) + b.second;
        const long long dxB = static_cast<long long>(wx) - nxB;
        const long long dyB = static_cast<long long>(wy) - nyB;
        const long long d2B = dxB*dxB + dyB*dyB;
        return d2A < d2B;
    });

    for (auto [dx, dy] : dirs) {
        if (tryStep(dx, dy, grid, isOccupied)) { moved = true; break; }
    }

    checkAndMarkDead(); // If moving kills fox, mark it as dead now.

    if (moved && !isDead() && isAdjacent(m_x, m_y, wx, wy)) {
        m_thirst = 0.0;
        drank = true;
    }

    consumeAction();
    return moved || drank;
}

/**
 * @brief Controls fox behaviour when hungry
 * @param grid The game grid
 * @param rng Random number generator
 * @param isOccupied Occupancy query for checking tile occupancy
 * @param api Hunting API for finding and eating rabbits
 */
bool Hawk::actHungry(const Grid& grid, std::mt19937& rng,
                    const OccupancyQuery& isOccupied,
                    const HuntAPI& api)
{
    if (isDead() || m_waitTime != 0) return false;

    // Attempt to eat adjacent rabbit.
    if (api.eatAdjacentRabbit && api.eatAdjacentRabbit(m_x, m_y)) {
        m_energy = 1.0;         // Energy should be restored from eating.
        consumeAction();        // Action should be used.
        return true;
    }

    // Otherwise attempt to find target.
    std::size_t rx = 0, ry = 0; int bestD2 = 0;
    const bool found = api.findNearestRabbit
        ? api.findNearestRabbit(m_x, m_y, rx, ry, bestD2)
        : false;

    if (!found) {
        return stepRandomly(grid, rng, isOccupied); // If no target was found then move randomly.
    }

    // If not adjacent, move towards the rabbit.
    bool moved = false, ate = false;
    std::array<std::pair<int,int>,4> dirs{{ {+1,0},{-1,0},{0,+1},{0,-1} }};
    std::sort(dirs.begin(), dirs.end(), [&](auto a, auto b){
        const long long nxA = static_cast<long long>(m_x) + a.first;
        const long long nyA = static_cast<long long>(m_y) + a.second;
        const long long dxA = static_cast<long long>(rx) - nxA;
        const long long dyA = static_cast<long long>(ry) - nyA;
        const long long d2A = dxA*dxA + dyA*dyA;

        const long long nxB = static_cast<long long>(m_x) + b.first;
        const long long nyB = static_cast<long long>(m_y) + b.second;
        const long long dxB = static_cast<long long>(rx) - nxB;
        const long long dyB = static_cast<long long>(ry) - nyB;
        const long long d2B = dxB*dxB + dyB*dyB;
        return d2A < d2B;
    });

    for (auto [dx, dy] : dirs) {
        if (tryStep(dx, dy, grid, isOccupied)) { moved = true; break; }
    }
    checkAndMarkDead(); // If moving kills fox, mark it as dead now.

    // If still alive eat a rabbit.
    if (!isDead() && api.eatAdjacentRabbit && api.eatAdjacentRabbit(m_x, m_y)) {
        m_energy = 1.0;
        ate = true;
    }

    consumeAction(); // Moving and eating are permitted in 1 action if hungry.
    return moved || ate;
}

// States are prioritised in the same way.
Hawk::State Hawk::checkState() const {
    if (m_state == State::Dead) return State::Dead;
    if (m_thirst > m_thirstThreshold) return State::Thirsty;
    if (m_energy <= m_energyThreshold) return State::Hungry;
    if (m_libido > m_libidoThreshold) return State::Libidinous;
    return State::Idle;
}

// Getters
std::size_t Hawk::x() const { return m_x; }
std::size_t Hawk::y() const { return m_y; }
int Hawk::actionDelay() const { return m_actionDelay; }
int Hawk::waitTime() const { return m_waitTime; }
double Hawk::energy() const { return m_energy; }
double Hawk::thirst() const { return m_thirst; }
double Hawk::libido() const { return m_libido; }
double Hawk::energyThreshold() const { return m_energyThreshold; }
double Hawk::thirstThreshold() const { return m_thirstThreshold; }
double Hawk::libidoThreshold() const { return m_libidoThreshold; }
double Hawk::restlessness() const { return m_restlessness; }
double Hawk::libidoGainPerStep() const { return m_libidoGain; }
Hawk::State Hawk::state() const { return m_state; }

// Setters and mutators
void Hawk::setLocation(std::size_t nx, std::size_t ny) { m_x = nx; m_y = ny; }
void Hawk::resetWaitTime() { m_waitTime = m_actionDelay; }
void Hawk::setState(State s) { m_state = s; }
void Hawk::setDead() { m_state = State::Dead; }
void Hawk::setEnergy(double v) { m_energy = clamp01(v); }
void Hawk::setLibido(double v) { m_libido = clamp01(v); }
void Hawk::resetLibido() { m_libido = 0.0; }
