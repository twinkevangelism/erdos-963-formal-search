# Erdős #963 search plan

Target `Erdos963.erdos_963.parts.ii` in `FormalConjectures/ErdosProblems/963.lean`. Find 32 distinct positive integers P with no dissociated six-set. A set is dissociated when its subset sums are distinct. The 64 reals in ±P have the same largest dissociated size as P. A dissociated set cannot contain both signs of one integer, and changing signs preserves dissociation by the signed-relation criterion. Thus a witness would give `f 64 ≤ 5` via `Erdos963.f_le`, while `Nat.log 2 64 = 6`.

The Lean header records Erdős's base-three lower bound and explains the weaker positive-only variant. A subsequent research note covers orders through 63. Use the published 24-element example as a control and benchmark. [Original paper](https://www.renyi.hu/~p_erdos/1965-02.pdf) · [Current argument](https://erdosproblems.ai/wiki/research/erdos_963/proof_sketch) · [24-element example](https://fabianarevalo.com/dissociated-subsets)

Represent values 1 through 64 in one 64-bit mask. Enumerate dissociated prefixes in ascending order, starting with subset-sum bit 0 set in a 385-bit table. Appending x is legal exactly when the current sum table and its shift by x are disjoint. Find conflicts on demand with this oracle. When adding a value to a six-free set, fix it as the first element of the oracle call.

The exact search tests a target of 32 in windows [1,B] for B = 40, 48, 56, 64. Represent a subproblem by available mask U and forced mask F. A dissociated six-set Q inside U requires one omission. Branch in value order by the first omitted element of Q outside F, forcing the preceding optional elements. Prune when there are fewer than 32 available values, when Q is forced, or when conflicts with disjoint optional parts require more omissions than the available slack. If F contains a dissociated five-set, restrict U to the positive absolute signed sums of that five-set. This last restriction is optional for correctness.

Spend up to 720 seconds on the CPU sweep. Start a separate exact worker for each window, with a common deadline. After excluding size 32 in a window, lower the size target one at a time to tighten its upper bound. Concurrently run reproducibly seeded randomized extensions and swaps of six-free sets in the same windows, including restarts from the 24-element control. A larger fully checked six-free set is structural progress. Report exact closure only for completed windows.

For a candidate of size 32, independently enumerate every six-subset and check all 64 subset sums for a collision in Python using ordinary integer arithmetic. Apply the same independent check to any improvement on the 24-element benchmark. The bounded windows and heuristic restarts cover only the specified search space.

## Parity refinement

The sweep also uses `parity.cpp` for an exact bound in [1,64]. Divide any nonempty positive integer set by its largest common power of two. This preserves collisions and leaves at least one odd element. Its even part must have no dissociated five-set, since any such five-set extends with one odd element. The individual parity searches exclude 14 even values without a dissociated five-set and 15 odd values without a dissociated six-set.

A normalized 25-set without a dissociated six-set would therefore have 11, 12 or 13 even values. Enumerate all feasible even parts at each size. For every dissociated four-set D in a chosen even part, two chosen odd values x and y must have either x+y or |x-y| in the signed span of D. Otherwise D together with x and y is a dissociated six-set. The implementation intersects the resulting pair constraints from up to five anchors and uses greedy graph coloring as an upper bound on the number of compatible odds. It checks each direct extension with the subset-sum oracle. Excluding all 25-sets also excludes every larger set by taking a 25-subset.

Build both programs from this directory.

```sh
g++ -std=c++20 -O3 -march=native -pthread search.cpp -o search
g++ -std=c++20 -O3 -march=native -pthread parity.cpp -o parity
./search 720
./parity
```

If the bounded sweep yields no larger example, the next candidate from the earlier shortlist is #151. A 41-vertex graph in which every 10-set contains a nontrivial maximal clique would be a witness, using the published upper bound on R(3,10). [Ramsey bound](https://www.combinatorics.org/ojs/index.php/eljc/article/view/v32i4p30)

An independent audit in `audit.cpp` enumerates even parts by increasing values with a table of forbidden extensions computed from explicit subset sums. It reconstructs odd-pair compatibility with direct sum checks and tests the surviving odd extensions with explicit six-subset checks. Build it with the same flags and run `./audit`.
