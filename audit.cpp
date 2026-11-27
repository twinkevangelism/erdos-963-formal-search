#include <array>
#include <bit>
#include <cstdint>
#include <iostream>
#include <vector>

using Mask = std::uint32_t;

bool distinct_sums(const std::array<int, 6>& values, int count) {
    std::array<int, 64> sums{};
    std::array<bool, 385> seen{};
    seen[0] = true;
    for (int index = 0; index < count; ++index) {
        const int length = 1 << index;
        for (int subset = 0; subset < length; ++subset) {
            const int sum = sums[subset] + values[index];
            if (seen[sum]) {
                return false;
            }
            seen[sum] = true;
            sums[length + subset] = sum;
        }
    }
    return true;
}

bool contains_clique(const std::array<Mask, 32>& neighbors, Mask pool, int left) {
    if (left == 0) {
        return true;
    }
    while (std::popcount(pool) >= left) {
        int next = std::countr_zero(pool);
        pool &= pool - 1;
        if (contains_clique(neighbors, pool & neighbors[next], left - 1)) {
            return true;
        }
    }
    return false;
}

bool completes_dissociated_six(const std::array<int, 25>& selected,
                              int count, int start, int depth,
                              std::array<int, 6>& values) {
    if (depth == 5) {
        return distinct_sums(values, 6);
    }
    for (int index = start; index <= count - (5 - depth); ++index) {
        values[depth] = selected[index];
        if (completes_dissociated_six(selected, count, index + 1, depth + 1, values)) {
            return true;
        }
    }
    return false;
}

bool extend_to_25(const std::array<Mask, 32>& neighbors, Mask pool,
                  int count, std::array<int, 25>& selected) {
    if (count == 25) {
        return true;
    }
    while (std::popcount(pool) >= 25 - count) {
        const int next = std::countr_zero(pool);
        pool &= pool - 1;
        const Mask rest = pool & neighbors[next];
        if (!contains_clique(neighbors, rest, 24 - count)) {
            continue;
        }
        std::array<int, 6> group{};
        group[5] = 2 * next + 1;
        if (!completes_dissociated_six(selected, count, 0, 0, group)) {
            selected[count] = group[5];
            if (extend_to_25(neighbors, rest, count + 1, selected)) {
                return true;
            }
        }
    }
    return false;
}

bool pair_constraints_allow_25(const std::array<int, 32>& evens, int count, std::uint64_t& witnesses) {
    const int target = 25 - count;
    std::array<Mask, 32> neighbors{};
    for (int x = 0; x < 32; ++x) {
        neighbors[x] = (~Mask{1}) << x;
    }
    for (int a = 0; a < count - 3; ++a) {
        for (int b = a+1; b < count - 2; ++b) {
            for (int c = b+1; c < count - 1; ++c) {
                for (int d = c+1; d < count; ++d) {
                    std::array<int, 6> values{
                        2 * (evens[a]+1), 2 * (evens[b]+1), 2 * (evens[c]+1), 2 * (evens[d]+1)};
                    if (!distinct_sums(values, 4)) {
                        continue;
                    }
                    for (int x = 0; x < 32; ++x) {
                        values[4] = 2*x+1;
                        for (Mask options = neighbors[x]; options; options &= options - 1) {
                            int y = std::countr_zero(options);
                            values[5] = 2*y+1;
                            if (distinct_sums(values, 6)) {
                                neighbors[x] &= ~(Mask{1} << y);
                            }
                        }
                    }
                    if (!contains_clique(neighbors, ~Mask{0}, target)) {
                        return false;
                    }
                }
            }
        }
    }
    std::array<int, 25> selected{};
    for (int index = 0; index < count; ++index) {
        selected[index] = 2 * (evens[index] + 1);
    }
    if (extend_to_25(neighbors, ~Mask{0}, count, selected)) {
        ++witnesses;
        std::cout << "witness values";
        for (int value : selected) {
            std::cout << ' ' << value;
        }
        std::cout << '\n';
    }
    return true;
}

class Enumerator {
public:
    Enumerator(int forbidden, bool odd)
        : forbidden_(forbidden), odd_(odd),
          blocked_(std::size_t{1} << (5 * (forbidden - 1))) {
        prepare(0, 0, 0);
    }

    std::uint64_t count(int target) {
        found_ = 0;
        pairs_allow = 0;
        witnesses = 0;
        enumerate(~Mask{0}, 0, target);
        return found_;
    }

    std::uint64_t pairs_allow = 0;
    std::uint64_t witnesses = 0;

private:
    void prepare(int depth, std::uint32_t earlier, int lower) {
        for (int value = lower; value <= 32 - forbidden_ + depth; ++value) {
            prefix_[depth] = value;
            if (depth == forbidden_ - 1) {
                std::array<int, 6> values{};
                for (int index = 0; index < forbidden_; ++index) {
                    values[index] = 2 * (prefix_[index] + 1) - odd_;
                }
                if (distinct_sums(values, forbidden_)) {
                    blocked_[earlier] |= Mask{1} << value;
                }
            } else {
                prepare(depth + 1, (earlier << 5) | value, value + 1);
            }
        }
    }

    Mask new_conflicts(int count, int next, int left, int start, std::uint32_t key) {
        if (left == 0) {
            return blocked_[(key << 5) | next];
        }
        Mask blocked = 0;
        for (int j = start; j <= count - left; ++j) {
            blocked |= new_conflicts(count, next, left - 1, j + 1,
                                     (key << 5) | prefix_[j]);
        }
        return blocked;
    }

    void enumerate(Mask pool, int count, int left) {
        if (left == 0) {
            ++found_;
            if (!odd_ && count >= 11 && pair_constraints_allow_25(prefix_, count, witnesses)) {
                ++pairs_allow;
            }
            return;
        }
        while (std::popcount(pool) >= left) {
            const int next = std::countr_zero(pool);
            pool &= pool - 1;
            const Mask violations = count < forbidden_ - 2
                ? 0 : new_conflicts(count, next, forbidden_ - 2, 0, 0);
            prefix_[count] = next;
            enumerate(pool & ~violations, count + 1, left - 1);
        }
    }

    int forbidden_;
    bool odd_;
    std::vector<Mask> blocked_;
    std::array<int, 32> prefix_{};
    std::uint64_t found_ = 0;
};

int main() {
    std::cout << std::unitbuf;
    Enumerator evens(5, false);
    for (int size : {14, 13, 12, 11}) {
        const auto count = evens.count(size);
        std::cout << "even size=" << size << " count=" << count
                  << " compatible with odd pairs=" << evens.pairs_allow
                  << " mixed witnesses=" << evens.witnesses << '\n';
    }
    Enumerator odds(6, true);
    std::cout << "odd size=15 count=" << odds.count(15) << '\n';
}
