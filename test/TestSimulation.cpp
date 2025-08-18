#include "Grid.hpp"
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_all.hpp>
#include <unordered_map>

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