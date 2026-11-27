#include <algorithm>
#include <array>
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
    ExactSearch(int target, Clock::time_point deadline, const std::atomic<bool>& stop,
                int forbidden, std::function<Mask(Mask)> accept = {})
        : target_(target), deadline_(deadline), stop_(stop),
          forbidden_(forbidden), accept_(std::move(accept)) {}

    bool run(Mask available) {
        return visit(available, 0);
    }

    std::uint64_t nodes = 0;
    Mask witness = 0;

private:
    bool enumerate(Mask pool, Mask chosen, int left) {
        if (left == 0) {
            if (Clock::now() >= deadline_) {
                return false;
            }
            witness = accept_(chosen);
            return true;
        }
        while (std::popcount(pool) >= left) {
            const Mask bit = low_bit(pool);
            pool ^= bit;
            if (!enumerate(pool, chosen | bit, left - 1) || witness) {
                return witness != 0;
            }
        }
        return true;
    }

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
        if (Mask anchor = dissociated(forced, forbidden_ - 1)) {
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
        while (Mask edge = dissociated(packing_pool, forbidden_, Sums{1}, 0, forced)) {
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
            if (accept_) {
                return enumerate(available & ~forced, forced, target_ - std::popcount(forced));
            }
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
    int forbidden_;
    std::function<Mask(Mask)> accept_;
};


constexpr Mask odd_values = 0x5555555555555555ULL;

int color_bound(Mask pool, const std::array<Mask, 64>& adjacent) {
    int colors = 0;
    while (pool) {
        ++colors;
        Mask color = pool;
        while (color) {
            const Mask bit = low_bit(color);
            pool ^= bit;
            color &= ~(bit | adjacent[value_of(bit) - 1]);
        }
    }
    return colors;
}

Mask add_odds(Mask chosen, Mask pool, int left, const std::array<Mask, 64>& adjacent) {
    if (left == 0) {
        return chosen;
    }

    if (color_bound(pool, adjacent) < left) {
        return 0;
    }
    while (std::popcount(pool) >= left) {
        const Mask bit = low_bit(pool);
        pool ^= bit;
        const int value = value_of(bit);
        const Mask rest = pool & adjacent[value - 1];
        if (std::popcount(rest) < left - 1) {
            continue;
        }
        Sums sums{1};
        sums.set(value);
        if (!dissociated(chosen, 5, sums, bit)) {
            if (Mask found = add_odds(chosen | bit, rest, left - 1, adjacent)) {
                return found;
            }
        }
    }
    return 0;
}

Mask extend_evens(Mask evens, int odds_needed) {
    std::array<Mask, 64> adjacent{};
    adjacent.fill(odd_values);
    const Mask first = dissociated(evens, 4);
    if (first) {
        // Use several distinct four-point anchors when possible.
        std::array<Mask, 5> anchors{first};
        std::size_t count = 1;
        for (Mask bits = first; bits; bits &= bits - 1) {
            if (Mask other = dissociated(evens & ~low_bit(bits), 4)) {
                anchors[count++] = other;
            }
        }
        for (std::size_t index = 0; index < count; ++index) {
            // Subset-sum differences may exceed 64 when the odd pair is added.
            Sums sums{1};
            for (Mask bits = anchors[index]; bits; bits &= bits - 1) {
                sums |= sums << value_of(bits);
            }
            std::array<bool, 127> span{};
            for (int value = 2; value <= 126; value += 2) {
                span[value] = (sums & (sums >> value)).any();
            }
            for (int x = 1; x < 64; x += 2) {
                auto& neighbors = adjacent[x - 1];
                for (Mask bits = neighbors; bits; bits &= bits - 1) {
                    const int y = value_of(bits);
                    if (x == y || (!span[x + y] && !span[std::abs(x - y)])) {
                        neighbors ^= point(y);
                    }
                }
            }
            if (color_bound(odd_values, adjacent) < odds_needed) {
                return 0;
            }
        }
    } else {
        for (int x = 1; x < 64; x += 2) {
            adjacent[x - 1] ^= point(x);
        }
    }
    return add_odds(evens, odd_values, odds_needed, adjacent);
}

int main() {
    const auto deadline = Clock::now() + 420s;
    std::atomic<bool> stop{false};
    const Mask odds = 0x5555555555555555ULL;
    const Mask evens = ~odds;
    const Mask all_even_six = point(2) | point(4) | point(8) | point(16) | point(32) | point(64);
    assert(dissociated(all_even_six, 6) == all_even_six);

    int even_upper = 32;
    int odd_upper = 32;
    auto bound = [&](Mask universe, int forbidden, int known_lower, int& upper,
                     const char* name) {
        for (int target = forbidden == 5 ? 15 : 18; target > known_lower; --target) {
            ExactSearch search(target, deadline, stop, forbidden);
            const bool complete = search.run(universe);
            std::osyncstream out(std::cout);
            out << name << " target=" << target << " nodes=" << search.nodes << " result="
                << (search.witness ? "witness" : complete ? "excluded" : "interrupted");
            if (search.witness) {
                out << " values";
                print_set(out, search.witness);
                break;
            }
            out << '\n';
            if (!complete) {
                break;
            }
            upper = target - 1;
        }
    };
    std::cout << std::unitbuf;
    std::jthread even_worker(bound, evens, 5, 13, std::ref(even_upper), "even");
    std::jthread odd_worker(bound, odds, 6, 12, std::ref(odd_upper), "odd");
    even_worker.join();
    odd_worker.join();
    std::cout << "mixed_parity_upper=" << even_upper + odd_upper
              << " even_upper=" << even_upper << " odd_upper=" << odd_upper << '\n';
    if (even_upper != 13 || odd_upper != 14) {
        return 1;
    }

    // Every set can be divided by its largest common power of two.
    // A normalized 25-set must have 11, 12 or 13 even members.
    std::vector<std::jthread> workers;
    for (int even_count = 11; even_count <= even_upper; ++even_count) {
        workers.emplace_back([&, even_count] {
            std::uint64_t checked = 0;
            ExactSearch search(even_count, deadline, stop, 5, [&](Mask even_set) {
                ++checked;
                return extend_evens(even_set, 25 - even_count);
            });
            const bool complete = search.run(evens);
            std::osyncstream out(std::cout);
            out << "mixed target=25 even=" << even_count << " odd=" << 25 - even_count
                << " even_candidates=" << checked << " nodes=" << search.nodes << " result="
                << (search.witness ? "witness" : complete ? "excluded" : "interrupted");
            if (search.witness) {
                out << " values";
                print_set(out, search.witness);
            } else {
                out << '\n';
            }
        });
    }

}
