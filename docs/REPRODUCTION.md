# Milestone 6 reproduction guide

This guide reproduces the primary held-out experiment from a clean checkout
without overwriting the committed evidence in `experiments/m6/`.

## 1. Build and test

Requirements are CMake 3.21 or newer, a C++20 compiler, SDL2 development
files, Python 3, and matplotlib. The first CMake configure also needs network
access to fetch the pinned doctest and nlohmann/json sources.

```sh
cmake -S . -B build \
  -DCMAKE_BUILD_TYPE=Debug \
  -DASTROPARTY_WARNINGS_AS_ERRORS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

This builds the graphical application, headless runner, map generator, and
test executable. A successful M6 checkout currently reports 287 passing
CTest cases.

## 2. Run the held-out experiment

Run from the repository root. These output paths are intentionally outside
the checkout.

```sh
python3 scripts/run_strategy_comparison.py \
  --experiment-config experiments/configs/m6_global_assignment.json \
  --mapgen-executable build/AstroPartyAI-mapgen \
  --headless-executable build/AstroPartyAI-headless \
  --maps-dir /tmp/astroparty_m6_repro/maps \
  --results-dir /tmp/astroparty_m6_repro/results \
  --analysis-dir /tmp/astroparty_m6_repro/analysis
```

The configuration fixes all experimental choices: six strategies, three map
families, seeds 6000 through 6019, 3,600 ticks, and the simulation and PCG
configuration paths. The script generates 60 maps and runs all 15 unordered
strategy pairs in both side assignments: 30 matches per map and 1,800 total.
It rejects an incomplete or duplicate match matrix before writing analysis.

## 3. Verify the output

Expected invariant counts:

- 600 matches for each of open, clustered, and chokepoint
- 600 appearances for each evaluated strategy
- result schema 2 and diagnostics schema 2 on all 1,800 rows
- 1,186 `TimeLimitDecision`, 602 `TimeLimitDraw`, 12 `ScoreLimit`, and no
  `ExternalRunnerTimeout`
- one row for every family, seed, ordered side assignment, and strategy pair

The manifest and paired statistics are deterministic and should compare
exactly:

```sh
diff -u experiments/m6/results/experiment_manifest.json \
  /tmp/astroparty_m6_repro/results/experiment_manifest.json
diff -u experiments/m6/analysis/pairwise_comparison.csv \
  /tmp/astroparty_m6_repro/analysis/pairwise_comparison.csv
```

The match and summary CSVs contain wall-clock fields:
`matchRuntimeNanoseconds`, each team's `decisionTimeNanoseconds`,
`avgMatchRuntimeMilliseconds`, and `avgDecisionTimeMicroseconds`. Those values
are machine- and load-dependent. All simulation, outcome, diagnostic-count,
map, and statistical fields should match; timing values need not.

The primary, predeclared result is `global` versus `hysteresis`: paired win
rate difference +0.3667 with a map-bootstrap 95% interval of
[+0.2417, +0.4917]. The zero-switch-cost ablation minus `global` is +0.0917
with interval [-0.0333, +0.2167], so the held-out data do not demonstrate an
outcome benefit from the switching penalty. Family-specific and other pair
comparisons are secondary/exploratory and their intervals are not adjusted
for multiple comparisons.

## 4. Quick integration smoke test

```sh
python3 scripts/run_team_experiments.py \
  --executable build/AstroPartyAI-headless \
  --runs 1 --max-ticks 120 \
  --team0-strategy global --team1-strategy baseline \
  --csv /tmp/astroparty_m6_smoke.csv
```

For a single structured diagnostic result:

```sh
./build/AstroPartyAI-headless \
  --config configs/team_resource_battle.json \
  --map configs/maps/team_arena.json \
  --team0-strategy global --team1-strategy hysteresis \
  --max-ticks 3600 --diagnostics
```

On some macOS/Apple ASan environments, the doctest post-build discovery step
can hang after linking the sanitizer test binary. Treat that as unverified
sanitizer runtime, not as a passing sanitizer run. The ordinary Debug and CI
test suites remain the authoritative portable checks.
