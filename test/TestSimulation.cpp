#include "Grid.hpp"
#include "Rabbit.hpp"
#include "Simulation.hpp"
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <catch2/matchers/catch_matchers_all.hpp>
#include <unordered_map>
#include <random>
#include <queue>
#include <algorithm>
#include <limits>
#include <sstream>

using namespace Catch::Matchers;

// Test access struct for Grid
// Allows test code to modify the grid's internal state directly.
struct GridTestAccess {
    static void setTerrainAt(Grid& g, std::size_t x, std::size_t y, Grid::TileType t) {
        g.setCellType(g.index(x, y), t);
    }
};

// Test access struct for Simulation
// Allows test code to place animals directly.
struct SimulationTestAccess {
    static void stepRabbits(Simulation& s) { s.stepRabbits(); }
    static void stepFoxes(Simulation& s)   { s.stepFoxes(); }
};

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

// Helper function to create a Rabbit for testing.
static Rabbit makeRabbit(std::size_t x, std::size_t y,
                         double eThres, double tThres,
                         double restless,
                         double energy,
                         double thirst,
                         int actionDelay = 3,
                         Rabbit::State state = Rabbit::State::Idle) {
    return Rabbit(x, y,
                  actionDelay,
                  /*energyThreshold*/ eThres,
                  /*thirstThreshold*/ tThres,
                  /*libidoThreshold*/ 0.9,
                  /*libidoGain*/ 0.01,
                  /*restlessness*/ restless,
                  /*energy*/ energy,
                  /*thirst*/ thirst,
                  /*libido*/ 0.0,
                  /*waitTime*/ 0,
                  state);
}

TEST_CASE("Rabbit state's have correct priority", "[rabbit][state]") {
    // Thirst should be prioritised over hunger.
    Rabbit a = makeRabbit(2,2, 0.6, 0.2, 0.0, 0.5, 0.21);
    REQUIRE(a.checkState() == Rabbit::State::Thirsty);

    // If the energy is low and the rabbit isn't thirsty, it should be hungry.
    Rabbit b = makeRabbit(2,2, 0.5, 0.3, 0.0, 0.5, 0.1);
    REQUIRE(b.checkState() == Rabbit::State::Hungry);

    // Otherwise the rabbit should be idle.
    Rabbit c = makeRabbit(2,2, 0.3, 0.3, 0.0, 0.9, 0.1);
    REQUIRE(c.checkState() == Rabbit::State::Idle);
}

TEST_CASE("Restless rabbits should move and expend energy", "[rabbit][idle]") {
    // Create grid and rabbit.
    Grid g(5,5);
    Rabbit r = makeRabbit(2,2, 0.5, 0.5, 1.0, 1.0, 0.0);
    std::mt19937 rng(123);

    // Record initial position and energy.
    const std::size_t x0 = r.x(), y0 = r.y();
    const double E0 = r.energy();

    // Act idle and check for movement.
    REQUIRE(r.actIdle(g, rng, Rabbit::OccupancyQuery{}));
    REQUIRE(r.waitTime() == r.actionDelay());

    // Take steps
    REQUIRE( std::llabs((long long)r.x() - (long long)x0)
           + std::llabs((long long)r.y() - (long long)y0) == 1 );

    REQUIRE(r.energy() == std::max(0.0, E0 - Rabbit::MovementEnergyPenalty));
}

TEST_CASE("Rabbits should have the correct sensory radius", "[rabbit][sense]") {
    Grid g(7,7);
    Rabbit r = makeRabbit(0, 0, 0.5, 0.5, 0.0, 1.0, 0.0);

    // Cells in sense radius should return true.
    REQUIRE(r.inSenseRadius(r.x() + Rabbit::SenseRadius, r.y()));
    // Cells outside sense radius should return false.
    REQUIRE_FALSE(r.inSenseRadius(r.x() + Rabbit::SenseRadius + 1, r.y()));

    // forEachInSenseRadius should always be within bounds.
    bool inBounds = true;
    r.forEachInSenseRadius(g, [&](std::size_t x, std::size_t y, int d2){
        inBounds = inBounds && (x < g.width()) && (y < g.height());
        const long long dx = (long long)x - (long long)r.x();
        const long long dy = (long long)y - (long long)r.y();
        inBounds = inBounds && (dx*dx + dy*dy == d2);
        inBounds = inBounds && (d2 <= (long long)Rabbit::SenseRadius * Rabbit::SenseRadius);
    });
    REQUIRE(inBounds);
}

TEST_CASE("Hungry rabbits should eat when adjacent to active grass", "[rabbit][hungry]") {
    Grid g(5,5);
    // Place edible grass tile
    GridTestAccess::setTerrainAt(g, 3, 2, Grid::TileType::Grass);
    REQUIRE(g.foodAvailable() == 1);
    REQUIRE(g.isGrassActive(3,2));

    // Spawn hungry rabbit
    Rabbit r = makeRabbit(2,2, 0.8, 0.9, 0.0, 0.2, 0.0);
    std::mt19937 rng(69);

    const bool acted = r.actHungry(g, rng, Rabbit::OccupancyQuery{});
    REQUIRE(acted);
    REQUIRE(r.energy() == 1.0);      // Energy should be restored from eating.
    REQUIRE_FALSE(g.isGrassActive(3,2));     // Grass should be inactive and begin regrowing.
    REQUIRE(g.foodAvailable() == 0); // No food should be left since it was eaten.
    REQUIRE(r.waitTime() == r.actionDelay()); // Wait time should match action delay.
}

TEST_CASE("Hungry rabbits move toward food and eat in the same action", "[rabbit][hungry]") {
    // Create grid and ensure active grass tile is placed successfully.
    Grid g(5,5);
    GridTestAccess::setTerrainAt(g, 3, 2, Grid::TileType::Grass);
    REQUIRE(g.isGrassActive(3,2));

    // Spawn hungry rabbit
    Rabbit r = makeRabbit(1,2, 0.8, 0.9, 0.0, 0.2, 0.0);
    std::mt19937 rng(7);

    // Rabbit should act and consume action.
    const bool acted = r.actHungry(g, rng, Rabbit::OccupancyQuery{});
    REQUIRE(acted);

    // Rabbit should move towards food and eat in the same action.
    REQUIRE(r.x() == 2);
    REQUIRE(r.y() == 2);
    REQUIRE_FALSE(g.isGrassActive(3,2)); // Grass should be eaten (inactive).
    REQUIRE(r.energy() == 1.0); // Energy should be restored from eating.
    REQUIRE(r.waitTime() == r.actionDelay()); // Wait time should match action delay.
}

TEST_CASE("Thirsty rabbits should drink and water shouldn't be consumed", "[rabbit][thirsty]") {
    // Create grid and place water tile.
    Grid g(5,5);
    GridTestAccess::setTerrainAt(g, 3, 2, Grid::TileType::Water);

    // Spawn thirsty rabbit
    Rabbit r = makeRabbit(2,2, 0.8, 0.2, 0.0, 1.0, 0.25);
    std::mt19937 rng(42);

    // Rabbit should drink and reset thirst.
    REQUIRE(r.actThirsty(g, rng, Rabbit::OccupancyQuery{}));
    REQUIRE(r.thirst() == 0.0);
    // Water tile should remain.
    REQUIRE(g.tileAt(3,2) == Grid::TileType::Water);
    REQUIRE(r.waitTime() == r.actionDelay()); // Wait time should match action delay.
}

TEST_CASE("Thirsty rabbits should move toward water and drink in the same action", "[rabbit][thirsty]") {
    // Create grid and spawn water tile
    Grid g(5,5);
    GridTestAccess::setTerrainAt(g, 3, 2, Grid::TileType::Water);

    // Spawn thirsty rabbit
    Rabbit r = makeRabbit(2,2, 0.8, 0.2, 0.0, 1.0, 0.25);
    std::mt19937 rng(42);

    const bool acted = r.actThirsty(g, rng, Rabbit::OccupancyQuery{});
    REQUIRE(acted);
    // Rabbit should move towards water and drink in the same action.
    // Rabbit should be adjacent to water tile.
    REQUIRE(r.x() == 2);
    REQUIRE(r.y() == 2);
    REQUIRE(r.thirst() == 0.0); // Thirst should be reset after drinking.
    REQUIRE(g.tileAt(3,2) == Grid::TileType::Water); // Water tile should remain.
    REQUIRE(r.waitTime() == r.actionDelay()); // Wait time should match action delay.
}

TEST_CASE("Thirsty rabbits should idle if no water nearby", "[rabbit][thirsty][idle]") {
    // Create empty grid
    Grid g(5,5);
    // Spawn thirsty rabbit
    Rabbit r = makeRabbit(2,2, 0.8, 0.2, 1.0, 1.0, 0.25);
    std::mt19937 rng(64);

    // Record initial coordinates
    const std::size_t x0 = r.x(), y0 = r.y();
    // Rabbit should idle if no water nearby
    const bool acted = r.actThirsty(g, rng, Rabbit::OccupancyQuery{});
    REQUIRE(acted); // Rabbbit should have acted.
    // Rabbit should move (idle behaviour).
    REQUIRE( std::llabs((long long)r.x() - (long long)x0)
           + std::llabs((long long)r.y() - (long long)y0) == 1 );   
}

TEST_CASE("Running out of energy should mark rabbit as dead", "[rabbit][death]") {
    // Create an empty grid
    Grid g(5,5);
    // Spawn a restless rabbit with minimal energy.
    Rabbit r = makeRabbit(2,2, 0.5, 0.5, 1.0, Rabbit::MovementEnergyPenalty, 0.0);
    std::mt19937 rng(7);

    // Rabbit should move and die.
    REQUIRE(r.actIdle(g, rng, Rabbit::OccupancyQuery{})); // Movement energy should be expended
    REQUIRE(r.isDead()); // Energy reaching 0 should result in death :(
    REQUIRE(r.state() == Rabbit::State::Dead); // Check that rabbit is dead
}

TEST_CASE("A rabbit with maximum thirst should die on the next timestep", "[rabbit][death]") {
    // Create a grid
    Grid g(5,5);
    // Spawn very thirsty rabbit.
    Rabbit r = makeRabbit(2,2, 0.8, 0.2, 0.0, 1.0, 1.0);
    r.update(); // The rabbit should die on this step
    REQUIRE(r.isDead()); // Check that the rabbit is dead.
}

// Helper function to spawn libidinous rabbit
static Rabbit makeLibidinousRabbit(std::size_t x, std::size_t y, double energy=1.0, double thirst=0.0) {
    return Rabbit(x, y,
                  /*actionDelay*/ 3,
                  /*energyThreshold*/ 0.2,
                  /*thirstThreshold*/ 0.8,
                  /*libidoThreshold*/ 0.5,
                  /*libidoGain*/ 0.05,
                  /*restlessness*/ 0.0,
                  /*energy*/ energy,
                  /*thirst*/ thirst,
                  /*libido*/ 1.0,
                  /*waitTime*/ 0,
                  /*state*/ Rabbit::State::Libidinous);
}

TEST_CASE("Adjacent libidinous rabbits should produce offspring and lose energy/libido", "[rabbit][breed]") {
    Grid g(5,5);
    Simulation sim(g, false, 1000, 69);

    // Place two adjacent libidinous rabbits
    Rabbit a = makeLibidinousRabbit(2,2, 1.0, 0.0);
    Rabbit b = makeLibidinousRabbit(3,2, 1.0, 0.0);
    sim.addRabbit(a);
    sim.addRabbit(b);

    std::ostringstream sink;
    sim.run(1, sink); // Run one step to allow breeding

    REQUIRE(sim.rabbitCount() == 3); // baby added

    const auto& rabbits = sim.rabbits();
    REQUIRE(rabbits.size() == 3);

    // Parents should lose libido and energy
    REQUIRE(rabbits[0].libido() == Catch::Approx(0.0));
    REQUIRE(rabbits[1].libido() == Catch::Approx(0.0));
    REQUIRE(rabbits[0].energy() == Catch::Approx(0.5995));
    REQUIRE(rabbits[1].energy() == Catch::Approx(0.5995));

    // Baby should have valid trait ranges
    const Rabbit& baby = rabbits[2];
    REQUIRE(baby.energy() == Catch::Approx(0.6));
    REQUIRE(baby.thirst() == Catch::Approx(0.0));
    REQUIRE(baby.actionDelay() >= 1);
    REQUIRE(baby.restlessness() >= 0.0);
    REQUIRE(baby.restlessness() <= 1.0);
    REQUIRE(baby.libidoGainPerStep() >= 0.0);
    REQUIRE(baby.libidoGainPerStep() <= 1.0);
    REQUIRE(baby.energyThreshold() >= 0.0);
    REQUIRE(baby.energyThreshold() <= 1.0);
    REQUIRE(baby.thirstThreshold() >= 0.0);
    REQUIRE(baby.thirstThreshold() <= 1.0);
    REQUIRE(baby.libidoThreshold() >= 0.0);
    REQUIRE(baby.libidoThreshold() <= 1.0);
}

TEST_CASE("Libidinous rabbits should not mate if no valid tile is available", "[rabbit][breed]") {
    // Create a small grid.
    Grid g(3,3);
    // Fill grid with water tiles to forbid birth placement.
    for (std::size_t y=0;y<3;++y)
        for (std::size_t x=0;x<3;++x)
            GridTestAccess::setTerrainAt(g, x, y, Grid::TileType::Water);
    
    // Place 2 ground tiles for parents.
    GridTestAccess::setTerrainAt(g, 1,1, Grid::TileType::Ground);
    GridTestAccess::setTerrainAt(g, 2,1, Grid::TileType::Ground);

    // Spawn 2 libidinous rabbits.
    Simulation sim(g, false, 1000, 7u);
    sim.addRabbit(makeLibidinousRabbit(1,1));
    sim.addRabbit(makeLibidinousRabbit(2,1));

    // Run simulation for 1 step.
    std::ostringstream sink;
    sim.run(1, sink);

    REQUIRE(sim.rabbitCount() == 2); // No offspring should be born.
}

TEST_CASE("Non adjacent libidinous rabbits should move towards each other to mate", "[rabbit][breed]") {
    // Generate a grid with enough space to move and produce offspring.
    Grid g(7, 3);

    // Use seeded constructor for deterministic test.
    Simulation sim(g, /*useColour*/false, /*outputInterval*/1000, /*seed*/69);

    // Spawn 2 rabbits which can sense each other.
    sim.addRabbit(makeLibidinousRabbit(1, 1));
    sim.addRabbit(makeLibidinousRabbit(4, 1));

    // There should be 2 non adjacent rabbits.
    REQUIRE(sim.rabbitCount() == 2);
    {
        const auto& rabbits = sim.rabbits();
        REQUIRE_FALSE(Rabbit::isAdjacent(rabbits[0].x(), rabbits[0].y(), rabbits[1].x(), rabbits[1].y()));
    }

    // Run 1 timestep.
    std::ostringstream sink;
    sim.run(1, sink);

    // The baby should increase the population by 1.
    REQUIRE(sim.rabbitCount() == 3);

    const auto& rabbits = sim.rabbits();
    const Rabbit& parentA = rabbits[0];
    const Rabbit& parentB = rabbits[1];
    const Rabbit& baby    = rabbits[2];

    // Parents should now be adjacent.
    REQUIRE(Rabbit::isAdjacent(parentA.x(), parentA.y(), parentB.x(), parentB.y()));

    // Baby should be adjacent to one of the parents.
    REQUIRE((
        Rabbit::isAdjacent(baby.x(), baby.y(), parentA.x(), parentA.y()) ||
        Rabbit::isAdjacent(baby.x(), baby.y(), parentB.x(), parentB.y())
    ));

    // Parents should lose libido.
    REQUIRE(parentA.libido() == 0.0);
    REQUIRE(parentB.libido() == 0.0);

    // Parents should lose energy.
    REQUIRE(parentA.energy() == 0.5975);
    REQUIRE(parentB.energy() == 0.5975);

    // Baby should have 0.6 energy.
    REQUIRE(baby.energy() == 0.6);
}

TEST_CASE("Thirsty rabbits shouldn't attempt to mate", "[rabbit][breed][thirst]") {
    Grid g(5,5);
    // Place water tiles next to thirsty parents.
    GridTestAccess::setTerrainAt(g, 2,1, Grid::TileType::Water);
    GridTestAccess::setTerrainAt(g, 3,1, Grid::TileType::Water);

    // Create seeded simulation for deterministic test.
    Simulation sim(g, false, 1000, 7);

    // Spawn adjacent, thirsty rabbits.
    Rabbit a = Rabbit(2,2, /*actionDelay*/3, 0.2, 0.8, 0.5, 0.05, 0.0,
                      /*energy*/1.0, /*thirst*/0.95, /*libido*/1.0, /*wait*/0, Rabbit::State::Libidinous);
    Rabbit b = Rabbit(3,2, /*actionDelay*/3, 0.2, 0.8, 0.5, 0.05, 0.0,
                      /*energy*/1.0, /*thirst*/0.95, /*libido*/1.0, /*wait*/0, Rabbit::State::Libidinous);

    sim.addRabbit(a);
    sim.addRabbit(b);

    // Run simulation for 1 step.
    std::ostringstream sink;
    sim.run(1, sink);

    // No baby should have spawned.
    REQUIRE(sim.rabbitCount() == 2);
}

TEST_CASE("Rabbits outside sense radius should not attempt to mate", "[rabbit][breed][sense]") {
    // Generate a grid with enough space to move and produce offspring.
    Grid g(10,3);
    Simulation sim(g, false, 1000, 123);

    // Spawn 2 rabbits outside of each others' sense radius
    // Restlessness is 0 to avoid idle wandering.
    Rabbit a = Rabbit(1,1, 3, 0.2, 0.8, 0.5, 0.05, 0.0, 1.0, 0.0, 1.0, 0, Rabbit::State::Libidinous);
    Rabbit b = Rabbit(5,1, 3, 0.2, 0.8, 0.5, 0.05, 0.0, 1.0, 0.0, 1.0, 0, Rabbit::State::Libidinous);
    sim.addRabbit(a);
    sim.addRabbit(b);

    // Record initial rabbits statistics.
    const auto initialRabbits = sim.rabbits();
    REQUIRE(initialRabbits.size() == 2); // Should be 2 rabbits

    // Run simulation for 1 step.
    std::ostringstream sink;
    sim.run(1, sink);

    // No child should have spawned.
    REQUIRE(sim.rabbitCount() == 2); // Should still have 2 rabbits

    // Record new rabbit positions.
    const auto& after = sim.rabbits();
    // Rabbits should have the same position
    REQUIRE(after[0].x() == initialRabbits[0].x());
    REQUIRE(after[0].y() == initialRabbits[0].y());
    REQUIRE(after[1].x() == initialRabbits[1].x());
    REQUIRE(after[1].y() == initialRabbits[1].y());
}

TEST_CASE("Rabbit hides in nearest bush and stays hidden while scared", "[rabbit][scared][bush]") {
    // Create a grid and place a bush tile.
    Grid grid(5, 5);
    GridTestAccess::setTerrainAt(grid, 2, 2, Grid::TileType::Shrubbery);

    // Run deterministic simulation.
    Simulation sim(grid, /*useColour*/false, /*outputInterval*/1, /*seed*/69);

    // Place a fox.
    Fox fox(/*x*/4, /*y*/2,
            /*actionDelay*/1,
            /*energyThreshold*/0.5,
            /*thirstThreshold*/0.8,
            /*libidoThreshold*/1.0,
            /*libidoGain*/0.0,
            /*restlessness*/0.0,
            /*energy*/0.2,  // Fox should be hungry
            /*thirst*/0.0,
            /*libido*/0.0,
            /*waitTime*/0,
            Fox::State::Idle);
    sim.addFox(fox);

    // Place a rabbit which can sense fox.
    Rabbit r(/*x*/1, /*y*/2,
                /*actionDelay*/1,
                /*energyThr*/0.2, /*thirstThr*/0.8, /*libidoThr*/0.9,
                /*libidoGain*/0.0, /*restlessness*/0.0,
                /*energy*/1.0, /*thirst*/0.0, /*libido*/0.0,
                /*waitTime*/0,
                Rabbit::State::Idle);
    sim.addRabbit(r);

    // Advancing the rabbit's state should cause it to become scared.
    SimulationTestAccess::stepRabbits(sim);
    const auto& R = sim.rabbits().front();
    REQUIRE(R.state() == Rabbit::State::Scared);

    // There should be 1 rabbit.
    REQUIRE(sim.rabbits().size() == 1);

    // Rabbit should have hidden in the bush at (2,2).
    REQUIRE(R.x() == 2);
    REQUIRE(R.y() == 2);

    // Advance the rabbit again.
    SimulationTestAccess::stepRabbits(sim);

    // Rabbit should still be there (still 1).
    REQUIRE(sim.rabbits().size() == 1);

    // Rabbit should still be scared in the same spot/bush.
    REQUIRE(R.state() == Rabbit::State::Scared);
    REQUIRE(R.x() == 2);
    REQUIRE(R.y() == 2);
    REQUIRE(sim.grid().tileAt(2, 2) == Grid::TileType::Shrubbery);
}

TEST_CASE("Foxes cannot hunt/eat rabbits in bushes", "[fox][hunt][bush]") {
    // Create a grid and place a bush.
    Grid grid(3, 3);
    GridTestAccess::setTerrainAt(grid, 1, 1, Grid::TileType::Shrubbery);

    // Create a seeded simulation for deterministic test.
    Simulation sim(grid, /*useColour*/false, /*outputInterval*/1, /*Seed*/7);

    // Place a rabbit in the bush.
    Rabbit r(/*x*/1, /*y*/1,
             /*actionDelay*/1,
             /*energyThr*/0.2, /*thirstThr*/0.8, /*libidoThr*/0.9,
             /*libidoGain*/0.0, /*restlessness*/0.0,
             /*energy*/1.0, /*thirst*/0.0, /*libido*/0.0,
             /*waitTime*/0,
             Rabbit::State::Idle);
    sim.addRabbit(r);

    // Place a hungry fox adjacent to the rabbit.
    Fox f(/*x*/1, /*y*/2,
          /*actionDelay*/1,
          /*energyThreshold*/0.9,
          /*thirstThreshold*/0.99,
          /*libidoThreshold*/1.0,
          /*libidoGain*/0.0,
          /*restlessness*/0.0,
          /*energy*/0.1,
          /*thirst*/0.0,
          /*libido*/0.0,
          /*waitTime*/0,
          Fox::State::Idle);
    sim.addFox(f);

    // Advance both animals
    SimulationTestAccess::stepRabbits(sim);
    SimulationTestAccess::stepFoxes(sim);

    // The rabbit should still be alive in the bush
    REQUIRE(sim.rabbits().size() == 1);
    const auto& R = sim.rabbits().front();
    REQUIRE_FALSE(R.isDead());
    REQUIRE(sim.grid().tileAt(R.x(), R.y()) == Grid::TileType::Shrubbery);
}