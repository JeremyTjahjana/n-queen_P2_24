#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "nqueens.h"

namespace {
const int MAX_N = 31;
const int STASH_BYTES = 24576;

const int BIT_TO_COL[37] = {
    0, 0, 1, 26, 2, 23, 27, 0, 3, 16, 24, 30, 28,
    11, 0, 13, 4, 7, 17, 0, 25, 22, 0, 15, 29, 10,
    12, 6, 0, 21, 14, 9, 5, 20, 8, 19, 18
};

struct Search {
    int n;
    int nFree;
    unsigned full;
    int colOf[MAX_N];
    int freeRow[MAX_N];
    unsigned blocked[MAX_N];
    int shiftNext[MAX_N];
    unsigned bits[MAX_N];
    unsigned char* stash;
    std::size_t stashUsed;
    std::size_t total;
    bool direct;
    std::vector<std::vector<int>> solutions;
};

void record(Search& s) {
    if (s.direct) {
        for (int k = 0; k < s.nFree; ++k) {
            s.colOf[s.freeRow[k]] =
                BIT_TO_COL[s.bits[k] % 37u];
        }

        s.solutions.push_back(
            std::vector<int>(s.colOf, s.colOf + s.n)
        );

        NQ_SNAPSHOT(
            nq::queensOf(s.solutions.back()),
            "solution " + std::to_string(s.solutions.size())
        );

        return;
    }

    ++s.total;

    if (s.stashUsed + s.nFree <=
        static_cast<std::size_t>(STASH_BYTES)) {

        unsigned char* out = s.stash + s.stashUsed;

        for (int k = 0; k < s.nFree; ++k) {
            out[k] = static_cast<unsigned char>(
                BIT_TO_COL[s.bits[k] % 37u]
            );
        }

        s.stashUsed += s.nFree;
    }
}

void place(
    Search& s,
    int k,
    unsigned used,
    unsigned ld,
    unsigned rd
) {
    unsigned avail =
        s.full & ~(used | ld | rd | s.blocked[k]);

    if (k == s.nFree - 1) {
        while (avail) {
            const unsigned bit = avail & (~avail + 1u);
            avail ^= bit;
            s.bits[k] = bit;
            record(s);
        }
        return;
    }

    const int sh = s.shiftNext[k];

    while (avail) {
        const unsigned bit = avail & (~avail + 1u);
        avail ^= bit;
        s.bits[k] = bit;

        place(
            s,
            k + 1,
            used | bit,
            ((ld | bit) << sh) & s.full,
            (rd | bit) >> sh
        );
    }
}

int absInt(int x) {
    return x < 0 ? -x : x;
}

} 

std::vector<std::vector<int>> solvePreplaced(
    int n,
    const std::vector<std::pair<int, int>>& preplaced
) {
    unsigned char stash[STASH_BYTES];

    Search s;
    s.n = n;
    s.nFree = 0;
    s.stash = stash;
    s.stashUsed = 0;
    s.total = 0;
    s.direct = false;

    if (n < 1 || n > MAX_N) {
        return std::move(s.solutions);
    }

    s.full = (1u << n) - 1u;

    for (int r = 0; r < n; ++r) {
        s.colOf[r] = -1;
    }

    const std::size_t p = preplaced.size();

    for (std::size_t i = 0; i < p; ++i) {
        const int r = preplaced[i].first;
        const int c = preplaced[i].second;

        if (r < 0 || r >= n || c < 0 || c >= n) {
            return std::move(s.solutions);
        }
    }

    for (std::size_t i = 0; i < p; ++i) {
        const int r = preplaced[i].first;
        const int c = preplaced[i].second;

        for (std::size_t j = i + 1; j < p; ++j) {
            const int dr = absInt(r - preplaced[j].first);
            const int dc = absInt(c - preplaced[j].second);

            if (dr == 0 && dc == 0) {
                continue;
            }

            if (dr == 0 || dc == 0 || dr == dc) {
                return std::move(s.solutions);
            }
        }

        s.colOf[r] = c;
    }

    for (int r = 0; r < n; ++r) {
        if (s.colOf[r] >= 0) {
            continue;
        }

        unsigned mask = 0;

        for (std::size_t i = 0; i < p; ++i) {
            const int fc = preplaced[i].second;
            const int d = absInt(r - preplaced[i].first);

            mask |= 1u << fc;

            if (fc + d < n) {
                mask |= 1u << (fc + d);
            }

            if (fc - d >= 0) {
                mask |= 1u << (fc - d);
            }
        }

        if (s.nFree > 0) {
            s.shiftNext[s.nFree - 1] =
                r - s.freeRow[s.nFree - 1];
        }

        s.freeRow[s.nFree] = r;
        s.blocked[s.nFree] = mask;
        ++s.nFree;
    }

    if (s.nFree == 0) {
        s.solutions.reserve(1);

        s.solutions.push_back(
            std::vector<int>(s.colOf, s.colOf + n)
        );

        NQ_SNAPSHOT(
            nq::queensOf(s.solutions.back()),
            "solution 1"
        );

        return std::move(s.solutions);
    }

    place(s, 0, 0, 0, 0);

    if (s.total == 0) {
        return std::move(s.solutions);
    }

    s.solutions.reserve(s.total);

    if (s.stashUsed ==
        s.total * static_cast<std::size_t>(s.nFree)) {

        for (std::size_t i = 0; i < s.total; ++i) {
            const unsigned char* in =
                stash + i * s.nFree;

            for (int k = 0; k < s.nFree; ++k) {
                s.colOf[s.freeRow[k]] = in[k];
            }

            s.solutions.push_back(
                std::vector<int>(s.colOf, s.colOf + n)
            );

            NQ_SNAPSHOT(
                nq::queensOf(s.solutions.back()),
                "solution " + std::to_string(s.solutions.size())
            );
        }
    } else {
        s.direct = true;
        place(s, 0, 0, 0, 0);
    }

    return std::move(s.solutions);
}
