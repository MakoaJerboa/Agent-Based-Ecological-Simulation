#include "Rabbit.hpp"
#include <algorithm>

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
               int    waitTime,
               State  state)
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

    // Wait for the specified time.
    if (m_waitTime > 0) --m_waitTime;
}

// Getters
std::size_t Rabbit::x() const { return m_x; }
std::size_t Rabbit::y() const { return m_y; }
int    Rabbit::actionDelay() const { return m_actionDelay; }
int    Rabbit::waitTime() const { return m_waitTime; }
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
