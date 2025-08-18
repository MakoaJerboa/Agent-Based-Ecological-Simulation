#pragma once

#include <cstddef>
#include <random>
#include <vector>
#include <stdexcept>
#include <type_traits>

/// Class to store the environmental grid.
/// Each tile can be Ground, Grass, Water, or Shrubbery.
class Grid {
public:
    /// Terrain types stored per tile.
    enum class TileType { Ground, Grass, Water, Shrubbery };

    /// Allows tests access to private members.
    friend struct GridTestAccess;

    /// Construct a grid of size width × height.
    /// All tiles default to Ground. Throws if a dimension is zero or the grid would be too large.
    explicit Grid(std::size_t width, std::size_t height);

    /// Grid width in cells.
    std::size_t width() const noexcept { return m_width; }
    /// Grid height in cells.
    std::size_t height() const noexcept { return m_height; }

    /// Query the tile type at (x, y).
    TileType tileAt(std::size_t x, std::size_t y) const;

    /// Randomly place the requested number of tiles of each type on Ground tiles.
    /// Throws an error if the counts won't fit.
    void initialiseRandomTiles(std::size_t grassCount,
                               std::size_t waterCount,
                               std::size_t shrubberyCount,
                               std::mt19937& rng);

    /// Convenience overload with internal RNG.
    void initialiseRandomTiles(std::size_t grassCount,
                               std::size_t waterCount,
                               std::size_t shrubberyCount,
                               unsigned rngSeed = std::random_device{}());

    /// Sets the number of steps eaten grass stays inactive before regrowing.
    void setGrassRegrowTime(std::size_t steps) noexcept { m_grassRegrowTime = steps; }

    /// Get the current regrow delay (number of steps).
    std::size_t grassRegrowTime() const noexcept { return m_grassRegrowTime; }

    /// Returns True if current cell is an edible/active Grass tile.
    bool isGrassActive(std::size_t x, std::size_t y) const;

    /// Consume grass at (x,y).
    /// Returns true if grass was active and is now eaten.
    bool eatGrassAt(std::size_t x, std::size_t y);

    /// Advance one simulation step: decrease regrow timers on eaten grass tiles.
    /// Appends the current amount of food to the food history to track changes over time.
    void step();

    /// Number of currently active grass tiles (the amount of food).
    std::size_t foodAvailable() const noexcept { return m_activeGrass; }

    /// History of edible grass count, recorded once per step.
    const std::vector<std::size_t>& foodHistory() const noexcept { return m_foodHistory; }

    /// Place a continuous block of water tiles of up to <desiredTiles> in size.
    /// Can only be placed in ground cells.
    /// Spawns from a random ground seed and expands to neighbouring tiles.
    /// Returns the number of water tiles successfully placed.
    std::size_t placeContinuousWater(std::size_t desiredTiles, std::mt19937& rng);

    /// Convenience overload using fixed seed for deterministic testing
    std::size_t placeContinuousWater(std::size_t desiredTiles, unsigned rngSeed);

private:
     struct Cell {
        TileType type{TileType::Ground};

        // Determines whether grass is edible.
        bool grassActive{false};

        // Steps until this grass can regrow.
        std::size_t regrowRemaining{0};
    };

    // Member variables to store internal states
    /// Grid width and height
    std::size_t m_width{};
    std::size_t m_height{};

    /// Row-major storage of all cells.
    std::vector<Cell> m_cells;

    /// Count of active/edible grass tiles
    std::size_t m_activeGrass{0};

    /// Regrow delay for eaten grass (defaults to 1000)
    std::size_t m_grassRegrowTime{1000};

    /// Log of amount of food over time.
    std::vector<std::size_t> m_foodHistory;

    /// Convert (x, y) to a row-major linear index.
    std::size_t index(std::size_t x, std::size_t y) const { return y * m_width + x; }

    /// Validate a dimension before casting to size_t.
    template <class T>
    static std::size_t checkAndCastDimension(T v) {
        static_assert(std::is_integral_v<T>, "Grid dimensions must be integral types");
        if constexpr (std::is_signed_v<T>) {
            if (v <= 0) {
                throw std::invalid_argument("Grid dimensions must be positive");
            }
        } else {
            if (v == 0) {
                throw std::invalid_argument("Grid dimensions must be positive");
            }
        }
        return static_cast<std::size_t>(v);
    }

    /// Helper: place 'count' tiles of a specific type on random Ground cells.
    void placeRandom(TileType type, std::size_t count, std::mt19937& rng);

    /// Change a cell's type and keep the grass/food bookkeeping correct.
    void setCellType(std::size_t idx, TileType type);
};
