#include "Grid.hpp"
#include <algorithm>
#include <numeric>
#include <limits>

/**
 * @brief Construct a grid with the given dimensions.
 *
 * The constructor validates inputs and guards against allocation overflow,
 * then default-initialises all cells to Ground.
 * The food counter starts at zero because no Grass tiles have been created yet.
 *
 * @throws std::invalid_argument if width or height is zero.
 * @throws std::overflow_error   if width * height would overflow size_t.
 */
Grid::Grid(std::size_t width, std::size_t height)
    : m_width(0), m_height(0)  // Defer assignment until inputs are validated
{
    // Reject zero dimensions.
    if (width == 0 || height == 0) {
        throw std::invalid_argument("Grid dimensions must be positive");
    }

    // Guard against overflow in width * height before allocating m_cells.
    // This prevents wraparound on very large dimensions.
    if (width > std::numeric_limits<std::size_t>::max() / height) {
        throw std::overflow_error("Grid is too large");
    }

    // Store validated dimensions.
    m_width  = width;
    m_height = height;

    // Allocate and initialise all cells.
    m_cells.assign(m_width * m_height, Cell{});

    // No grass has been placed yet, so available food starts at 0.
    m_activeGrass = 0;
}

/**
 * @brief Randomly place requested counts of Grass, Water, and Shrubbery.
 *
 * Placement only occurs on Ground cells; counts must fit.
 * Maintains m_activeGrass via setCellType().
 *
 * @param grassCount     number of Grass tiles to place
 * @param waterCount     number of Water tiles to place
 * @param shrubberyCount number of Shrubbery tiles to place
 * @param rng            PRNG used for shuffling placement indices
 *
 * @throws std::invalid_argument if total > number of cells, or not enough Ground remains.
 */
void Grid::initialiseRandomTiles(std::size_t grassCount,
                                 std::size_t waterCount,
                                 std::size_t shrubberyCount,
                                 std::mt19937& rng) {
    const std::size_t total = grassCount + waterCount + shrubberyCount;
    if (total > m_cells.size()) {
        throw std::invalid_argument("Requested more tiles than cells in grid");
    }

    // Place each type randomly onto Ground tiles.
    placeRandom(TileType::Grass,     grassCount,     rng);
    placeRandom(TileType::Water,     waterCount,     rng);
    placeRandom(TileType::Shrubbery, shrubberyCount, rng);
}

/**
 * @brief Convenience overload that seeds its own RNG.
 */
void Grid::initialiseRandomTiles(std::size_t grassCount,
                                 std::size_t waterCount,
                                 std::size_t shrubberyCount,
                                 unsigned rngSeed) {
    std::mt19937 rng(rngSeed);  // local PRNG for repeatable/deterministic tests
    initialiseRandomTiles(grassCount, waterCount, shrubberyCount, rng);
}

/**
 * @brief Read-only access to the tile type at (x, y).
 *
 * Performs bounds checking to prevent undefined behavior.
 *
 * @throws std::out_of_range if (x, y) is outside the grid.
 */
Grid::TileType Grid::tileAt(std::size_t x, std::size_t y) const {
    if (x >= m_width || y >= m_height) {
        throw std::out_of_range("Grid::tileAt - index out of bounds");
    }
    return m_cells[index(x, y)].type;
}

/**
 * @brief Helper: place count tiles of a specific type on random Ground cells.
 *
 * Gathers indices of all Ground cells, validates there are enough, shuffles them,
 * and then assigns the first count cells to the requested type via setCellType(),
 * which keeps m_activeGrass consistent.
 *
 * @throws std::invalid_argument if count exceeds the number of Ground cells.
 */
void Grid::placeRandom(TileType type, std::size_t count, std::mt19937& rng) {
    if (count == 0) return;  // No tiles requested, do nothing

    // Collect indices of all current Ground cells.
    std::vector<std::size_t> groundIdx;
    groundIdx.reserve(m_cells.size());
    for (std::size_t i = 0; i < m_cells.size(); ++i) {
        if (m_cells[i].type == TileType::Ground) groundIdx.push_back(i);
    }

    // Throw an error if there aren't enough Ground tiles
    if (count > groundIdx.size()) {
        throw std::invalid_argument("Not enough Ground tiles available to place requested tiles");
    }

    // Randomise selection, then take the first count indices.
    std::shuffle(groundIdx.begin(), groundIdx.end(), rng);
    for (std::size_t i = 0; i < count; ++i) {
        setCellType(groundIdx[i], type);
    }
}

/**
 * @brief Change a cell's type and keep the grass/food bookkeeping correct.
 *
 * If active Grass is removed, decrement the food counter.
 * If a cell is set to Grass, mark it active and increment the counter.
 * This is temporary until regrowing behaviour is fully implemented
 */
void Grid::setCellType(std::size_t idx, TileType type) {
    Cell& cell = m_cells[idx];

    // When active Grass is removed: update the food counter.
    if (cell.type == TileType::Grass && cell.grassActive) {
        m_activeGrass -= 1;
        cell.grassActive = false;
    }

    // Assign the new type.
    cell.type = type;

    // When a Grass tile is placed it immediately becomes active.
    if (cell.type == TileType::Grass) {
        cell.grassActive = true;
        m_activeGrass += 1;
    }
}
