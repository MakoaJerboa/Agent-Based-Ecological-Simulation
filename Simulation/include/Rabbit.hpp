#pragma once

#include <cstddef>
#include <functional>
#include <random>

class Grid;

class Rabbit {
public:
    enum class State { Idle, Hungry, Thirsty, Libidinous, Dead, Scared };

    // Constant parameters
    static constexpr int SenseRadius = 3;
    static constexpr double MovementEnergyPenalty = 0.002;
    static constexpr double MetabolicEnergyLoss   = 0.0005;
    static constexpr double ThirstGainPerStep     = 0.001;

    using OccupancyQuery = std::function<bool(std::size_t, std::size_t)>;

    // Constructor for Rabbit.
    Rabbit(std::size_t x,
           std::size_t y,
           int actionDelay,
           double energyThreshold,
           double thirstThreshold,
           double libidoThreshold,
           double libidoGainPerStep,
           double restlessness,
           double energy = 1.0,
           double thirst = 0.0,
           double libido = 0.0,
           int waitTime  = 0,
           State state = State::Idle);

    // Update to be used once behaviours are implemented.
    void update();

    // Actions helpers
    bool readyToAct() const; // Rabbit is ready to act if not dead and wait time is 0.
    void consumeAction(); // Rabbit consumes its action, resetting wait time.

    // Idle behaviour
    // Returns true when rabbit moved.
    bool actIdle(const Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied);
    // Convenience overload which assumes no occupancy to consider.
    bool actIdle(const Grid& grid, std::mt19937& rng);
    
    // Handles cells in sense radius.
    using CellHandler = std::function<void(std::size_t, std::size_t, int)>;

    // Returns true when cell is in sense radius.
    bool inSenseRadius(std::size_t tx, std::size_t ty) const;

    // Calls handler for each cell in sense radius.
    void forEachInSenseRadius(const Grid& grid, const CellHandler& visit) const;

    // Check rabbit's state (hunger, energy etc.)
    State checkState() const;

    // Hungry behaviour
    // Returns true if the rabbit moved or ate.
    bool actHungry(Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied);
    // Convenience overload which assumes no occupancy to consider.
    bool actHungry(Grid& grid, std::mt19937& rng);

    // Thirsty behaviour
    bool actThirsty(const Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied);
    // Convenience overload which assumes no occupancy to consider.
    bool actThirsty(const Grid& grid, std::mt19937& rng);

    // Function for making rabbit offspring
    static Rabbit makeOffspring(const Rabbit& a, const Rabbit& b,
                                std::size_t x, std::size_t y, std::mt19937& rng);

    // Check where nearby predators inside sense radius are.
    using PredatorQuery = std::function<
        bool(std::size_t /*rx*/, std::size_t /*ry*/,
             std::size_t& /*px*/, std::size_t& /*py*/, int& /*d2*/)>;

    // Scared behaviour
    bool actScared(const Grid& grid, std::mt19937& rng,
                   const OccupancyQuery& isOccupied,
                   const PredatorQuery& nearestPredator);

    // Helper to check if the rabbit is in a bush.
    bool isInBush(const Grid& grid) const;

    // Helpers to manage death.
    bool isDead() const; 
    void setDead(); 

    // Check and update threats from nearby predators
    void updateThreat(const PredatorQuery& nearestPredator);
    
    // Getters
    std::size_t x() const;
    std::size_t y() const;
    int actionDelay() const;
    int waitTime() const;
    double energy() const;
    double thirst() const;
    double libido() const;
    double energyThreshold() const;
    double thirstThreshold() const;
    double libidoThreshold() const;
    double restlessness() const;
    double libidoGainPerStep() const;
    State  state() const;

    // Setters and mutators
    void setLocation(std::size_t nx, std::size_t ny);
    void resetWaitTime();
    void setState(State s);
    void setEnergy(double v);
    void setLibido(double v);
    void resetLibido(); 

    // Helper to sanitise values.
    static double clamp01(double v);

    // Helper function to try and take a step
    bool tryStep(int dx, int dy, const Grid& grid, OccupancyQuery occ);

    // Helper to check if two cells are adjacent
    static bool isAdjacent(std::size_t ax, std::size_t ay,
                           std::size_t bx, std::size_t by);

private:
    // Helper to sanitise values.
    static double thruClamp01(double v);

    // Helper to validate destination
    bool validDestination(std::size_t nx, std::size_t ny,
                          const Grid& grid, const OccupancyQuery& isOccupied) const;

    // Helper to find nearest water source
    bool findNearestWater(const Grid& grid,
                          std::size_t& outX, std::size_t& outY, int& outDist2) const;

    // Finds nearest edible grass tile.
    // Returns false if none.
    bool findNearestGrass(const Grid& grid,
                          std::size_t& outX, std::size_t& outY, int& outDist2) const;

    // Helper to move randomly
    bool stepRandomly(const Grid& grid, std::mt19937& rng, const OccupancyQuery& isOccupied);

    // Location
    std::size_t m_x = 0, m_y = 0;

    // Timing
    int m_actionDelay = 0;
    int m_waitTime    = 0;

    // Rabbit's state
    double m_energy = 1.0;
    double m_thirst = 0.0;
    double m_libido = 0.0;
    bool m_predatorNearby = false;

    // Thresholds (per rabbit)
    double m_energyThreshold = 0.5;
    double m_thirstThreshold = 0.5;
    double m_libidoThreshold = 0.8;

    // Critical thresholds
    static constexpr double CriticalThirst = 0.98;
    static constexpr double CriticalHunger = 0.02;

    // Per rabbit parameters
    double m_libidoGain   = 0.01;
    double m_restlessness = 0.2;

    // Current state
    State m_state = State::Idle;

    // Mark a rabbit as dead if it runs out of energy or thirst.
    void checkAndMarkDead();

    // Sample a value from a Gaussian distribution and clamps it from 0-1
    static double sampleGaussianClamped(double mean, double sd,
                                        double lo = 0.0, double hi = 1.0,
                                        std::mt19937* rng = nullptr);
};
