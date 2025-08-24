#pragma once

#include <cstddef>
#include <functional>
#include <random>

class Grid;

class Fox {
public:
    enum class State { Idle, Hungry, Thirsty, Libidinous, Dead };
    using OccupancyQuery = std::function<bool(std::size_t, std::size_t)>;

    // Hunting related actions
    struct HuntAPI {
    // Find nearest live rabbit within sense radius.
    // If found return true and set (rx,ry) to its location and bestD2 to squared distance.
    std::function<bool(std::size_t fx, std::size_t fy,
                        std::size_t& rx, std::size_t& ry, int& bestD2)> findNearestRabbit;
    // If adjacent to a live rabbit, kill one and return true.
    std::function<bool(std::size_t fx, std::size_t fy)> eatAdjacentRabbit;
    };

    // Set fox properties
    static constexpr double ThirstGainPerStep     = 0.001;
    static constexpr double MetabolicEnergyLoss   = 0.0005;
    static constexpr double MovementEnergyPenalty = 0.004;
    static constexpr int    SenseRadius           = 15;

    // Construct fox using its properties
    Fox(std::size_t x,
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

    // Update each timestep
    void update();

    // Helpers for action selection
    bool actIdle(const Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied);
    bool actIdle(const Grid& grid, std::mt19937& rng);
    bool actThirsty(const Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied);
    bool actThirsty(const Grid& grid, std::mt19937& rng);
    bool actHungry(const Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied);
    bool actHungry(const Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied, const HuntAPI& api);

    // Check current state
    State checkState() const;
    bool readyToAct() const; // Fox is ready to act if not dead and wait time is 0.

    // Getters
    std::size_t x() const; std::size_t y() const;
    int actionDelay() const; int waitTime() const;
    double energy() const; double thirst() const; double libido() const;
    double energyThreshold() const; double thirstThreshold() const; double libidoThreshold() const;
    double restlessness() const; double libidoGainPerStep() const;
    State state() const; bool isDead() const;
    using CellHandler = std::function<void(std::size_t,std::size_t,int)>;
    void forEachInSenseRadius(const Grid& grid, const CellHandler& visit) const;
    bool tryStep(int dx, int dy, const Grid& grid, OccupancyQuery occ);

    // Setters and mutators
    void setLocation(std::size_t nx, std::size_t ny);
    void resetWaitTime();
    void setState(State s);
    void setDead();
    void setEnergy(double v);
    void setLibido(double v);
    void resetLibido();

    // Helper for checking adjacency
    static bool isAdjacent(std::size_t ax, std::size_t ay, std::size_t bx, std::size_t by);

    // Create a new fox offspring
    static Fox makeOffspring(const Fox& a, const Fox& b,
                            std::size_t x, std::size_t y, std::mt19937& rng);

    // Gaussian sample and clamp
    static double sampleGaussianClamped(double mean, double sd,
                                        double lo = 0.0, double hi = 1.0,
                                        std::mt19937* rng = nullptr);

private:

    // Fox properties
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
    static double clamp01(double v);
    static double thruClamp01(double v);
    void consumeAction();
    void checkAndMarkDead();

    bool validDestination(std::size_t nx, std::size_t ny,
                          const Grid& grid, const OccupancyQuery& isOccupied) const;

    bool findNearestWater(const Grid& grid,
                          std::size_t& outX, std::size_t& outY, int& outDist2) const;

    bool stepRandomly(const Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied);
};
