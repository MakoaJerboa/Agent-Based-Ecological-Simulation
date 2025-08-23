#include "Grid.hpp"
#include "Simulation.hpp"
#include "Rabbit.hpp"
#include <matplot/matplot.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <fstream>
#include <ostream>
#include <numeric>
#include <cmath>
#include <limits>
#include <iomanip>

namespace fs = std::filesystem;

struct Options {
    // Fall back to default behaviour if no argument specified.
    std::size_t N = 50;              // Width
    std::size_t M = 30;              // Height
    std::size_t rabbits = 120;       // Initial rabbit population
    std::size_t grass = 0;           // Initial grass tiles
    std::size_t water = 0;           // Initial water tiles
    std::size_t bushes = 0;          // Initial bush tiles
    std::size_t pools = 2;           // Number of continuous water bodies
    std::size_t poolSize = 120;      // Max size of continuous water bodies
    std::size_t totalTime = 1500;    // Number of timesteps to run
    std::size_t outputInterval = 100;// Interval between outputs
    std::string outDir = "../../outputs/section_4";
    bool help = false;
};

static void print_help(std::ostream& os) {
    os <<
R"(
Usage:
  RabbitSim [options]
  Default values will be used for unspecified flags.

Options:
  -h                    Show help message.
  -N <width>            Grid width.
  -M <height>           Grid height.
  -r <count>            Initial rabbit population.
  -g <count>            Number of random grass tiles to place.
  -w <count>            Number of random water tiles to place.
  -b <count>            Number of random bush tiles to place.
  -p <count>            Number of contiguous water bodies to place.
  -s <size>             Maximum number of tiles per pond.
  -t <timesteps>        Number of timesteps to run.
  -i <interval>         Output interval.
  -o <dir>              Output directory.)";
}

/// Parses terminal input, and returns false if there are no errors or an empty input.
static bool parse_input(std::string_view s, std::size_t& out) {
    if (s.empty()) return false;
    std::size_t pos = 0;
    try {
        unsigned long long v = std::stoull(std::string{s}, &pos, 10);
        if (pos != s.size()) return false;
        out = static_cast<std::size_t>(v);
        return true;
    } catch (...) { return false; }
}

/// Ensures the output directory is valid.
static std::string validate_output_dir(std::string_view sv) {
    if (sv.empty()) throw std::invalid_argument("-o: path must not be empty");
    fs::path path{std::string{sv}};
    path = path.lexically_normal();

    std::error_code error;
    if (!fs::exists(path, error)) {
        throw std::invalid_argument("-o: no such directory: " + path.string());
    }
    if (!fs::is_directory(path, error)) {
        throw std::invalid_argument("-o: path exists but is not a directory: " + path.string());
    }
    return path.string();
}

/// Parses input arguments to select correct simulation options.
static void parse_args(int argc, char** argv, Options& opt) {
    if (argc == 1) { opt.help = true; return; }

    for (int i = 1; i < argc; ++i) {
        std::string_view a{argv[i]};
        auto need = [&](int& i) -> std::string_view {
            if (i + 1 >= argc) throw std::invalid_argument("Missing value after " + std::string(a));
            return std::string_view{argv[++i]};
        };

        if (a == "-h") { opt.help = true; return; }
        else if (a == "-N") { std::size_t v; if (!parse_input(need(i), v) || v == 0) throw std::invalid_argument("-N must be a positive integer"); opt.N = v; }
        else if (a == "-M") { std::size_t v; if (!parse_input(need(i), v) || v == 0) throw std::invalid_argument("-M must be a positive integer"); opt.M = v; }
        else if (a == "-r") { std::size_t v; if (!parse_input(need(i), v)) throw std::invalid_argument("-r cannot be negative"); opt.rabbits = v; }
        else if (a == "-g") { std::size_t v; if (!parse_input(need(i), v)) throw std::invalid_argument("-g cannot be negative"); opt.grass = v; }
        else if (a == "-w") { std::size_t v; if (!parse_input(need(i), v)) throw std::invalid_argument("-w cannot be negative"); opt.water = v; }
        else if (a == "-b") { std::size_t v; if (!parse_input(need(i), v)) throw std::invalid_argument("-b cannot be negative"); opt.bushes = v; }
        else if (a == "-p") { std::size_t v; if (!parse_input(need(i), v)) throw std::invalid_argument("-p cannot be negative"); opt.pools = v; }
        else if (a == "-s") { std::size_t v; if (!parse_input(need(i), v)) throw std::invalid_argument("-s cannot be negative"); opt.poolSize = v; }
        else if (a == "-t") { std::size_t v; if (!parse_input(need(i), v) || v == 0) throw std::invalid_argument("-t must be a positive integer"); opt.totalTime = v; }
        else if (a == "-i") { std::size_t v; if (!parse_input(need(i), v) || v == 0) throw std::invalid_argument("-i must be a positive integer"); opt.outputInterval = v; }
        else if (a == "-o") { opt.outDir = validate_output_dir(need(i)); }
        else {
            throw std::invalid_argument("Invalid Argument: " + std::string(a));
        }
    }
}

// Ensures rabbits spawn on valid tile
static bool is_valid_spawn_tile(const Grid& g, std::size_t x, std::size_t y) {
    auto t = g.tileAt(x, y);
    return (t != Grid::TileType::Water); // Rabbits must not spawn on water
}

/// Contains statistics for each simulation step.
struct StatsRow {
    std::size_t step;
    std::size_t food;
    std::size_t rabbits;

    double meanAD,  sdAD;
    double meanLG,  sdLG;
    double meanThT, sdThT;
    double meanEnT, sdEnT;
    double meanLbT, sdLbT;
    double meanRest, sdRest;
};

/// Helper function to compute mean and standard deviation.
static inline std::pair<double,double>
mean_and_sd(const std::vector<double>& v) {
    const std::size_t n = v.size();
    if (n == 0) return {std::numeric_limits<double>::quiet_NaN(),
                        std::numeric_limits<double>::quiet_NaN()};
    const double mean = std::accumulate(v.begin(), v.end(), 0.0) / static_cast<double>(n);
    if (n == 1) return {mean, 0.0};
    double sumOfSquares = 0.0;
    for (double x : v) { const double d = x - mean; sumOfSquares += d * d; }
    const double sd = std::sqrt(sumOfSquares / static_cast<double>(n - 1)); // Calculate sample standard deviation
    return {mean, sd};
}

/**
 * @brief Sample statistics for the current step.
 * @param sim The simulation instance.
 * @param step The current simulation step.
 * @return A Stats row containing the sampled statistics.
 */
static StatsRow sample_stats(std::size_t step, const Simulation& sim) {
    const auto& rabbits = sim.rabbits();

    std::vector<double> vAD, vLG, vThT, vEnT, vLbT, vRest;
    vAD.reserve(rabbits.size()); vLG.reserve(rabbits.size()); vThT.reserve(rabbits.size());
    vEnT.reserve(rabbits.size()); vLbT.reserve(rabbits.size()); vRest.reserve(rabbits.size());

    std::size_t alive = 0;
    for (const auto& r : rabbits) {
        // Count number of living rabbits for population stats
        if (r.state() == Rabbit::State::Dead) continue;
        ++alive;
        vAD .push_back(static_cast<double>(r.actionDelay()));
        vLG .push_back(r.libidoGainPerStep());
        vThT.push_back(r.thirstThreshold());
        vEnT.push_back(r.energyThreshold());
        vLbT.push_back(r.libidoThreshold());
        vRest.push_back(r.restlessness());
    }

    // Compute means and standard deviations
    auto [mAD,  sAD ] = mean_and_sd(vAD);
    auto [mLG,  sLG ] = mean_and_sd(vLG);
    auto [mThT, sThT] = mean_and_sd(vThT);
    auto [mEnT, sEnT] = mean_and_sd(vEnT);
    auto [mLbT, sLbT] = mean_and_sd(vLbT);
    auto [mRe,  sRe ] = mean_and_sd(vRest);

    return StatsRow{
        step,                       // Simulation step
        sim.grid().foodAvailable(), // Number of available food tiles
        alive,                      // Number of living rabbits
        mAD,  sAD,                  // Mean and SD of action delay
        mLG,  sLG,                  // Mean and SD of libido gain
        mThT, sThT,                 // Mean and SD of thirst threshold
        mEnT, sEnT,                 // Mean and SD of energy threshold
        mLbT, sLbT,                 // Mean and SD of libido threshold
        mRe,  sRe                   // Mean and SD of restlessness
    };
}

/**
 * @brief Collects statistics for each step of the simulation and saves to a csv.
 * @param sim The simulation instance.
 * @param outDir The output directory for the CSV file.
 */
static void write_csv(const std::vector<StatsRow>& rows, const std::string& outDir) {
    namespace fs = std::filesystem;
    fs::path path = fs::path(outDir) / "section_4_stats.csv";

    std::ofstream f(path);
    if (!f) throw std::runtime_error("Failed to save to CSV: " + path.string());

    // Write header row
    f << "step,food,rabbits,"
         "mean_action_delay,sd_action_delay,"
         "mean_libido_gain,sd_libido_gain,"
         "mean_thirst_threshold,sd_thirst_threshold,"
         "mean_energy_threshold,sd_energy_threshold,"
         "mean_libido_threshold,sd_libido_threshold,"
         "mean_restlessness,sd_restlessness\n";
    
    // Use 5dp
    f << std::setprecision(5) << std::fixed;

    // Write each row to the CSV file
    for (const auto& r : rows) {
        f << r.step   << ',' << r.food << ',' << r.rabbits << ','
          << r.meanAD << ',' << r.sdAD << ','
          << r.meanLG << ',' << r.sdLG << ','
          << r.meanThT<< ',' << r.sdThT<< ','
          << r.meanEnT<< ',' << r.sdEnT<< ','
          << r.meanLbT<< ',' << r.sdLbT<< ','
          << r.meanRest<<',' << r.sdRest << '\n';
    }
}

// Plot using Matplot++.
static void save_plots(const std::vector<StatsRow>& rows, const std::string& outDir) {
    namespace fs = std::filesystem;
    using namespace matplot;

    // Prepare data for plotting
    std::vector<double> x, food, rabbits;
    std::vector<double> meanAD,  sdAD;
    std::vector<double> meanLG,  sdLG;
    std::vector<double> meanThT, sdThT;
    std::vector<double> meanEnT, sdEnT;
    std::vector<double> meanLbT, sdLbT;
    std::vector<double> meanRest, sdRest;

    // Reserve space for each vector
    x.reserve(rows.size());
    food.reserve(rows.size()); rabbits.reserve(rows.size());
    meanAD.reserve(rows.size());  sdAD.reserve(rows.size());
    meanLG.reserve(rows.size());  sdLG.reserve(rows.size());
    meanThT.reserve(rows.size()); sdThT.reserve(rows.size());
    meanEnT.reserve(rows.size()); sdEnT.reserve(rows.size());
    meanLbT.reserve(rows.size()); sdLbT.reserve(rows.size());
    meanRest.reserve(rows.size()); sdRest.reserve(rows.size());

    // Save data into vectors
    for (const auto& r : rows) {
        x.push_back(static_cast<double>(r.step));
        food.push_back(static_cast<double>(r.food));
        rabbits.push_back(static_cast<double>(r.rabbits));
        meanAD.push_back(r.meanAD);    sdAD.push_back(r.sdAD);
        meanLG.push_back(r.meanLG);    sdLG.push_back(r.sdLG);
        meanThT.push_back(r.meanThT);  sdThT.push_back(r.sdThT);
        meanEnT.push_back(r.meanEnT);  sdEnT.push_back(r.sdEnT);
        meanLbT.push_back(r.meanLbT);  sdLbT.push_back(r.sdLbT);
        meanRest.push_back(r.meanRest);sdRest.push_back(r.sdRest);
    }

    // Create a plot
    auto makePlot = [&](const std::string& filename, auto draw){
        auto p = fs::path(outDir) / filename;
        figure();        // Create plot
        draw(); grid(on);
        save(p.string());// Save plot to file
    };

    // Line graphs
    makePlot("FoodOverTime.png", [&]{
        plot(x, food);
        title("Number of Food Tiles Over Time");
        xlabel("Step"); ylabel("Number of Food Tiles");
    });
    makePlot("RabbitsOverTime.png", [&]{
        plot(x, rabbits);
        title("Rabbits Alive Over Time");
        xlabel("Step"); ylabel("Number of Rabbits Alive");
    });

    // Mean traits with error bars
    auto trait = [&](const std::string& name, const std::vector<double>& mean, const std::vector<double>& sd){
        makePlot("trait_" + name + "_mean_sd.png", [&]{
            errorbar(x, mean, sd); // Create error bars
            title(name + " (Mean Traits)");
            xlabel("Step"); ylabel(name);
        });
    };
    trait("Action Delay",      meanAD,  sdAD);
    trait("Libido Gain",       meanLG,  sdLG);
    trait("Thirst Threshold",  meanThT, sdThT);
    trait("Energy Threshold",  meanEnT, sdEnT);
    trait("Libido Threshold",  meanLbT, sdLbT);
    trait("Restlessness",      meanRest, sdRest);
}

/// Run RabbitSim
int main(int argc, char** argv) {
    Options opt;
    try {
        parse_args(argc, argv, opt);
    } catch (const std::exception& error) {
        std::cerr << "Argument error: " << error.what() << "\n\n";
        print_help(std::cerr);
        return 1;
    }

    if (opt.help) {
        print_help(std::cout);
        return 0; // Prevents simulation from running when help flag is used.
    }

    // Set up RNGs
    std::random_device rd;
    const unsigned seed = rd();
    std::mt19937 rng(seed);

    try {
        // Derive defaults for tile counts if omitted.
        const std::size_t area = opt.N * opt.M;
        std::size_t gCount = opt.grass  ? opt.grass  : area / 5;   // 1/5th of the map should be random grass
        std::size_t wCount = opt.water  ? opt.water  : area / 20;  // 1/20th of the map should be random water
        std::size_t bCount = opt.bushes ? opt.bushes : area / 15;  // 1/15th of the map should be random bushes

        // Create grid and place terrain.
        Grid grid(opt.N, opt.M);
        grid.initialiseRandomTiles(gCount, wCount, bCount, rng);

        // Add contiguous water bodies/pools
        for (std::size_t k = 0; k < opt.pools; ++k) {
            (void)grid.placeContinuousWater(opt.poolSize, rng);
        }

        // Construct simulation with colour and user's flags. 
        Simulation sim(grid, true, opt.outputInterval, seed);

        // Spawn initial rabbits with uniform distribution.
        std::uniform_real_distribution<double> U01(0.0, 1.0);      // Initial rabbit stats should be uniform 0-1
        std::normal_distribution<double> N_ad(15.0, 3.0);          // Action delay should be around 15
        std::normal_distribution<double> N_lib(0.08, 0.01);        // Libido gain should be around 0.08

        // Track which tiles are occupied to avoid double placing rabbits.
        std::vector<char> occ(opt.N * opt.M, 0);
        auto idx = [&](std::size_t x, std::size_t y){ return y * opt.N + x; };

        std::uniform_int_distribution<std::size_t> X(0, opt.N - 1);
        std::uniform_int_distribution<std::size_t> Y(0, opt.M - 1);

        // Keep track of how many rabbits have been placed successfully
        std::size_t placed = 0;

        // Maximum attempts to place rabbits to avoid infinite loop if no more rabbits can be placed.
        std::size_t maxAttempts = opt.rabbits * 50 + 1;
        while (placed < opt.rabbits && maxAttempts--) {
            std::size_t x = X(rng), y = Y(rng);
            if (!is_valid_spawn_tile(grid, x, y)) continue;
            if (occ[idx(x, y)]) continue;

            // Rabbit parameters
            int actionDelay = std::max(1, static_cast<int>(std::lround(N_ad(rng))));
            double eTh = std::clamp(U01(rng), 0.0, 1.0);
            double tTh = std::clamp(U01(rng), 0.0, 1.0);
            double lTh = std::clamp(U01(rng), 0.0, 1.0);
            double rest = std::clamp(U01(rng), 0.0, 1.0);
            double libGain = std::clamp(N_lib(rng), 0.0, 1.0);
            double energy = std::clamp(U01(rng), 0.0, 1.0);
            double thirst = std::clamp(U01(rng), 0.0, 1.0);
            double libido = std::clamp(U01(rng), 0.0, 1.0);
            std::uniform_int_distribution<int> W(0, actionDelay);
            int wait = W(rng); // Wait time should be random.

            // Create rabbit and add it to the simulation.
            Rabbit r(x, y,
                     actionDelay,
                     /*energyThreshold*/ eTh,
                     /*thirstThreshold*/ tTh,
                     /*libidoThreshold*/ lTh,
                     /*libidoGainPerStep*/ libGain,
                     /*restlessness*/ rest,
                     /*energy*/ energy,
                     /*thirst*/ thirst,
                     /*libido*/ libido,
                     /*waitTime*/ wait,
                     /*state*/ Rabbit::State::Idle);

            sim.addRabbit(r);
            occ[idx(x, y)] = 1;
            ++placed; // Keep track of how many rabbits have been placed successfully
        }

        if (placed < opt.rabbits) {
            std::cerr << "Only " << placed << " of " << opt.rabbits
                      << " rabbits could be placed due to limited free tiles.\n";
        }

        std::vector<StatsRow> rows;
        rows.reserve(opt.totalTime + 1);

        // Save the initial state
        rows.push_back(sample_stats(/*step=*/0, sim));

        // Collect stats every timestep
        sim.setStepCallback([&](std::size_t t, const Simulation& s) {
            rows.push_back(sample_stats(t, s));
        });

        // Run the simulation and print to console at the chosen interval
        sim.run(opt.totalTime, std::cout);

        // Save CSV
        write_csv(rows, opt.outDir);

        // Save plots
        save_plots(rows, opt.outDir);

        // If run successfully, return ok.
        return 0;

      // A blanket catch to catch any other random errors and display them.
    } catch (const std::exception& error) {
        std::cerr << "Fatal error: " << error.what() << "\n";
        return 2;
    }
}