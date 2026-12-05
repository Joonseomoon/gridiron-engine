# Learning and Rotation Record

Update this briefly at each milestone boundary. Record actual implementation work and a pull request or concrete example. Reviewing or watching helps understanding but is not a substitute for building something.

| Area | A implemented | B implemented | Useful next crossover |
| --- | --- | --- | --- |
| Game state and football rules | M1.1: `applyOutcome` — down/distance, turnovers, scoring, goal-line and safety detection, quarter/halftime/game-over transitions (PR #7, #9); M1.3: second half always starts with the non-opening team, even after a score on the last play of the half (PR #19); M4.1: teams moved out of `GameState` into an engine `Matchup` (PR #46); punts with touchbacks and return touchdowns, snap-plus-runoff clock, clock stops for incompletions, late out of bounds, and the two-minute warning, `clockStops` for timeouts (PR #47) | M1.2: `runGame` game loop with play-count bound, seeded opening coin toss, termination and reproducibility tests (PR #14); M1.3: `PlayResult` — `applyOutcome` now reports what happened (scoring event, turnover kind, quarter/halftime/game end) (PR #21) and its tests (PR #28) | Crossover done both ways in this area |
| Probability sampling and team models | M1.2: 4th-down field-goal decision and distance-dependent make/miss sampling; extended the sampler test suite after mutation testing exposed it as mostly vacuous; M4.1: punt net yards, flat incomplete rate with yardage only for completions, out-of-bounds sampling (PR #47) | M1.1: `OutcomeSampler` — run/pass yardage from team ratings, per-play turnover sampling, seeded RNG, play duration (PR #9) | Crossover done both ways in this area. B could take the golden/draw-order test that is still deferred |
| Batch execution and reproducibility | M2.1: `runBatch` with per-game seeds `batchSeed + i`, `--games` parsing and wiring (PR #29) | M2.2: CSV export with run metadata, recorded shell-quoted command, temp-file-and-rename write, byte-identical reruns (PR #32) | Crossover done both ways in this area |
| Statistics and uncertainty | M2.2: score sds, 95% CIs for win rate and mean margin, convergence table (PR #34) | M2.1: `aggregate` batch summary and batch log (PR #26, #27) | Crossover done both ways in this area |
| Profiling and engine optimization | M3.1: benchmark method, baselines, and profiles; per-game `RandomSource` reusing one normal distribution, 1.35× faster, model `m3-v1` (PR #38) | M3.2: `applyOutcomeInPlace`, no per-play `GameState` copies, 1.13× faster on one thread (PR #41) | Crossover done both ways in this area |
| Parallel execution | M3.2: `parallelFor` with chunks claimed from an atomic counter, worker exceptions carried to the caller (PR #42) | M3.1: `--threads` with a static split of games across threads, identical results at every thread count (PR #37) | Crossover done both ways in this area |
| Strategy policies and analysis | M4.2: scenario validator reporting every problem, `resumeGame` with `runGame` as the coin toss plus the same loop, forced first play (`CandidateAction`, any down) (PR #54); M4.3: late-game punting fix, conservative and aggressive policies, continuation-policy and kicker-rating sensitivity, `compareActions` interface (PR #59, #60) | M4.1: default `Policy` extracted from the sampler with unchanged fingerprints (PR #48); timeouts and regular-season overtime (PR #49); 4.1 checkpoint: punting policy, timeout strategy, kickoff and touchback spots, retune to `m4-v1` (PR #50); M4.2: `LateGamePolicy` — late 4th-down go-for-it when a field goal cannot tie, separate offense and defense timeout windows (PR #55); M4.3: `compareActions` with paired and independent 95% CIs across threads, `compare` command with scenario input checks, 27–24 integration report (PR #62) | Crossover done both ways in this area |
| Data preparation and quality | | | |
| Model fitting and feature evaluation | | | |
| Calibration and historical evaluation | | | |
| Model loading and runtime integration | | | |
| API and service behavior | | | |
| Frontend and result presentation | M1.3: `simulate` command line — argument parsing with strict seed validation, case-insensitive team selection from a built-in table, generated-and-printed seed, error messages and exit codes, with tests (PR #19) | M1.3: play-by-play log and final result block (`GameLog`), wired into `simulate` (PR #21), tests (PR #25) | Both have built user-facing output; M6 frontend work can go to either |
| Market calculations and backtesting | | | |
| Build, tests, documentation, and releases | M0/M1: GoogleTest via CMake FetchContent, GitHub Actions CI, README build/test instructions, M1.1 integration test (PR #6); M1.3: split the build into `gridiron_core` (engine) and `gridiron_cli` libraries, documented CLI decisions in DECISIONS.md and README (PR #19); M1 tooling: warnings-as-errors, sanitizers, and clang-format in CI (PR #18); M2/M3 documentation cleanup and per-milestone decision files (PR #33, #38); M3.2: ThreadSanitizer CI job (PR #42); M4.1: `-Wimplicit-fallthrough` (PR #47); M4.3: source layout, engine and tests in subfolders with includes from `src/` (PR #61) | M1.1: CMake target wiring for the sampler and its tests (PR #9); M3.1: thread library linking (PR #37) | B owns the next build/docs task so this area is not A-only |

## How to use this

- Choose next-round assignments based on interests and gaps, while preserving dependencies.
- The roadmap supplies default crossovers; change them by mutual agreement.
- Prefer meaningful extensions over rewriting completed work for practice.
- Both own tests and documentation throughout the project.
- Breadth does not require identical time, every subcomponent, or equal expertise.
- If one area still has only one implementer, schedule a useful small extension there for the other person.
