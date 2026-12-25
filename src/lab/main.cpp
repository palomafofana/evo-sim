// evolab: runs the ecosystem headless (no window) as fast as the CPU allows,
// and writes population statistics to CSV files.
//
// This is your experiment tool. Typical use:
//   ./evolab --seconds 1200 --seeds 10 --out runs/predation.csv
//   ./evolab --seconds 1200 --seeds 10 --no-predation --out runs/no_predation.csv
//   python3 scripts/plot_results.py runs/*.csv
//
// With --seeds N, it runs N independent seeds IN PARALLEL (one per CPU core)
// and writes one CSV per seed: runs/predation_seed1.csv, ..._seed2.csv, ...
// The plot script groups them by name and draws the average with a spread band.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include "sim/Stats.hpp"
#include "sim/World.hpp"

namespace {

struct LabOptions {
    float seconds = 600.0f;
    int seedCount = 1;  // how many seeds to run, starting at config.seed
    std::string outputPath = "results.csv";
    bool quiet = false;
};

// Everything one finished run produced.
struct RunResult {
    std::uint32_t seed = 0;
    StatsHistory history;
    StatsSample finalSample;
    bool extinct = false;
};

void printUsage() {
    std::cout <<
        "Usage: evolab [options]\n"
        "  --seconds N        simulated seconds to run (default 600)\n"
        "  --seed N           random seed, or the first seed with --seeds (default 42)\n"
        "  --seeds N          run N seeds in parallel; writes OUT_seedK.csv for each (default 1)\n"
        "  --out FILE         CSV output path (default results.csv)\n"
        "  --food-rate N      food spawned per second (default 40)\n"
        "  --food-energy N    energy per food item (default 25)\n"
        "  --creatures N      starting population (default 150)\n"
        "  --world WxH        world size in px, e.g. 3200x1800 (default 1600x900)\n"
        "  --no-predation     disable creatures eating each other\n"
        "  --no-diet          disable the diet gene (everyone eats plants and meat equally well)\n"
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
        else if (arg == "--seeds") options.seedCount = std::max(1, std::stoi(nextValue()));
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
        else if (arg == "--no-diet") config.dietEnabled = false;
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
              << "  diet=" << s.diet.mean
              << "  grazers=" << s.grazers
              << "  hunters=" << s.hunters
              << "  gen(max)=" << s.maxGeneration << "\n";
}

// Run one seed to completion (or extinction). Touches no shared state, so
// several of these can safely run at the same time on different threads.
RunResult runOne(const Config& config, float seconds, bool printProgress) {
    World world(config);
    RunResult result;
    result.seed = config.seed;

    const long long totalSteps = static_cast<long long>(seconds / config.dt);
    const long long stepsPerReport = static_cast<long long>(60.0f / config.dt);  // every 60 sim-seconds

    for (long long step = 0; step < totalSteps; ++step) {
        world.step();
        result.history.update(world);

        if (printProgress && step % stepsPerReport == 0) {
            printSample(result.history.samples().back());
        }
        if (world.creatures().empty()) {
            result.extinct = true;
            break;
        }
    }

    result.finalSample = takeSample(world);
    return result;
}

bool writeCsv(const std::string& path, const StatsHistory& history) {
    std::filesystem::path parent = std::filesystem::path(path).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent);

    std::ofstream csv(path);
    if (!csv) {
        std::cerr << "Could not open " << path << " for writing\n";
        return false;
    }
    StatsHistory::writeCsvHeader(csv);
    for (const StatsSample& sample : history.samples()) {
        StatsHistory::writeCsvRow(csv, sample);
    }
    return true;
}

// "runs/predation.csv" + seed 3  ->  "runs/predation_seed3.csv"
std::string pathForSeed(const std::string& basePath, std::uint32_t seed) {
    std::filesystem::path path(basePath);
    std::string extension = path.has_extension() ? path.extension().string() : ".csv";
    path.replace_extension();
    return path.string() + "_seed" + std::to_string(seed) + extension;
}

// Mean and standard deviation of one final value across the given runs.
template <typename GetValue>
TraitSummary acrossSeeds(const std::vector<RunResult>& results, GetValue getValue) {
    TraitSummary summary;
    if (results.empty()) return summary;
    double sum = 0.0;
    for (const RunResult& r : results) sum += getValue(r.finalSample);
    double mean = sum / static_cast<double>(results.size());
    double squared = 0.0;
    for (const RunResult& r : results) {
        double d = getValue(r.finalSample) - mean;
        squared += d * d;
    }
    summary.mean = static_cast<float>(mean);
    summary.stddev = static_cast<float>(std::sqrt(squared / static_cast<double>(results.size())));
    return summary;
}

// ---------------------------------------------------------------------------
// One seed: print progress as it goes, like before.
// ---------------------------------------------------------------------------
int runSingle(const Config& config, const LabOptions& options) {
    auto startTime = std::chrono::steady_clock::now();
    RunResult result = runOne(config, options.seconds, !options.quiet);
    double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();

    if (result.extinct) std::cout << "Population went extinct at t=" << result.finalSample.time << "s\n";
    if (!writeCsv(options.outputPath, result.history)) return 1;

    std::cout << "\nFinal: ";
    printSample(result.finalSample);
    double simulated = result.finalSample.time;
    std::cout << "Simulated " << simulated << "s in " << elapsed << "s of real time ("
              << (elapsed > 0 ? simulated / elapsed : 0.0) << "x real time)\n"
              << "Wrote " << result.history.samples().size() << " samples to " << options.outputPath << "\n";
    return 0;
}

// ---------------------------------------------------------------------------
// Many seeds: run them in parallel, then summarise across seeds.
//
// Each worker thread repeatedly grabs the next seed index from an atomic
// counter until none are left (a tiny work queue). Every run has its own World
// and its own random generator, and writes only to its own slot in `results`,
// so no locks are needed.
// ---------------------------------------------------------------------------
int runMany(const Config& baseConfig, const LabOptions& options) {
    const int seedCount = options.seedCount;
    std::vector<RunResult> results(static_cast<size_t>(seedCount));

    unsigned hardwareThreads = std::max(1u, std::thread::hardware_concurrency());
    int threadCount = std::min(seedCount, static_cast<int>(hardwareThreads));
    std::cout << "Running " << seedCount << " seeds (" << baseConfig.seed << " to "
              << baseConfig.seed + static_cast<std::uint32_t>(seedCount - 1) << ") on " << threadCount
              << " threads...\n";

    auto startTime = std::chrono::steady_clock::now();
    std::atomic<int> nextIndex{0};

    auto worker = [&]() {
        for (int i = nextIndex++; i < seedCount; i = nextIndex++) {
            Config config = baseConfig;
            config.seed = baseConfig.seed + static_cast<std::uint32_t>(i);
            results[static_cast<size_t>(i)] = runOne(config, options.seconds, false);
        }
    };

    std::vector<std::thread> threads;
    for (int t = 0; t < threadCount; ++t) threads.emplace_back(worker);
    for (std::thread& thread : threads) thread.join();

    double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();

    for (const RunResult& result : results) {
        std::string path = pathForSeed(options.outputPath, result.seed);
        if (!writeCsv(path, result.history)) return 1;
        if (!options.quiet) {
            std::cout << "seed " << result.seed << (result.extinct ? " (EXTINCT)" : "") << ": ";
            printSample(result.finalSample);
        }
    }

    // An extinct population has no traits: its sample holds zeros, which would
    // drag the trait averages down. So traits are averaged over survivors only.
    // Population still counts every run, because there 0 is the real answer.
    std::vector<RunResult> survivors;
    std::copy_if(results.begin(), results.end(), std::back_inserter(survivors),
                 [](const RunResult& r) { return !r.extinct; });
    const int survivorCount = static_cast<int>(survivors.size());
    const int extinctCount = seedCount - survivorCount;

    auto print = [](const char* name, TraitSummary s) {
        std::cout << "  " << name << " " << s.mean << " +/- " << s.stddev << "\n";
    };
    std::cout << "\nAcross " << seedCount << " seeds at the end (mean +/- standard deviation):\n";
    print("population", acrossSeeds(results, [](const StatsSample& s) { return static_cast<double>(s.population); }));
    if (survivorCount > 0) {
        if (extinctCount > 0) std::cout << "  (traits below: surviving seeds only, " << survivorCount << " of " << seedCount << ")\n";
        print("speed     ", acrossSeeds(survivors, [](const StatsSample& s) { return static_cast<double>(s.speed.mean); }));
        print("size      ", acrossSeeds(survivors, [](const StatsSample& s) { return static_cast<double>(s.size.mean); }));
        print("sense     ", acrossSeeds(survivors, [](const StatsSample& s) { return static_cast<double>(s.sense.mean); }));
        if (baseConfig.dietEnabled) {
            print("diet      ", acrossSeeds(survivors, [](const StatsSample& s) { return static_cast<double>(s.diet.mean); }));
            print("grazers   ", acrossSeeds(survivors, [](const StatsSample& s) { return static_cast<double>(s.grazers); }));
            print("hunters   ", acrossSeeds(survivors, [](const StatsSample& s) { return static_cast<double>(s.hunters); }));
        }
    }

    if (extinctCount > 0) std::cout << "  " << extinctCount << " of " << seedCount << " runs went extinct\n";

    std::cout << "Finished in " << elapsed << "s of real time. Wrote " << seedCount << " CSV files like "
              << pathForSeed(options.outputPath, baseConfig.seed) << "\n";
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    Config config;
    LabOptions options;
    if (!parseArguments(argc, argv, config, options)) {
        printUsage();
        return 1;
    }
    return options.seedCount == 1 ? runSingle(config, options) : runMany(config, options);
}
