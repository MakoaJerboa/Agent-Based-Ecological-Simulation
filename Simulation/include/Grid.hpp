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

    /// Construct a grid of size width × height.
    /// All tiles default to Ground. Throws if a dimension is zero or the grid would be too large.
    Grid(std::size_t width, std::size_t height);

    /// Convenience constructor that accepts signed integral types.
    /// Validates that dimensions are positive before delegating to the core constructor.
    template <class W, class H,
              std::enable_if_t<std::is_integral_v<W> && std::is_integral_v<H> &&
                               (std::is_signed_v<W> || std::is_signed_v<H>), int> = 0>
    explicit Grid(W width, H height)
        : Grid(checkAndCastDimension(width), checkAndCastDimension(height)) {}

    /// Grid width in cells.
    std::size_t width() const noexcept { return m_width; }
    /// Grid height in cells.
    std::size_t height() const noexcept { return m_height; }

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

    /// Query the tile type at (x, y).
    TileType tileAt(std::size_t x, std::size_t y) const;

    /// Number of currently active grass tiles (the amount of food).
    std::size_t foodAvailable() const noexcept { return m_activeGrass; }

private:
    struct Cell {
        TileType type{TileType::Ground};
        // Will determine if grass is active when regrowth is implemented
        bool grassActive{false};
    };

    // Member variables to store internal states
    /// Grid width and height
    std::size_t m_width{};
    std::size_t m_height{};

    /// Row-major storage of all cells.
    std::vector<Cell> m_cells;
    std::size_t m_activeGrass{0};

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
