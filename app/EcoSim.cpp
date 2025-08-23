#include "Grid.hpp"
#include "Simulation.hpp"
#include "Rabbit.hpp"
#include "Fox.hpp"
#include "Hawk.hpp"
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
#include <chrono>

namespace fs = std::filesystem;

struct Options {
    // Fall back to default behaviour if no argument specified.
    std::size_t N = 60;              // Width
    std::size_t M = 30;              // Height
    std::size_t rabbits = 120;       // Initial rabbit population
    std::size_t foxes = 30;          // Initial fox population
    std::size_t hawks = 20;         // Initial hawk population
    std::size_t grass = 0;           // Initial grass tiles
    std::size_t water = 0;           // Initial water tiles
    std::size_t bushes = 0;          // Initial bush tiles
    std::size_t pools = 2;           // Number of continuous water bodies
    std::size_t poolSize = 120;      // Max size of continuous water bodies
    std::size_t totalTime = 1500;    // Number of timesteps to run
    std::size_t outputInterval = 100;// Interval between outputs
    std::string outDir = "../../outputs/section_6";
    bool help = false;
};

static void print_help(std::ostream& os) {
    os <<
R"(
Usage:
  EcoSim [options]
  Default values will be used for unspecified flags.

Options:
  -h                    Show help message.
  -N <width>            Grid width.
  -M <height>           Grid height.
  -r <count>            Initial rabbit population.
  -f <count>            Initial fox population.
  -k <count>            Initial hawk population.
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
        else if (a == "-f") { std::size_t v; if (!parse_input(need(i), v)) throw std::invalid_argument("-f cannot be negative"); opt.foxes = v; }
        else if (a == "-k") { std::size_t v; if (!parse_input(need(i), v)) throw std::invalid_argument("-k cannot be negative"); opt.hawks = v; }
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
static bool is_valid_spawn_rabbit(const Grid& g, std::size_t x, std::size_t y) {
    auto t = g.tileAt(x, y);
    return (t != Grid::TileType::Water); // Rabbits must not spawn on water
}

static bool valid_spawn_fox(const Grid& g, std::size_t x, std::size_t y) {
    auto t = g.tileAt(x, y);
    // Foxes must not spawn in bushes or water.
    return (t == Grid::TileType::Ground || t == Grid::TileType::Grass);
}
static bool valid_spawn_hawk_anywhere(const Grid& g, std::size_t x, std::size_t y) {
    (void)g; (void)x; (void)y;
    // Hawks can spawn/fly anywhere (unoccupied).
    return true;
}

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

/// Population statistics for each simulation step.
struct PopulationRow {
    std::size_t step{};
    std::size_t food{};
    std::size_t rabbits{};
    std::size_t foxes{};
    std::size_t hawks{};
};

/// Traits statistics for each simulation step.
struct TraitsRow {
    std::size_t step{};
    double ad_m{}, ad_s{};
    double lg_m{}, lg_s{};
    double et_m{}, et_s{};
    double tt_m{}, tt_s{};
    double lt_m{}, lt_s{};
    double re_m{}, re_s{};
};

/// Sample traits statistics for animals.
template<class Animals, class Alive, class GetAD, class GetLG, class GetET, class GetTT, class GetLT, class GetRE>
static TraitsRow sample_traits(std::size_t step, const Animals& A,
                               Alive aliveP, GetAD getAD, GetLG getLG,
                               GetET getET, GetTT getTT, GetLT getLT, GetRE getRE)
{
    std::vector<double> vAD,vLG,vET,vTT,vLT,vRE;
    vAD.reserve(A.size()); vLG.reserve(A.size()); vET.reserve(A.size());
    vTT.reserve(A.size()); vLT.reserve(A.size()); vRE.reserve(A.size());
    for (const auto& a : A) {
        if (!aliveP(a)) continue;
        vAD.push_back(static_cast<double>(getAD(a)));
        vLG.push_back(getLG(a));
        vET.push_back(getET(a));
        vTT.push_back(getTT(a));
        vLT.push_back(getLT(a));
        vRE.push_back(getRE(a));
    }
    auto [ad_m,ad_s] = mean_and_sd(vAD);
    auto [lg_m,lg_s] = mean_and_sd(vLG);
    auto [et_m,et_s] = mean_and_sd(vET);
    auto [tt_m,tt_s] = mean_and_sd(vTT);
    auto [lt_m,lt_s] = mean_and_sd(vLT);
    auto [re_m,re_s] = mean_and_sd(vRE);
    return TraitsRow{step, ad_m,ad_s, lg_m,lg_s, et_m,et_s, tt_m,tt_s, lt_m,lt_s, re_m,re_s};
}

// Plot helpers
static void plot_series(const std::vector<double>& x,
                        const std::vector<double>& y,
                        const std::string& titleTxt,
                        const std::string& xlab,
                        const std::string& ylab,
                        const std::string& filename,
                        const std::string& outDir)
{
    auto path = (fs::path(outDir) / filename).string();
    matplot::figure(); matplot::plot(x,y); matplot::title(titleTxt); matplot::xlabel(xlab); matplot::ylabel(ylab); matplot::grid(matplot::on);
    matplot::save(path);
}
static void plot_multi3(const std::vector<double>& x,
                        const std::vector<double>& y1, const std::string& l1,
                        const std::vector<double>& y2, const std::string& l2,
                        const std::vector<double>& y3, const std::string& l3,
                        const std::string& titleTxt,
                        const std::string& xlab,
                        const std::string& ylab,
                        const std::string& filename,
                        const std::string& outDir)
{
    auto path = (fs::path(outDir) / filename).string();
    matplot::figure();
    matplot::hold(matplot::on);
    matplot::plot(x,y1); matplot::plot(x,y2); matplot::plot(x,y3);
    matplot::legend({l1,l2,l3});
    matplot::title(titleTxt);
    matplot::xlabel(xlab);
    matplot::ylabel(ylab);
    matplot::grid(matplot::on);
    matplot::hold(matplot::off);
    matplot::save(path);
}
static void plot_trait_with_errorbars(const std::vector<double>& x,
                                      const std::vector<double>& mean,
                                      const std::vector<double>& sd,
                                      const std::string& species,
                                      const std::string& trait_name,
                                      const std::string& outDir)
{
    auto filename = "trait_" + species + "_" + trait_name + "_mean_sd.png";
    auto path = (fs::path(outDir) / filename).string();
    matplot::figure(); matplot::errorbar(x, mean, sd);
    matplot::title(species + " — " + trait_name + " (mean ± sd)");
    matplot::xlabel("step"); matplot::ylabel(trait_name); matplot::grid(matplot::on);
    matplot::save(path);
}

/// Writes all statistics to a CSV file.
static void write_csv(const std::vector<PopulationRow>& pops,
                          const std::vector<TraitsRow>& rabT,
                          const std::vector<TraitsRow>& foxT,
                          const std::vector<TraitsRow>& hawkT,
                          const std::string& outDir,
                          const std::string& filename = "ecosim_all.csv")
{
    fs::create_directories(outDir);
    fs::path path = fs::path(outDir) / filename;

    if (!(pops.size() == rabT.size() && rabT.size() == foxT.size() && foxT.size() == hawkT.size())) {
        throw std::runtime_error("Internal error: sampler vectors have different lengths");
    }

    std::ofstream f(path);
    if (!f) throw std::runtime_error("Failed to open " + path.string() + " for writing");

    // Header for populations and traits
    f <<
    "step,food,rabbits,foxes,hawks,"
    "rabbit_actionDelay_mean,rabbit_actionDelay_sd,"
    "rabbit_libidoGain_mean,rabbit_libidoGain_sd,"
    "rabbit_energyThres_mean,rabbit_energyThres_sd,"
    "rabbit_thirstThres_mean,rabbit_thirstThres_sd,"
    "rabbit_libidoThres_mean,rabbit_libidoThres_sd,"
    "rabbit_restlessness_mean,rabbit_restlessness_sd,"
    "fox_actionDelay_mean,fox_actionDelay_sd,"
    "fox_libidoGain_mean,fox_libidoGain_sd,"
    "fox_energyThres_mean,fox_energyThres_sd,"
    "fox_thirstThres_mean,fox_thirstThres_sd,"
    "fox_libidoThres_mean,fox_libidoThres_sd,"
    "fox_restlessness_mean,fox_restlessness_sd,"
    "hawk_actionDelay_mean,hawk_actionDelay_sd,"
    "hawk_libidoGain_mean,hawk_libidoGain_sd,"
    "hawk_energyThres_mean,hawk_energyThres_sd,"
    "hawk_thirstThres_mean,hawk_thirstThres_sd,"
    "hawk_libidoThres_mean,hawk_libidoThres_sd,"
    "hawk_restlessness_mean,hawk_restlessness_sd\n";

    f << std::setprecision(5) << std::fixed;

    for (std::size_t i = 0; i < pops.size(); ++i) {
        const auto& P = pops[i];
        const auto& R = rabT[i];
        const auto& F = foxT[i];
        const auto& H = hawkT[i];

        f << P.step << ',' << P.food << ',' << P.rabbits << ',' << P.foxes << ',' << P.hawks << ','
          // rabbit
          << R.ad_m << ',' << R.ad_s << ','
          << R.lg_m << ',' << R.lg_s << ','
          << R.et_m << ',' << R.et_s << ','
          << R.tt_m << ',' << R.tt_s << ','
          << R.lt_m << ',' << R.lt_s << ','
          << R.re_m << ',' << R.re_s << ','
          // fox
          << F.ad_m << ',' << F.ad_s << ','
          << F.lg_m << ',' << F.lg_s << ','
          << F.et_m << ',' << F.et_s << ','
          << F.tt_m << ',' << F.tt_s << ','
          << F.lt_m << ',' << F.lt_s << ','
          << F.re_m << ',' << F.re_s << ','
          // hawk
          << H.ad_m << ',' << H.ad_s << ','
          << H.lg_m << ',' << H.lg_s << ','
          << H.et_m << ',' << H.et_s << ','
          << H.tt_m << ',' << H.tt_s << ','
          << H.lt_m << ',' << H.lt_s << ','
          << H.re_m << ',' << H.re_s << '\n';
    }
}

/// Run EcoSim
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

        // Spawn initial animals with uniform distribution.
        std::uniform_real_distribution<double> U01(0.0, 1.0);      // Initial animal stats should be uniform 0-1
        std::normal_distribution<double> N_ad(15.0, 3.0);          // Action delay should be around 15
        std::normal_distribution<double> N_lib(0.08, 0.01);        // Libido gain should be around 0.08

        // Occupancy map to avoid double placing.
        std::vector<char> occ(opt.N * opt.M, 0);
        auto lin = [&](std::size_t x, std::size_t y){ return y * opt.N + x; };
        auto free_cell = [&](std::size_t x, std::size_t y){ return !occ[lin(x,y)]; };
        auto mark = [&](std::size_t x, std::size_t y){ occ[lin(x,y)] = 1; };

        std::uniform_int_distribution<std::size_t> X(0, opt.N - 1);
        std::uniform_int_distribution<std::size_t> Y(0, opt.M - 1);

        auto make_params = [&](int& actionDelay, double& eTh, double& tTh, double& lTh,
                               double& rest, double& libGain, double& energy,
                               double& thirst, double& libido, int& wait)
        {
            actionDelay = std::max(1, static_cast<int>(std::lround(N_ad(rng))));
            eTh   = std::clamp(U01(rng), 0.0, 1.0);
            tTh   = std::clamp(U01(rng), 0.0, 1.0);
            lTh   = std::clamp(U01(rng), 0.0, 1.0);
            rest  = std::clamp(U01(rng), 0.0, 1.0);
            libGain = std::clamp(N_lib(rng), 0.0, 1.0);
            energy = std::clamp(U01(rng), 0.0, 1.0);
            thirst = std::clamp(U01(rng), 0.0, 1.0);
            libido = std::clamp(U01(rng), 0.0, 1.0);
            std::uniform_int_distribution<int> W(0, actionDelay);
            wait = W(rng);
        };

        // Spawn Rabbits
        {
            std::size_t placed = 0;
            std::size_t maxAttempts = opt.rabbits * 50 + 1;
            while (placed < opt.rabbits && maxAttempts--) {
                std::size_t x = X(rng), y = Y(rng);
                if (!is_valid_spawn_rabbit(grid, x, y) || !free_cell(x,y)) continue;

                int ad; double eTh,tTh,lTh,rest,lg,E,Th,Lb; int wait;
                make_params(ad,eTh,tTh,lTh,rest,lg,E,Th,Lb,wait);
                sim.addRabbit(Rabbit(x, y, ad, eTh, tTh, lTh, lg, rest, E, Th, Lb, wait, Rabbit::State::Idle));
                mark(x,y); ++placed;
            }
            if (placed < opt.rabbits) {
                std::cerr << "Only " << placed << " of " << opt.rabbits
                          << " rabbits could be placed due to limited free tiles.\n";
            }
        }

        // Spawn Foxes
        {
            std::size_t placed = 0;
            std::size_t maxAttempts = opt.foxes * 50 + 1;
            while (placed < opt.foxes && maxAttempts--) {
                std::size_t x = X(rng), y = Y(rng);
                if (!valid_spawn_fox(grid, x, y) || !free_cell(x,y)) continue;

                int ad; double eTh,tTh,lTh,rest,lg,E,Th,Lb; int wait;
                make_params(ad,eTh,tTh,lTh,rest,lg,E,Th,Lb,wait);
                sim.addFox(Fox(x, y, ad, eTh, tTh, lTh, lg, rest, E, Th, Lb, wait, Fox::State::Idle));
                mark(x,y); ++placed;
            }
        }

        // Spawn Hawks
        {
            std::size_t placed = 0;
            std::size_t maxAttempts = opt.hawks * 50 + 1;
            while (placed < opt.hawks && maxAttempts--) {
                std::size_t x = X(rng), y = Y(rng);
                if (!valid_spawn_hawk_anywhere(grid, x, y) || !free_cell(x,y)) continue;

                int ad; double eTh,tTh,lTh,rest,lg,E,Th,Lb; int wait;
                make_params(ad,eTh,tTh,lTh,rest,lg,E,Th,Lb,wait);
                sim.addHawk(Hawk(x, y, ad, eTh, tTh, lTh, lg, rest, E, Th, Lb, wait, Hawk::State::Idle));
                mark(x,y); ++placed;
            }
        }

        // Sample populations and traits each step.
        std::vector<PopulationRow> pops; pops.reserve(opt.totalTime + 1);
        std::vector<TraitsRow> rabT, foxT, hawkT;
        rabT.reserve(opt.totalTime + 1);
        foxT.reserve(opt.totalTime + 1);
        hawkT.reserve(opt.totalTime + 1);

        auto aliveRabbit = [](const Rabbit& a){ return a.state() != Rabbit::State::Dead; };
        auto aliveFox    = [](const Fox& a){ return a.state()    != Fox::State::Dead;   };
        auto aliveHawk   = [](const Hawk& a){ return a.state()   != Hawk::State::Dead;  };

        auto count_alive = [](const auto& cont, auto aliveP){
            std::size_t n=0; for (auto& a: cont) if (aliveP(a)) ++n; return n;
        };

        auto sample_all = [&](std::size_t step, const Simulation& S){
            // Show populations
            pops.push_back(PopulationRow{
                step,
                S.grid().foodAvailable(),
                count_alive(S.rabbits(), aliveRabbit),
                count_alive(S.foxes(),    aliveFox),
                count_alive(S.hawks(),    aliveHawk)
            });

            // Traits for each species
            rabT.push_back(sample_traits(step, S.rabbits(), aliveRabbit,
                [](const Rabbit& a){ return a.actionDelay(); },
                [](const Rabbit& a){ return a.libidoGainPerStep(); },
                [](const Rabbit& a){ return a.energyThreshold(); },
                [](const Rabbit& a){ return a.thirstThreshold(); },
                [](const Rabbit& a){ return a.libidoThreshold(); },
                [](const Rabbit& a){ return a.restlessness(); }
            ));
            foxT.push_back(sample_traits(step, S.foxes(), aliveFox,
                [](const Fox& a){ return a.actionDelay(); },
                [](const Fox& a){ return a.libidoGainPerStep(); },
                [](const Fox& a){ return a.energyThreshold(); },
                [](const Fox& a){ return a.thirstThreshold(); },
                [](const Fox& a){ return a.libidoThreshold(); },
                [](const Fox& a){ return a.restlessness(); }
            ));
            hawkT.push_back(sample_traits(step, S.hawks(), aliveHawk,
                [](const Hawk& a){ return a.actionDelay(); },
                [](const Hawk& a){ return a.libidoGainPerStep(); },
                [](const Hawk& a){ return a.energyThreshold(); },
                [](const Hawk& a){ return a.thirstThreshold(); },
                [](const Hawk& a){ return a.libidoThreshold(); },
                [](const Hawk& a){ return a.restlessness(); }
            ));
        };

        // Sample populations and traits each step.
        sample_all(0, sim);
        sim.setStepCallback([&](std::size_t t, const Simulation& S){ sample_all(t, S); });

        // Run the simulation
        sim.run(opt.totalTime, std::cout);

        // Write CSV
        fs::create_directories(opt.outDir);
        write_csv(pops, rabT, foxT, hawkT, opt.outDir, "ecosim.csv");

        // Generate plots
        std::vector<double> Xs; Xs.reserve(pops.size());
        std::vector<double> Food, R, F, H; Food.reserve(pops.size()); R.reserve(pops.size()); F.reserve(pops.size()); H.reserve(pops.size());
        for (auto& r : pops) { Xs.push_back(double(r.step)); Food.push_back(double(r.food)); R.push_back(double(r.rabbits)); F.push_back(double(r.foxes)); H.push_back(double(r.hawks)); }

        plot_multi3(Xs, R,"Rabbits", F,"Foxes", H,"Hawks", "Populations over time", "step", "count", "populations.png", opt.outDir);
        plot_series(Xs, Food, "Grass available (active grass tiles)", "step", "tiles", "grass_available.png", opt.outDir);

        auto extract = [](const std::vector<TraitsRow>& T, auto member){
            std::vector<double> y; y.reserve(T.size());
            for (const auto& e : T) y.push_back(e.*member);
            return y;
        };

        // Plot of mean action delay for each species
        {
            auto rAD = extract(rabT,  &TraitsRow::ad_m);
            auto fAD = extract(foxT,  &TraitsRow::ad_m);
            auto hAD = extract(hawkT, &TraitsRow::ad_m);
            plot_multi3(Xs, rAD,"Rabbit AD", fAD,"Fox AD", hAD,"Hawk AD",
                        "Mean Action delay", "step", "mean AD", "trait_actionDelay_mean.png", opt.outDir);
        }

        // Errorbar plots for each species.
        plot_trait_with_errorbars(Xs, extract(rabT,&TraitsRow::ad_m), extract(rabT,&TraitsRow::ad_s), "rabbit", "action_delay", opt.outDir);
        plot_trait_with_errorbars(Xs, extract(rabT,&TraitsRow::lg_m), extract(rabT,&TraitsRow::lg_s), "rabbit", "libido_gain", opt.outDir);
        plot_trait_with_errorbars(Xs, extract(rabT,&TraitsRow::et_m), extract(rabT,&TraitsRow::et_s), "rabbit", "energy_threshold", opt.outDir);
        plot_trait_with_errorbars(Xs, extract(rabT,&TraitsRow::tt_m), extract(rabT,&TraitsRow::tt_s), "rabbit", "thirst_threshold", opt.outDir);
        plot_trait_with_errorbars(Xs, extract(rabT,&TraitsRow::lt_m), extract(rabT,&TraitsRow::lt_s), "rabbit", "libido_threshold", opt.outDir);
        plot_trait_with_errorbars(Xs, extract(rabT,&TraitsRow::re_m), extract(rabT,&TraitsRow::re_s), "rabbit", "restlessness", opt.outDir);

        plot_trait_with_errorbars(Xs, extract(foxT,&TraitsRow::ad_m), extract(foxT,&TraitsRow::ad_s), "fox", "action_delay", opt.outDir);
        plot_trait_with_errorbars(Xs, extract(foxT,&TraitsRow::lg_m), extract(foxT,&TraitsRow::lg_s), "fox", "libido_gain", opt.outDir);
        plot_trait_with_errorbars(Xs, extract(foxT,&TraitsRow::et_m), extract(foxT,&TraitsRow::et_s), "fox", "energy_threshold", opt.outDir);
        plot_trait_with_errorbars(Xs, extract(foxT,&TraitsRow::tt_m), extract(foxT,&TraitsRow::tt_s), "fox", "thirst_threshold", opt.outDir);
        plot_trait_with_errorbars(Xs, extract(foxT,&TraitsRow::lt_m), extract(foxT,&TraitsRow::lt_s), "fox", "libido_threshold", opt.outDir);
        plot_trait_with_errorbars(Xs, extract(foxT,&TraitsRow::re_m), extract(foxT,&TraitsRow::re_s), "fox", "restlessness", opt.outDir);

        plot_trait_with_errorbars(Xs, extract(hawkT,&TraitsRow::ad_m), extract(hawkT,&TraitsRow::ad_s), "hawk", "action_delay", opt.outDir);
        plot_trait_with_errorbars(Xs, extract(hawkT,&TraitsRow::lg_m), extract(hawkT,&TraitsRow::lg_s), "hawk", "libido_gain", opt.outDir);
        plot_trait_with_errorbars(Xs, extract(hawkT,&TraitsRow::et_m), extract(hawkT,&TraitsRow::et_s), "hawk", "energy_threshold", opt.outDir);
        plot_trait_with_errorbars(Xs, extract(hawkT,&TraitsRow::tt_m), extract(hawkT,&TraitsRow::tt_s), "hawk", "thirst_threshold", opt.outDir);
        plot_trait_with_errorbars(Xs, extract(hawkT,&TraitsRow::lt_m), extract(hawkT,&TraitsRow::lt_s), "hawk", "libido_threshold", opt.outDir);
        plot_trait_with_errorbars(Xs, extract(hawkT,&TraitsRow::re_m), extract(hawkT,&TraitsRow::re_s), "hawk", "restlessness", opt.outDir);

        std::cout << "Saved CSVs and plots to: " << opt.outDir << "\n";
        return 0;

    } catch (const std::exception& error) {
        std::cerr << "Fatal error: " << error.what() << "\n";
        return 2;
    }
}