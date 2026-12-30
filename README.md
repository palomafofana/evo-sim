# evo-sim

An evolution simulator in C++20, written from scratch. Physics, evolution and statistics are all hand-written; only the window and drawing use [raylib](https://www.raylib.com/).

**Stage 2 (this stage): a 2D ecosystem.** Creatures wander, eat food, eat each other and reproduce. Each one carries four genes that affect survival: `speed`, `size`, `sense` (vision radius) and `diet` (plants to meat). Each is a trade-off: the first three cost energy, and a gut that is good at one food is bad at the other. A fifth gene, colour, has no effect on survival. Nobody writes a fitness function. Creatures that gain energy faster than they spend it have more children, and their genes spread.

## Setup (macOS)

You need three things, installed once:

```bash
xcode-select --install        # Apple's C++ compiler (clang) and git
brew install cmake            # build system (get Homebrew from https://brew.sh if needed)
```

In VS Code, install the **CMake Tools** and **C/C++** extensions (both by Microsoft).

## Build and run

### From the terminal

```bash
cd ~/evo-sim
cmake --preset release            # first time only: downloads and builds raylib (~1 min)
cmake --build --preset release    # compile (re-run after every code change)
./build/release/evosim            # the viewer: four worlds side by side, seeds 1 to 4
./build/release/evosim 7 7 42     # one world per seed you list (up to 16)
```

### From VS Code

Open the `evo-sim` folder. CMake Tools will ask for a preset, so pick **Release**. Then:

- To build, press **F7** (or click *Build* in the status bar).
- To run, choose `evosim` as the launch target in the status bar and click ▶.
- To debug, switch to the **Debug** preset and click the bug icon.

## Viewer controls

The viewer runs several independent worlds at once, one per seed, all in the same environment. Any differences between them come from chance alone.

**Grid** (every world as a live tile):

| Input | Action |
|---|---|
| click a tile | open that world full-size |
| click its `x` | close that world |
| `A` or click `+` | add a world: type a seed and press ENTER (empty = random seed) |
| `R` | restart every world with its own seed |

**Focus** (one world full-size, with plots and the inspector):

| Input | Action |
|---|---|
| `ESC` | back to the grid |
| `TAB` | next world |
| `X` | close this world |
| `R` | restart this world with the same seed (same environment = identical replay) |
| `N` | single step while paused |
| scroll | zoom in and out around the cursor |
| click | inspect a creature: its genes, energy, generation and costs |

**Everywhere:**

| Input | Action |
|---|---|
| `SPACE` | pause / resume |
| `]` / `[` | double / halve simulation speed (x0.25 to x256) |
| `UP` / `DOWN` | raise / lower the food rate, in every world |
| `P` | toggle predation, in every world |
| `D` | toggle the diet gene, in every world |
| `S` | toggle seasons (food rate swings up and down over time), in every world |
| `V` | show every creature's vision radius |

Quit by closing the window (or Cmd+Q). ESC only takes you back to the grid.

You can read a creature's genes from its body:

| Gene | What you see |
|---|---|
| size | body area |
| speed | fast creatures are long and thin, and their tails beat faster |
| sense | eye size |
| diet | hunters have a red rim, swept-back fins, stripes and a pointed snout; plant-eaters have none of these, and a round head with eyes on the sides |
| colour | relatives share a colour, so you can watch families spread or die out |

A hunter moves slowly for a while after a kill. In focus mode, the plots along the bottom show population, the mean ± one standard deviation of speed, size and sense, and a histogram of current diets (with a square-root scale, so the few hunters stay visible).

Try opening the same seed twice (`./build/release/evosim 7 7`): the two worlds stay identical, because the simulation is deterministic.

## Running experiments (headless)

`evolab` runs the same simulation with no window, hundreds of times faster than real time, and writes CSV files. With `--seeds N` it runs N seeds in parallel, one per CPU core, and prints the average and spread of the final traits across seeds:

```bash
./build/release/evolab --seconds 1200 --seeds 10 --out runs/predation.csv
./build/release/evolab --seconds 1200 --seeds 10 --no-predation --out runs/no_predation.csv
python3 scripts/plot_results.py runs/*.csv
```

This writes `runs/predation_seed42.csv`, `runs/predation_seed43.csv`, and so on. The plot script groups the files by name. For each group it draws every seed as a faint line, the average as a bold line, and a band of ± one standard deviation across seeds. If two groups' bands don't overlap, the difference is bigger than chance alone.

Run `./build/release/evolab --help` for all the options (food rate, seasons, world size, first seed and more). The plot script needs matplotlib (`python3 -m pip install matplotlib`).

Always compare **several seeds** before trusting a result. With predation on, 8 seeds ended with speeds from 65 to 131. The setting that produced that spread is the same in every run; only chance differs.

## The model

Each step (1/60 simulated second):

1. Food spawns at `foodSpawnPerSecond` (optionally scaled by a sine wave for seasons).
2. Every creature:
   - **senses**: it flees the nearest visible predator; if none, it heads for the nearest visible food or prey; if nothing is visible, it wanders.
   - **moves** at its `speed` and bounces off the walls.
   - **pays energy** each second:
     - basal: `basalCost * mass^0.75` (Kleiber's law)
     - movement: `movementCost * mass * speed^2` (like kinetic energy)
     - sensing: `senseCost * sense`

     Mass is `size^2`, because bodies are 2D discs.
   - **eats** food it touches, or prey whose size is at least 1.3x smaller and whose centre is inside its body.
   - **dies** if its energy runs out.
   - **reproduces** asexually when its energy reaches 80% of its capacity (`5 * mass`). The energy is split in half, and the child gets a mutated copy of the genome: each gene has a 30% chance of a Gaussian nudge.

With diets on (the default), a creature gets `1 - diet` of a plant's energy and `diet` of a meal of meat. Below 0.3 it never hunts, and above 0.7 it ignores plants. Hunters can take bigger prey the more specialised they are, sprint while chasing, and recover for 18 seconds after a kill. While recovering they move at 30% speed and do not hunt. A parent also pays for its child's body, so bodies are never free energy.

All the numbers are in [`src/sim/Config.hpp`](src/sim/Config.hpp).

### Grazers and hunters (diets on)

Founders start with every diet from 0 to 1, but most are plant-eaters. The population usually splits into two groups: many small, fast **grazers** and fewer, bigger **hunters**. Hunters boom in the first few minutes, then thin out as grazers evolve to be faster. Over 20 seeds (700 to 719) and 1800 simulated seconds, both were still alive in 17 runs. In 2 the hunters died out, and in 1 the grazers did. Numbers vary widely by seed: from 0 to 253 hunters at the end.

```bash
./build/release/evolab --seconds 1800 --seed 700 --seeds 20 --out runs/diet.csv
```

**A bug worth remembering.** In an early version a child's body cost its parent nothing. Hunters evolved to give birth and immediately eat the newborn, which gave them endless free energy. The populations looked healthy, but the counter showed over 800 kills per second. Evolution will find any hole in the energy rules.

### What evolves without the diet gene (`--no-diet`, seed 42, 1200 simulated seconds)

| Environment | speed | size | sense | Why |
|---|---|---|---|---|
| Start | 60 | 6.0 | 60 | |
| Predation on | ~100 | ~9.5 | ~110 | An **arms race**. Being big makes you a predator and safe from others. Wide vision lets you spot threats and prey. |
| Predation off | ~150 | ~3.2 (the floor) | ~60 | Size is pure cost here. Movement cost is `mass * speed^2`, so tiny bodies make speed cheap, and the population turns into small, fast foragers. |
| Scarce food (20/s), predation off | ~147 | ~3.2 | ~91 | Same as above, but vision now pays off. With food far apart, seeing farther beats wandering blindly. |
| Scarce food (20/s), predation on | ~69 | ~8.3 | ~92 | Energy is tight, so the expensive speed gene is held back, and so is size, since mass multiplies every cost. |

The predation-off run also shows a **tragedy of the commons**. As speed evolves upward, the population *falls* (from about 600 to about 300). A faster individual out-competes its neighbours for food, but a population of fast, hungry creatures supports fewer individuals. Selection acts on individuals, not on the group.

## Code layout

```
src/
  core/      Vec2, Random (seeded, so every run is reproducible)
  sim/       the simulation, with no graphics dependency
    Config.hpp        every tunable number
    Genome.*          genes, initial values, mutation
    Entities.hpp      Creature and Food data
    SpatialGrid.hpp   uniform grid for near-O(n) neighbour queries
    World.*           the rules: sensing, movement, energy, eating, reproduction
    Stats.*           population statistics and CSV output
  app/       evosim: the raylib viewer
    Simulation.hpp    one world + its stats history (the viewer holds several)
    Renderer.*        all drawing: grid, focus view, plots (only reads the worlds)
    main.cpp          input, views, fixed-timestep loop
  lab/       evolab: the headless experiment runner (runs seeds in parallel)
scripts/     plot_results.py
```

Design decisions worth knowing:

- **The simulation core has no graphics dependency.** It is a library (`evo_core`) used by both the viewer and the headless runner, which is what makes fast experiments possible.
- **Fixed timestep with an accumulator.** Results don't depend on frame rate, and fast-forward just means running more steps per frame.
- **A spatial grid instead of all-pairs checks.** In a quick test on a slow cloud CPU, 7,500 creatures ran at about 22x real time in one thread.
- **Deterministic.** One seeded RNG means the same seed and config give the same run, so experiments can be repeated exactly.
- **Parallel seeds without locks.** Each evolab thread takes the next seed from an atomic counter and writes only its own result slot. Worlds share no state, so no mutex is needed, and seed 42 gives exactly the same answer in parallel as on its own.
- **Deferred removal.** Dead creatures are flagged during a step and removed afterwards, and newborns are added afterwards too. Indices stay valid while the grid is being used.

## Ideas to extend Stage 2

- Sexual reproduction with crossover (find a mate in range, mix the genes).
- Regions of the world with different food density, to watch **speciation**.
- Seasons or patchy food, to see when hunters survive best.
- Genes for behaviour: flee distance, or an aggressiveness threshold.
- Profile with Instruments, then replace the grid's `vector<vector<int>>` with a flat counting-sort layout and compare.
