# Erdős Problem 963 search

The 12-minute sweep in `search.cpp` found no counterexample. The exact parity search
in `parity.cpp` and the independent enumeration in `audit.cpp` show that the
largest subset of `{1, …, 64}` with no dissociated six-element subset has size 24.
The example is `{1, …, 21, 24, 25, 27}`.

See `PLAN.md` for the search bounds and method, and `sweep.log`,
`parity-tight.log`, and `audit.log` for the results. To reproduce them, compile
each source with `g++ -std=c++20 -O3 -march=native -pthread SOURCE.cpp -o SOURCE`,
then run `./search 720`, `./parity`, and `./audit`. The included executables
were built for the search machine.
