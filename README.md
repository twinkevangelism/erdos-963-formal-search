# Parity-Split Reduction and Exact Finite Bound for Erdős Problem 963

Formal Lean 4 verification and exhaustive C++20 search establishing that the maximum size of a subset of $\{1, \dots, 64\}$ containing no dissociated $6$-element subset is **$24$** (ruling out any counterexample witness of size $32$ in $[1, 64]$ for [Erdős Problem 963](https://erdosproblems.com)).

## Mathematical Criterion & Parity Reduction

A finite set $S$ is **dissociated** (`AddDissociated` in Mathlib) if all $2^{|S|}$ subset sums of $S$ are distinct (equivalently, $\sum_{x \in S} \varepsilon_x x = 0$ with $\varepsilon_x \in \{-1, 0, 1\}$ implies $\varepsilon_x = 0$ for all $x$).

1. **Normalization by $2$-adic valuation:** For any nonempty set $A \subseteq \mathbb{N}^+$, dividing every element by the largest common power of $2$ preserves all linear relations among subset sums and ensures $A$ contains at least one odd element $u$.
2. **Parity-Split Lemma:** If $A \subseteq \mathbb{N}$ contains an odd element $u$ and avoids dissociated $(k+1)$-subsets, then its even elements $A_{\text{even}} = \{x \in A : 2 \mid x\}$ cannot contain a dissociated $k$-subset $D$. If $D \subseteq A_{\text{even}}$ were dissociated, then $\sum_{d \in D} \varepsilon_d d \pm u$ could never equal $0$ (since every sum of even integers is even while $u$ is odd), making $D \cup \{u\}$ a dissociated $(k+1)$-subset of $A$.
3. **Signed-Span Pair Constraints:** In $[1, 64]$, individual parity sweeps exclude $14$ even values without a dissociated $5$-set and $15$ odd values without a dissociated $6$-set, restricting any candidate $25$-set to $11$, $12$, or $13$ even elements. For every dissociated $4$-set $D \subseteq A_{\text{even}}$, any two odd elements $x, y \in A_{\text{odd}}$ must satisfy $x + y \in \text{Span}_{\{-1,0,1\}}(D)$ or $|x - y| \in \text{Span}_{\{-1,0,1\}}(D)$, otherwise $D \cup \{x, y\}$ forms a dissociated $6$-set.

## Lean 4 Formalization

The general parity-split reduction is formalized and verified in `963.lean` (submitted upstream in `FormalConjectures/ErdosProblems/963.lean`) with `@[category API, AMS 11]` and zero `sorry`s:

* **Axiom Check:** Verified via `#print axioms` in an independent Lean module to depend strictly on standard axioms (`propext`, `Classical.choice`, `Quot.sound`).
* **Build Verification:** Passes `lake build FormalConjectures/ErdosProblems/963.lean` with exit code `0`.

## Exhaustive Enumeration & Audit

| Computation | Method | Verdict |
| :--- | :--- | :--- |
| `search.cpp` (12-minute sweep) | Multi-threaded heuristic & local search ($\approx 2.8\text{M}$ iterations) | Max size $24$: $\{1, \dots, 21, 24, 25, 27\}$ |
| `parity.cpp` (exact branch-and-bound) | Even-part enumeration + signed-span conflict graph coloring + subset-sum oracle | $0$ valid $25$-sets in $[1, 64]$ |
| `audit.cpp` (independent enumeration) | Cross-check enumeration of $[1, 64]$ parity splits | Confirms exact upper bound $24 < 32$ |

## Reproduce the Search

```bash
cd ~/projects/erdos963-verified
g++ -std=c++20 -O3 -march=native -pthread search.cpp -o search
g++ -std=c++20 -O3 -march=native -pthread parity.cpp -o parity
g++ -std=c++20 -O3 -march=native -pthread audit.cpp -o audit

./search 720
./parity
./audit
```

Full methodology, bounds, and raw run outputs are archived in `PLAN.md`, `sweep.log`, `parity-tight.log`, and `audit.log`.
