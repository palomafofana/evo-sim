// evolab: runs the ecosystem headless (no window) as fast as the CPU allows,
// and writes population statistics to a CSV file.
//
// This is your experiment tool. Typical use:
//   ./evolab --seconds 1200 --seed 1 --food-rate 20 --out scarce.csv
//   ./evolab --seconds 1200 --seed 1 --food-rate 80 --out abundant.csv
// then plot both CSVs with scripts/plot_results.py and compare.

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>

#include "sim/Stats.hpp"
#include "sim/World.hpp"

namespace {

struct LabOptions {
    float seconds = 600.0f;
    std::string outputPath = "results.csv";
    bool quiet = false;
};

void printUsage() {
    std::cout <<
        "Usage: evolab [options]\n"
        "  --seconds N        simulated seconds to run (default 600)\n"
        "  --seed N           random seed (default 42)\n"
        "  --out FILE         CSV output path (default results.csv)\n"
        "  --food-rate N      food spawned per second (default 40)\n"
        "  --food-energy N    energy per food item (default 25)\n"
        "  --creatures N      starting population (default 150)\n"
        "  --world WxH        world size in px, e.g. 3200x1800 (default 1600x900)\n"
        "  --no-predation     disable creatures eating each other\n"
        "  --seasons          make the food rate oscillate over time\n"
        "  --quiet            only print the final summary\n";
}

// Small, explicit argument parser. Returns false if the arguments are invalid.
bool parseArguments(int argc, char** argv, Config& config, LabOptions& options) {
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        auto nextValue = [&]() -> const char* {
            if (i + 1 >= argc) {
                std::cerr << "Missing value after " << arg << "\n";
                std::exit(1);
            }
            return argv[++i];
        };

        if (arg == "--seconds") options.seconds = std::stof(nextValue());
        else if (arg == "--seed") config.seed = static_cast<std::uint32_t>(std::stoul(nextValue()));
        else if (arg == "--out") options.outputPath = nextValue();
        else if (arg == "--food-rate") config.foodSpawnPerSecond = std::stof(nextValue());
        else if (arg == "--food-energy") config.foodEnergy = std::stof(nextValue());
        else if (arg == "--creatures") config.initialCreatures = std::stoi(nextValue());
        else if (arg == "--world") {
            std::string value = nextValue();
            size_t x = value.find('x');
            if (x == std::string::npos) {
                std::cerr << "--world expects WxH, e.g. 3200x1800\n";
                return false;
            }
            config.worldWidth = std::stof(value.substr(0, x));
            config.worldHeight = std::stof(value.substr(x + 1));
        }
        else if (arg == "--no-predation") config.predationEnabled = false;
        else if (arg == "--seasons") config.seasonsEnabled = true;
        else if (arg == "--quiet") options.quiet = true;
        else if (arg == "--help" || arg == "-h") { printUsage(); std::exit(0); }
        else {
            std::cerr << "Unknown argument: " << arg << "\n";
            return false;
        }
    }
    return true;
}

void printSample(const StatsSample& s) {
    std::cout << "t=" << static_cast<int>(s.time) << "s"
              << "  pop=" << s.population
              << "  food=" << s.foodCount
              << "  speed=" << s.speed.mean
              << "  size=" << s.size.mean
              << "  sense=" << s.sense.mean
              << "  gen(max)=" << s.maxGeneration << "\n";
}

}  // namespace

int main(int argc, char** argv) {
    Config config;
    LabOptions options;
    if (!parseArguments(argc, argv, config, options)) {
        printUsage();
        return 1;
    }

    World world(config);
    StatsHistory history;

    const long long totalSteps = static_cast<long long>(options.seconds / config.dt);
    const long long stepsPerReport = static_cast<long long>(60.0f / config.dt);  // every 60 sim-seconds

    auto startTime = std::chrono::steady_clock::now();

    long long step = 0;
    for (; step < totalSteps; ++step) {
        world.step();
        history.update(world);

        if (!options.quiet && step % stepsPerReport == 0) {
            printSample(history.samples().back());
        }
        if (world.creatures().empty()) {
            std::cout << "Population went extinct at t=" << world.time() << "s\n";
            break;
        }
    }

    auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();

    std::ofstream csv(options.outputPath);
    if (!csv) {
        std::cerr << "Could not open " << options.outputPath << " for writing\n";
        return 1;
    }
    StatsHistory::writeCsvHeader(csv);
    for (const StatsSample& sample : history.samples()) {
        StatsHistory::writeCsvRow(csv, sample);
    }

    std::cout << "\nFinal: ";
    printSample(takeSample(world));
    double simulatedSeconds = static_cast<double>(step) * config.dt;
    std::cout << "Simulated " << simulatedSeconds << "s in " << elapsed << "s of real time ("
              << (elapsed > 0 ? simulatedSeconds / elapsed : 0.0) << "x real time)\n"
              << "Wrote " << history.samples().size() << " samples to " << options.outputPath << "\n";
    return 0;
}
