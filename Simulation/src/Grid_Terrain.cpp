#include "Grid.hpp"
#include <random>
#include <vector>

/**
 * @brief Place a single continuous body of water of up to desiredTiles cells.
 *
 * Starts from a random Ground cell and expands to neighbours.
 * Converts only Ground tiles to Water, never overwriting non Ground tiles.
 * If expansion becomes impossible (no valid neighbours), the function returns early.
 *
 * @param desiredTiles  Maximum number of water tiles to place (0 should be a no-op).
 * @param rngSeed       Seed for deterministic placement (useful for testing).
 * @return Number of water tiles actually placed.
 */
std::size_t Grid::placeContinuousWater(std::size_t desiredTiles, unsigned rngSeed) {
    std::mt19937 rng(rngSeed);
    return placeContinuousWater(desiredTiles, rng);
}

/**
 * @brief Place a single continuous body of water of up to desiredTiles cells.
 *
 * Overload taking an RNG instance.
 */
std::size_t Grid::placeContinuousWater(std::size_t desiredTiles, std::mt19937& rng) {
    // If no water is requested, none is placed.
    if (desiredTiles == 0) return 0;

    // Collect indices of all Ground tiles for conversion.
    std::vector<std::size_t> groundIdx;
    groundIdx.reserve(m_cells.size());
    for (std::size_t i = 0; i < m_cells.size(); ++i) {
        if (m_cells[i].type == TileType::Ground) groundIdx.push_back(i);
    }
    // If there is no available Ground, nothing can be placed.
    if (groundIdx.empty()) return 0;

    // Choose a random Ground tile as the seed of the pond.
    std::uniform_int_distribution<std::size_t> pickStart(0, groundIdx.size() - 1);
    std::size_t start = groundIdx[pickStart(rng)];

    // Helper to add valid Ground neighbours of idx to the pond.
    auto addNeighbours = [&](std::size_t idx,
                             std::vector<std::size_t>& queue,
                             std::vector<char>& inQueue,
                             const std::vector<char>& inPond) {
        const std::size_t x = idx % m_width;
        const std::size_t y = idx / m_width;

        auto try_add = [&](std::size_t nidx) {
            // Only add if it's a Ground tile and not already in the pond/queue.
            if (!inPond[nidx] && !inQueue[nidx] && m_cells[nidx].type == TileType::Ground) {
                queue.push_back(nidx);
                inQueue[nidx] = 1;
            }
        };

        if (x > 0)             try_add(idx - 1);
        if (x + 1 < m_width)   try_add(idx + 1);
        if (y > 0)             try_add(idx - m_width);
        if (y + 1 < m_height)  try_add(idx + m_width);
    };

    // Queue of candidate Ground tiles to expand into.
    std::vector<std::size_t> queue;
    queue.reserve(desiredTiles * 4);

    // Checks for tiles already in queue and pond.
    std::vector<char> inQueue(m_cells.size(), 0);
    std::vector<char> inPond(m_cells.size(), 0);

    // Seed the pond with the starting Ground cell.
    setCellType(start, TileType::Water);
    inPond[start]   = 1;
    std::size_t placed = 1;

    // Prime the queue with neighbours of the seed.
    addNeighbours(start, queue, inQueue, inPond);

    // Grow until reaching the requested size or running out of queue tiles.
    while (placed < desiredTiles && !queue.empty()) {
        // Randomly pick a queue entry and remove it.
        // This will cause the pool to expand randomly.
        std::uniform_int_distribution<std::size_t> pickF(0, queue.size() - 1);
        std::size_t fi  = pickF(rng);
        std::size_t idx = queue[fi];
        queue[fi] = queue.back();
        queue.pop_back();
        inQueue[idx] = 0;

        // Ensure the tile is still a Ground tile before converting.
        // This will prevent stale entries and drift.
        if (m_cells[idx].type != TileType::Ground) continue;

        // Convert to water and expand from here.
        setCellType(idx, TileType::Water);
        inPond[idx] = 1;
        ++placed;

        addNeighbours(idx, queue, inQueue, inPond);
    }

    // Return actual number of water tiles placed.
    // This may be less than the desired number if there are not enough valid Ground tiles.
    return placed;
}
