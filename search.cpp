#include <algorithm>
#include <atomic>
#include <bit>
#include <bitset>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <functional>
#include <iostream>
#include <random>
#include <string>
#include <syncstream>
#include <thread>
#include <vector>

using Mask = std::uint64_t;
using Sums = std::bitset<385>;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr Mask interval(int end) {
    return end == 64 ? ~Mask{0} : (Mask{1} << end) - 1;
}

constexpr Mask point(int value) {
    return Mask{1} << (value - 1);
}

constexpr Mask low_bit(Mask mask) {
    return mask & (Mask{0} - mask);
}

int value_of(Mask bit) {
    return std::countr_zero(bit) + 1;
}

Mask dissociated(Mask pool, int left, const Sums& sums = Sums{1},
                  Mask chosen = 0, Mask preferred = 0) {
    if (left == 0) {
        return chosen;
    }
    while (std::popcount(pool) >= left) {
        Mask bit = low_bit((pool & preferred) ? pool & preferred : pool);
        pool ^= bit;
        const Sums shifted = sums << value_of(bit);
        if ((sums & shifted).any()) {
            continue;
        }
        if (Mask found = dissociated(pool, left - 1, sums | shifted,
                                      chosen | bit, preferred)) {
            return found;
        }
    }
    return 0;
}

Mask positive_signed_span(Mask anchor) {
    Sums sums{1};
    for (Mask bits = anchor; bits; bits &= bits - 1) {
        sums |= sums << value_of(bits);
    }

    Mask span = 0;
    for (int distance = 1; distance <= 64; ++distance) {
        if ((sums & (sums >> distance)).any()) {
            span |= point(distance);
        }
    }
    return span;
}

void print_set(std::ostream& out, Mask set) {
    for (; set; set &= set - 1) {
        out << ' ' << value_of(set);
    }
    out << '\n';
}

constexpr Mask seed_set = interval(21) | point(24) | point(25) | point(27);
constexpr int goal = 32;

class ExactSearch {
public:
    ExactSearch(int target, Clock::time_point deadline, const std::atomic<bool>& stop)
        : target_(target), deadline_(deadline), stop_(stop) {}

    bool run(Mask available) {
        return visit(available, 0);
    }

    std::uint64_t nodes = 0;
    Mask witness = 0;

private:
    bool visit(Mask available, Mask forced) {
        if ((nodes++ & 255) == 0 && (stop_.load() || Clock::now() >= deadline_)) {
            return false;
        }

        int capacity = std::popcount(available);
        const int forced_size = std::popcount(forced);
        if (capacity < target_ || forced_size > target_) {
            return true;
        }
        if (forced_size == target_) {
            available = forced;
            capacity = target_;
        }
        if (capacity == target_) {
            forced = available;
        }
        if (Mask anchor = dissociated(forced, 5)) {
            available &= positive_signed_span(anchor);
            capacity = std::popcount(available);
            if ((forced & ~available) || capacity < target_) {
                return true;
            }
        }

        Mask packing_pool = available;
        Mask branch = 0;
        int packed = 0;
        int fewest_options = 7;
        while (Mask edge = dissociated(packing_pool, 6, Sums{1}, 0, forced)) {
            const Mask optional = edge & ~forced;
            if (!optional || ++packed > capacity - target_) {
                return true;
            }
            const int options = std::popcount(optional);
            if (options < fewest_options) {
                branch = optional;
                fewest_options = options;
            }
            packing_pool &= ~optional;
        }

        if (!branch) {
            witness = available;
            while (std::popcount(witness) > target_) {
                witness ^= low_bit(witness & ~forced);
            }
            return true;
        }

        while (branch) {
            const Mask omitted = low_bit(branch);
            branch ^= omitted;
            if (!visit(available ^ omitted, forced) || witness) {
                return witness != 0;
            }
            forced |= omitted;
        }
        return true;
    }

    int target_;
    Clock::time_point deadline_;
    const std::atomic<bool>& stop_;
};

class Results {
public:
    void consider(Mask set, int window, const char* method) {
        const int size = std::popcount(set);
        int previous = best.load();
        while (size > previous) {
            if (best.compare_exchange_weak(previous, size)) {
                std::osyncstream out(std::cout);
                out << "best size=" << size << " window=" << window
                    << " method=" << method << " values";
                print_set(out, set);
                if (size >= goal) {
                    found.store(true);
                }
                return;
            }
        }
    }
    std::atomic<bool> found{false};
    std::atomic<int> best{std::popcount(seed_set)};
};

bool can_add(Mask set, Mask bit) {
    Sums sums{1};
    sums.set(value_of(bit));
    // The old set is six-free, so a newly created six-set must contain bit.
    return !dissociated(set, 5, sums, bit);
}

void heuristic(int bound, unsigned seed, Clock::time_point deadline, Results& results) {
    const Mask universe = interval(bound);
    std::mt19937 random(seed);
    std::vector<int> order(bound);
    for (int index = 0; index < bound; ++index) {
        order[index] = index + 1;
    }

    std::uint64_t iterations = 0;
    Mask best_local = seed_set;
    Mask set = seed_set;
    while (Clock::now() < deadline && !results.found.load()) {
        ++iterations;
        std::shuffle(order.begin(), order.end(), random);
        for (int value : order) {
            const Mask bit = point(value);
            if (!(set & bit) && can_add(set, bit)) {
                set |= bit;
            }
        }
        if (std::popcount(set) > std::popcount(best_local)) {
            best_local = set;
        }
        results.consider(set, bound, "heuristic");

        if ((iterations % 32) == 0) {
            set = (iterations % 128) == 0 ? 0 : best_local;
            if (set == 0) {
                continue;
            }
        }
        // Force one new member, then remove points involved in its conflicts.
        Mask incoming = 0;
        for (int value : order) {
            if (universe & point(value) & ~set) {
                incoming = point(value);
                break;
            }
        }
        if (!incoming) {
            break;
        }
        Sums sums{1};
        sums.set(value_of(incoming));
        while (Mask edge = dissociated(set, 5, sums, incoming)) {
            Mask removable = edge ^ incoming;
            unsigned index = random() % std::popcount(removable);
            while (index--) {
                removable &= removable - 1;
            }
            set ^= low_bit(removable);
        }
        set |= incoming;
    }
    std::osyncstream out(std::cout);
    out << "heuristic window=" << bound << " seed=" << seed
        << " iterations=" << iterations << " best=" << std::popcount(best_local) << '\n';
}

bool raw_dissociated(Mask set) {
    std::vector<int> sums{0};
    for (; set; set &= set - 1) {
        const std::size_t count = sums.size();
        for (std::size_t index = 0; index < count; ++index) {
            sums.push_back(sums[index] + value_of(set));
        }
    }
    std::sort(sums.begin(), sums.end());
    return std::adjacent_find(sums.begin(), sums.end()) == sums.end();
}

bool raw_six_free(Mask set) {
    for (Mask subset = set; subset; subset = (subset - 1) & set) {
        if (std::popcount(subset) == 6 && raw_dissociated(subset)) {
            return false;
        }
    }
    return true;
}

void self_test() {
    assert(!dissociated(seed_set, 6));
    const Mask powers = point(1) | point(2) | point(4) | point(8) | point(16) | point(32);
    assert(dissociated(powers, 6) == powers);
    assert(dissociated(point(2) | point(4) | point(8) | point(16) | point(32) | point(64), 6));
    std::mt19937_64 random(963);
    for (int trial = 0; trial < 256; ++trial) {
        Mask sample = 0;
        while (std::popcount(sample) < 9) {
            sample |= point(static_cast<int>(random() % 64) + 1);
        }
        assert((dissociated(sample, 6) == 0) == raw_six_free(sample));
    }

    const Mask universe = powers | point(3) | point(5) | point(6) | point(7) | point(9) | point(10);
    int largest = 0;
    for (Mask subset = universe; subset; subset = (subset - 1) & universe) {
        if (std::popcount(subset) > largest && raw_six_free(subset)) {
            largest = std::popcount(subset);
        }
    }
    std::atomic<bool> stop{false};
    for (int target = 5; target <= std::popcount(universe); ++target) {
        ExactSearch search(target, Clock::now() + 10s, stop);
        assert(search.run(universe));
        assert(static_cast<bool>(search.witness) == (target <= largest));
        if (search.witness) {
            assert(std::popcount(search.witness) == target);
            assert((search.witness & ~universe) == 0);
            assert(raw_six_free(search.witness));
        }
    }
    std::cout << "self-test passed, seed values";
    print_set(std::cout, seed_set);
}

int main(int argc, char* argv[]) {
    std::cout << std::unitbuf;
    self_test();
    const int seconds = argc > 1 ? std::stoi(argv[1]) : 720;
    if (seconds == 0) {
        return 0;
    }

    Results results;
    const auto start = Clock::now();
    const auto deadline = start + std::chrono::seconds(seconds);
    std::vector<std::jthread> workers;
    std::cout << "sweep seconds=" << seconds << '\n';
    for (int bound : {40, 48, 56, 64}) {
        workers.emplace_back([&, bound] {
            for (int target = goal; target > results.best.load(); --target) {
                ExactSearch search(target, deadline, results.found);
                const bool complete = search.run(interval(bound));
                std::osyncstream out(std::cout);
                out << "exact window=" << bound << " target=" << target
                    << " nodes=" << search.nodes << " result="
                    << (search.witness ? "witness" : complete ? "excluded" : "interrupted") << '\n';
                if (search.witness) {
                    results.consider(search.witness, bound, "exact");
                    break;
                }
                if (!complete || Clock::now() >= deadline) {
                    break;
                }
            }
        });
        workers.emplace_back(heuristic, bound, static_cast<unsigned>(963000 + bound),
                             deadline, std::ref(results));
    }

    for (auto& worker : workers) {
        worker.join();
    }
    const std::chrono::duration<double> elapsed = Clock::now() - start;
    std::cout << "finished elapsed=" << elapsed.count() << "s best=" << results.best.load()
              << " counterexample=" << (results.found.load() ? "yes" : "no") << '\n';
}
