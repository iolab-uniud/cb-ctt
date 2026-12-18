# CB-CTT solver on EasyLocal 4

This directory is the port of the solver in `../src` (EasyLocal++ 3, tag
`v-el3`) to [EasyLocal 4](https://github.com/iolab-uniud/easylocal). The
original sources are unchanged; the port keeps their structure, data
structures, moves, delta costs and biases, and changes only what EasyLocal 4
requires (see the header comment of each file).

| Original | Port |
| --- | --- |
| `CTT_Data.hh/.cc` (Faculty, TT_State) | `src/ctt_data.hpp/.cpp` |
| `CTT_Helpers.*`: solution manager, cost components, MoveLecture, SwapLectures | `src/ctt_helpers.hpp` |
| `CTT_Helpers.*`: Kick (ENHANCED build) | `src/ctt_kick.hpp` |
| `CTT_Main.cc` (BHC-KSA) | `src/ctt_main.cpp` |
| — | `src/ctt_random.hpp`, `src/ctt_el3compat.hpp`: EL3-compatible RNG and policies |
| — | `src/ctt_checks.cpp`: correctness checks |

## Build

Requirements: Clang 22 or later with libc++ (the build adds `-stdlib=libc++`
off Apple; the project builds all solver versions this way), CMake
3.25 or later, and a checkout of EasyLocal 4 (header-only, no other dependency;
Boost is no longer needed).

```bash
cmake -S el4 -B build -DCMAKE_CXX_COMPILER=clang++ -DEASYLOCAL_DIR=/path/to/easylocal
cmake --build build
```

It builds `ctt_el4` (the solver), `ctt_el4_verify` (the solver with every delta
checked against a full evaluation after each move, and the EL4 assertions on)
and `ctt_el4_checks` (contract and delta checks on given feasible solutions).

## Run

The command line keeps the options of the original, so the examples of the main
README work unchanged with `ctt_el4` in place of `ctt.exe`; the output has the
same format. Only `BHC-KSA` is ported (`BHC-KSAtb` is not, yet). Two options
are new:

- `--main::mode compat` (default): EasyLocal++ 3 semantics (random number
  generators, simulated annealing schedule and acceptance test, hill climbing)
  reproduced as EasyLocal 4 policies. With the same seed the port follows the
  same search trajectory as the original program and returns the same solution.
- `--main::mode native`: the stock EasyLocal 4 runners (`HillClimbing`,
  `SimulatedAnnealing<temperature::Hybrid>` with the Metropolis acceptance) and
  `std::mt19937_64`.
- `--main::check`: checks the consistency of the final solution.

With `--main::output_file`, the summary line has one more field at the end:
the number of evaluations of all stages.

## Audit

The audit of the port (replay of the original trajectories, delta and
validator checks, timings) is in the project repository
`iolab-uniud/ett-llm-solvers`, directory `audit/cb-ctt`.
