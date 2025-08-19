#pragma once
#include <cstddef>

class Rabbit {
public:
    enum class State { Idle, Hungry, Thirsty, Libidinous, Dead };

    // Constant parameters
    static constexpr int    SenseRadius           = 3;
    static constexpr double MovementEnergyPenalty = 0.002;
    static constexpr double MetabolicEnergyLoss   = 0.0005;
    static constexpr double ThirstGainPerStep     = 0.001;

    // Constructor for Rabbit.
    Rabbit(std::size_t x,
           std::size_t y,
           int actionDelay,
           double energyThreshold,
           double thirstThreshold,
           double libidoThreshold,
           double libidoGainPerStep,
           double restlessness,
           double energy   = 1.0,
           double thirst   = 0.0,
           double libido   = 0.0,
           int    waitTime = 0,
           State  state    = State::Idle);

    // Update to be used once behaviours are implemented.
    void update();

    // Getters
    std::size_t x() const;
    std::size_t y() const;
    int    actionDelay() const;
    int    waitTime() const;
    double energy() const;
    double thirst() const;
    double libido() const;
    double energyThreshold() const;
    double thirstThreshold() const;
    double libidoThreshold() const;
    double restlessness() const;
    double libidoGainPerStep() const;
    State  state() const;

    // Setters and mutators to be used later.
    void setLocation(std::size_t nx, std::size_t ny);
    void resetWaitTime();
    void setState(State s);
    void setDead();

private:
    // Helpers to sanitise values.
    static double clamp01(double v);
    static double thruClamp01(double v);

    // Location
    std::size_t m_x = 0, m_y = 0;

    // Timing
    int m_actionDelay = 0;
    int m_waitTime    = 0;

    // Rabbit's state
    double m_energy = 1.0;
    double m_thirst = 0.0;
    double m_libido = 0.0;

    // Thresholds (per rabbit)
    double m_energyThreshold = 0.5;
    double m_thirstThreshold = 0.5;
    double m_libidoThreshold = 0.8;

    // Per rabbit parameters
    double m_libidoGain   = 0.01;
    double m_restlessness = 0.2; // Will be implemented fully later.

    // Current state
    State m_state = State::Idle;
};
