#pragma once

#include "Grid.hpp"
#include <cstddef>
#include <functional>
#include <random>

class Hawk {
public:
    enum class State { Idle, Hungry, Thirsty, Libidinous, Dead };

    // Check for occupancy
    using OccupancyQuery = std::function<bool(std::size_t,std::size_t)>;

    // Cell visitation handler
    using CellHandler    = std::function<void(std::size_t,std::size_t,int)>;

    // Hunting related actions
    struct HuntAPI {
        // Find nearest live rabbit within sense radius.
        // If found return true and set (rx,ry) to its location and bestD2 to squared distance.
        std::function<bool(std::size_t fx, std::size_t fy,
                        std::size_t& rx, std::size_t& ry, int& bestD2)> findNearestRabbit;
        // If adjacent to a live rabbit, kill one and return true.
        std::function<bool(std::size_t fx, std::size_t fy)> eatAdjacentRabbit;
    };

    // Set hawk parameters
    static constexpr int    SenseRadius            = 25;
    static constexpr double MovementEnergyPenalty  = 0.01;
    static constexpr double ThirstGainPerStep      = 0.001;
    static constexpr double MetabolicEnergyLoss    = 0.0005;

    // Helpers
    static inline double clamp01(double v) {
        if (v < 0.0) return 0.0; if (v > 1.0) return 1.0; return v;
    }
    static inline double thruClamp01(double v) { return (v < 0.0 || v > 1.0) ? clamp01(v) : v; }
    static bool isAdjacent(std::size_t ax, std::size_t ay, std::size_t bx, std::size_t by);

    // Construct hawk using its properties
    Hawk(std::size_t x,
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
         State state = State::Idle);

    // Timestep update of internal meters
    void update();

    // Helpers for action selection
    bool actIdle(const Grid& grid, std::mt19937& rng, const OccupancyQuery& occ);
    bool actHungry(const Grid& grid, std::mt19937& rng, const OccupancyQuery& occ, const HuntAPI& api);
    bool actThirsty(const Grid& grid, std::mt19937& rng, const OccupancyQuery& occ);

    // Geometry helpers
    bool tryStep(int dx, int dy, const Grid& grid, OccupancyQuery occ);
    bool validDestination(std::size_t nx, std::size_t ny, const Grid& grid, const OccupancyQuery& occ) const;

    // Check current state
    State checkState() const;

    // Getters
    std::size_t x() const; std::size_t y() const;
    int actionDelay() const; int waitTime() const;
    double energy() const; double thirst() const; double libido() const;
    double energyThreshold() const; double thirstThreshold() const; double libidoThreshold() const;
    double restlessness() const; double libidoGainPerStep() const;
    State state() const; bool isDead() const;

    // Setters and mutators
    void setLocation(std::size_t nx, std::size_t ny);
    void resetWaitTime();
    void setState(State s);
    void setDead();
    void setEnergy(double v);
    void setLibido(double v);
    void resetLibido();

private:
    // Hawk properties
    std::size_t m_x, m_y;
    int m_actionDelay;
    int m_waitTime;
    double m_energy;
    double m_thirst;
    double m_libido;
    double m_energyThreshold;
    double m_thirstThreshold;
    double m_libidoThreshold;
    double m_libidoGain;
    double m_restlessness;
    State m_state;
    
    
    // Helpers
    void consumeAction();
    void checkAndMarkDead();
    void forEachInSenseRadius(const Grid& grid, const CellHandler& f) const;
    bool findNearestWater(const Grid& grid,
                          std::size_t& outX, std::size_t& outY, int& outDist2) const;
    bool stepRandomly(const Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied);
};