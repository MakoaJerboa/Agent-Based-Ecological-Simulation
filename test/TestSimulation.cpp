#include "Grid.hpp"
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_all.hpp>
#include <unordered_map>
#include <random>
#include <queue>
#include <algorithm>
#include <limits>

using namespace Catch::Matchers;

TEST_CASE( "A test", "Example test" ) {
  int a = 5;
  REQUIRE( a < 6 );
}

TEST_CASE("Grid constructs to Ground and reports dimensions", "[grid]") {
    Grid g(8, 5);
    REQUIRE(g.width() == 8);
    REQUIRE(g.height() == 5);

    // Checks that all tiles are initialised to Ground.
    for (std::size_t y = 0; y < g.height(); ++y)
        for (std::size_t x = 0; x < g.width(); ++x)
            REQUIRE(g.tileAt(x, y) == Grid::TileType::Ground);

    REQUIRE(g.foodAvailable() == 0); // Since all tiles are ground, food count should be 0.
}

TEST_CASE("Random tile initialisation places the right counts", "[grid]") {
    Grid g(10, 10);
    std::mt19937 rng(1234);
    const std::size_t grass = 20, water = 10, shrub = 5;

    g.initialiseRandomTiles(grass, water, shrub, rng);

    std::size_t cGround = 0, cGrass = 0, cWater = 0, cShrub = 0;
    
    // Counts the number of each type of tile.
    for (std::size_t y = 0; y < g.height(); ++y)
        for (std::size_t x = 0; x < g.width(); ++x)
            switch (g.tileAt(x, y)) {
                case Grid::TileType::Ground:    ++cGround; break;
                case Grid::TileType::Grass:     ++cGrass;  break;
                case Grid::TileType::Water:     ++cWater;  break;
                case Grid::TileType::Shrubbery: ++cShrub;  break;
            }

    // Ensures the correct number of each tile type is present.
    REQUIRE(cGrass == grass);
    REQUIRE(cWater == water);
    REQUIRE(cShrub == shrub);
    REQUIRE(cGround + cGrass + cWater + cShrub == 100);
    REQUIRE(g.foodAvailable() == cGrass); // Ensures food supply is being counted correctly.
}

TEST_CASE("Grid constructor rejects zero dimensions", "[grid][exceptions]") {
    REQUIRE_THROWS_AS(Grid(0, 5), std::invalid_argument);
    REQUIRE_THROWS_AS(Grid(7, 0), std::invalid_argument);
}

TEST_CASE("tileAt enforces bounds", "[grid][exceptions]") {
    Grid g(3, 2); // Creates a 3x2 grid for the test.

    // Tests valid positions.
    REQUIRE_NOTHROW(g.tileAt(0, 0));
    REQUIRE_NOTHROW(g.tileAt(2, 1));

    // Tests out of bounds positions.
    REQUIRE_THROWS_AS(g.tileAt(3, 0), std::out_of_range);
    REQUIRE_THROWS_AS(g.tileAt(0, 2), std::out_of_range);
    REQUIRE_THROWS_AS(g.tileAt(10, 10), std::out_of_range);
}

TEST_CASE("initialiseRandomTiles rejects requests that exceed capacity",
          "[grid][exceptions]") {
    Grid g(4, 4); // Creates 16 cells
    std::mt19937 rng(42); // Uses a fixed seed for reproducibility.

    // Requesting 17 tiles is impossible and should throw an error.
    REQUIRE_THROWS_AS(g.initialiseRandomTiles(/*grass*/10, /*water*/6, /*shrub*/1, rng),
                      std::invalid_argument);
}

TEST_CASE("initialiseRandomTiles produces deterministic layout with fixed seed",
          "[grid][determinism]") {
    // Specifies grid parameters.
    const std::size_t W = 10, H = 10;
    const std::size_t grass = 20, water = 30, shrub = 10;

    // Creates 2 grids with the same seed.
    Grid a(W, H), b(W, H);
    std::mt19937 rngA(1337), rngB(1337);

    // Initialises both grids with the same parameters.
    a.initialiseRandomTiles(grass, water, shrub, rngA);
    b.initialiseRandomTiles(grass, water, shrub, rngB);

    // Both grids should be identical.
    for (std::size_t y = 0; y < H; ++y)
        for (std::size_t x = 0; x < W; ++x)
            REQUIRE(a.tileAt(x, y) == b.tileAt(x, y));
}

// Test access struct for Grid
// Allows test code to modify the grid's internal state directly.
struct GridTestAccess {
    static void setTerrainAt(Grid& g, std::size_t x, std::size_t y, Grid::TileType t) {
        g.setCellType(g.index(x, y), t);
    }
};

TEST_CASE("Grass can be eaten and regrows after the chosen delay", "[grid][grass]") {
    // Creates a 4x4 grid with one grass tile
    Grid g(4, 4);
    GridTestAccess::setTerrainAt(g, 1, 2, Grid::TileType::Grass);

    // Ensures the grass tile is active and food count is correct.
    REQUIRE(g.foodAvailable() == 1);
    REQUIRE(g.isGrassActive(1, 2));

    // Sets the grass regrow time and eats the grass.
    g.setGrassRegrowTime(3);
    REQUIRE(g.eatGrassAt(1, 2));
    // The grass should not be active
    REQUIRE_FALSE(g.isGrassActive(1, 2));
    REQUIRE(g.foodAvailable() == 0);

    g.step(); REQUIRE(g.foodAvailable() == 0);
    g.step(); REQUIRE(g.foodAvailable() == 0);
    // Until it grows back
    g.step(); REQUIRE(g.foodAvailable() == 1);
    // The grass in that cell should be active again
    REQUIRE(g.isGrassActive(1, 2));

    // Check the food history exists, has the correct number of entries
    // and is consistent with the foodAvailable() at the last step.
    const auto& hist = g.foodHistory();
    REQUIRE(hist.size() >= 3);
    REQUIRE(hist.back() == g.foodAvailable());
}

TEST_CASE("eatGrassAt does nothing for non Grass and already eaten cells", "[grid][grass]") {
    Grid g(3, 3);

    // Should not eat grass at non grass cell.
    REQUIRE_FALSE(g.eatGrassAt(0, 0));

    // Place a grass tile and make sure it is active and edible.
    GridTestAccess::setTerrainAt(g, 1, 1, Grid::TileType::Grass);
    REQUIRE(g.foodAvailable() == 1);
    REQUIRE(g.isGrassActive(1, 1));

    // eatGrass should succeed for this tile.
    REQUIRE(g.eatGrassAt(1, 1) == true);

    // Should not be able to eat inactive/already eaten cell.
    REQUIRE(g.eatGrassAt(1, 1) == false);
    REQUIRE(g.foodAvailable() == 0);
}

TEST_CASE("isGrassActive throws std::out_of_range for out of bounds positions", "[grid][bounds]") {
    Grid g(2, 3);

    // In bounds queries should not throw any errors.
    REQUIRE_NOTHROW(g.isGrassActive(0, 0));
    REQUIRE_NOTHROW(g.isGrassActive(1, 2));

    // Out of bounds queries should throw errors.
    REQUIRE_THROWS_AS(g.isGrassActive(2, 0), std::out_of_range); // X out of bounds
    REQUIRE_THROWS_AS(g.isGrassActive(0, 3), std::out_of_range); // Y out of bounds
    REQUIRE_THROWS_AS(g.isGrassActive(2, 3), std::out_of_range); // Both out of bounds

    // Large values should also be rejected.
    REQUIRE_THROWS_AS(g.isGrassActive(std::numeric_limits<std::size_t>::max(), 0), std::out_of_range);
    REQUIRE_THROWS_AS(g.isGrassActive(0, std::numeric_limits<std::size_t>::max()), std::out_of_range);
}

TEST_CASE("eatGrassAt throws std::out_of_range for out of bounds positions", "[grid][bounds]") {
    Grid g(2, 2);

    // Take note of the current amount of food.
    const std::size_t food_before = g.foodAvailable();

    // In bounds queries should not throw any errors.
    REQUIRE_NOTHROW(g.eatGrassAt(0, 0));
    REQUIRE(g.eatGrassAt(0, 0) == false);

    // Out of bounds queries should throw errors.
    REQUIRE_THROWS_AS(g.eatGrassAt(2, 0), std::out_of_range); // X out of bounds
    REQUIRE_THROWS_AS(g.eatGrassAt(0, 2), std::out_of_range); // Y out of bounds
    REQUIRE_THROWS_AS(g.eatGrassAt(2, 2), std::out_of_range); // Both out of bounds

    // Large values should also be rejected.
    REQUIRE_THROWS_AS(g.eatGrassAt(std::numeric_limits<std::size_t>::max(), 1), std::out_of_range);
    REQUIRE_THROWS_AS(g.eatGrassAt(1, std::numeric_limits<std::size_t>::max()), std::out_of_range);

    // The amount of food should not have changed
    REQUIRE(g.foodAvailable() == food_before);
    // The food history should be empty as it wasn't updated
    REQUIRE(g.foodHistory().empty());
}

// Helper function to count the number of tiles of a specific type.
static std::size_t countType(const Grid& g, Grid::TileType t) {
    std::size_t c = 0;
    for (std::size_t y = 0; y < g.height(); ++y)
        for (std::size_t x = 0; x < g.width(); ++x)
            if (g.tileAt(x, y) == t) ++c;
    return c;
}

TEST_CASE("placeContinuousWater creates a continuous pond and never overwrites non Ground",
          "[grid][water][continuous]") {
    Grid g(20, 20);

    // Generate a grid and fill it with everything except water.
    std::mt19937 rng(2025);
    g.initialiseRandomTiles(40, 0, 30, rng);
    
    // Count how many tiles of each type there are.
    const std::size_t grassBefore = countType(g, Grid::TileType::Grass);
    const std::size_t shrubBefore = countType(g, Grid::TileType::Shrubbery);
    const std::size_t groundBefore = countType(g, Grid::TileType::Ground);

    // Place a continuous body of water.
    const std::size_t requested = 50;
    const std::size_t placed = g.placeContinuousWater(requested, 1337);

    // Ensure water was placed within expected bounds.
    REQUIRE(placed >= 1);
    REQUIRE(placed <= requested);

    // Ensure no non Ground tiles were overwritten.
    REQUIRE(countType(g, Grid::TileType::Grass) == grassBefore);
    REQUIRE(countType(g, Grid::TileType::Shrubbery) == shrubBefore);

    // Ensure all placed water is accounted for.
    REQUIRE(countType(g, Grid::TileType::Water) == placed);

    // Find a water start.
    bool found = false;
    std::size_t sx = 0, sy = 0;
    for (std::size_t y = 0; y < g.height() && !found; ++y)
        for (std::size_t x = 0; x < g.width() && !found; ++x)
            if (g.tileAt(x, y) == Grid::TileType::Water) { sx = x; sy = y; found = true; }
    REQUIRE(found);

    // Count the connected water tiles.
    const std::size_t W = g.width(), H = g.height();
    std::vector<char> seen(W * H, 0);
    auto lin = [&](std::size_t x, std::size_t y) { return y * W + x; };

    // Start from the first water tile.
    std::queue<std::pair<std::size_t,std::size_t>> q;
    seen[lin(sx, sy)] = 1;
    q.push({sx, sy});

    // Initial count should be 0
    std::size_t connected = 0;

    // Iterate through cells and count connected water tiles.
    while (!q.empty()) {
        auto [x, y] = q.front(); q.pop();
        ++connected;

        auto tryPush = [&](std::size_t nx, std::size_t ny){
            if (nx < g.width() && ny < g.height()
                && !seen[lin(nx, ny)]
                && g.tileAt(nx, ny) == Grid::TileType::Water) {
                seen[lin(nx, ny)] = 1;
                q.push({nx, ny});
            }
        };
        if (x > 0)             tryPush(x-1, y);
        if (x + 1 < g.width()) tryPush(x+1, y);
        if (y > 0)             tryPush(x, y-1);
        if (y + 1 < g.height())tryPush(x, y+1);
    }

    // Ensure all connected water tiles are accounted for.
    REQUIRE(connected == placed);

    // Ensure no non water tiles were overwritten.
    REQUIRE(countType(g, Grid::TileType::Ground) == groundBefore - placed);
}

TEST_CASE("placeContinuousWater respects obstacles and returns early when stuck",
          "[grid][water][early]") {
    // Create a 7x7 grid of bushes.
    Grid g(7, 7);
    for (std::size_t y = 0; y < g.height(); ++y)
        for (std::size_t x = 0; x < g.width(); ++x)
            GridTestAccess::setTerrainAt(g, x, y, Grid::TileType::Shrubbery);

    // Create 5 Ground tiles around the bushes.
    const std::vector<std::pair<std::size_t,std::size_t>> island{
        {3,3},{3,2},{3,4},{2,3},{4,3}
    };
    for (auto [x,y] : island)
        GridTestAccess::setTerrainAt(g, x, y, Grid::TileType::Ground);

    // Ask for more water than the island can provide.
    const std::size_t placed = g.placeContinuousWater(10, 69);

    // Only the island size could be converted.
    REQUIRE(placed == island.size());

    // Verify no shrub cell was overwritten.
    for (std::size_t y = 0; y < g.height(); ++y)
        for (std::size_t x = 0; x < g.width(); ++x) {
            const bool onIsland = std::find(island.begin(), island.end(), std::pair{x,y}) != island.end();
            if (!onIsland) {
                REQUIRE(g.tileAt(x, y) == Grid::TileType::Shrubbery);
            }
        }
}

TEST_CASE("placeContinuousWater never converts Grass tiles", "[grid][water][safety]") {
    Grid g(10, 6);

    // Place 3 Grass tiles.
    GridTestAccess::setTerrainAt(g, 1, 1, Grid::TileType::Grass);
    GridTestAccess::setTerrainAt(g, 8, 2, Grid::TileType::Grass);
    GridTestAccess::setTerrainAt(g, 5, 4, Grid::TileType::Grass);
    const std::size_t foodBefore = g.foodAvailable();

    // Place a pond.
    (void)g.placeContinuousWater(12, 7);

    // Those grass tiles should not be overwritten.
    REQUIRE(g.tileAt(1,1) == Grid::TileType::Grass);
    REQUIRE(g.tileAt(8,2) == Grid::TileType::Grass);
    REQUIRE(g.tileAt(5,4) == Grid::TileType::Grass);
    // The amount of food should be unchanged.
    REQUIRE(g.foodAvailable() == foodBefore);
}