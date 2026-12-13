#include <cstddef>
#include <utility>
#include <vector>

#include "nqueens.h"

namespace {

const int MAX_N = 31;
const int STASH_BYTES = 16384;

typedef std::vector<std::vector<int> > Solutions;
typedef std::vector<std::pair<int, int> > Queens;

struct Search {
    int n;
    int nFree;
    unsigned full;
    unsigned fixedMask;
    unsigned blocked[MAX_N];
    unsigned char shiftNext[MAX_N];
    unsigned bits[MAX_N];
    unsigned char* stash;
    std::size_t stashUsed;
    std::size_t total;
    bool direct;
    const Queens* pre;
    Solutions* out;
};

unsigned countBits(unsigned x) {
    x = x - ((x >> 1) & 0x55555555u);
    x = (x & 0x33333333u) + ((x >> 2) & 0x33333333u);
    x = (x + (x >> 4)) & 0x0F0F0F0Fu;
    return (x * 0x01010101u) >> 24;
}

void build(const Search& s, std::vector<int>& v, const unsigned char* cols) {
    int k = 0;

    for (int r = 0; r < s.n; ++r) {
        if (!((s.fixedMask >> r) & 1u)) {
            v[r] = cols[k++];
        }
    }

    for (std::size_t i = 0; i < s.pre->size(); ++i) {
        v[(*s.pre)[i].first] = (*s.pre)[i].second;
    }
}

void record(Search& s) {
    unsigned char cur[MAX_N];
    unsigned char* dst = cur;

    ++s.total;

    if (!s.direct) {
        if (s.stashUsed + s.nFree >
            static_cast<std::size_t>(STASH_BYTES)) {
            return;
        }

        dst = s.stash + s.stashUsed;
        s.stashUsed += s.nFree;
    }

    for (int k = 0; k < s.nFree; ++k) {
        dst[k] = static_cast<unsigned char>(
            countBits(s.bits[k] - 1u)
        );
    }

    if (s.direct) {
        std::vector<int>& v = (*s.out)[s.total - 1];
        v = std::vector<int>(s.n);
        build(s, v, cur);
    }
}

void place(Search& s, int k, unsigned used, unsigned ld, unsigned rd) {
    unsigned avail = s.full & ~(used | ld | rd | s.blocked[k]);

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

std::vector<std::vector<int> > solvePreplaced(
    int n,
    const std::vector<std::pair<int, int> >& pre
) {
    unsigned char stash[STASH_BYTES];

    Search s;
    s.n = n;
    s.nFree = 0;
    s.fixedMask = 0;
    s.stash = stash;
    s.stashUsed = 0;
    s.total = 0;
    s.direct = false;
    s.pre = &pre;
    s.out = 0;

    if (n < 1 || n > MAX_N) {
        return Solutions();
    }

    s.full = (1u << n) - 1u;

    const std::size_t p = pre.size();

    for (std::size_t i = 0; i < p; ++i) {
        if (pre[i].first < 0 || pre[i].first >= n ||
            pre[i].second < 0 || pre[i].second >= n) {
            return Solutions();
        }

        s.fixedMask |= 1u << pre[i].first;
    }

    for (std::size_t i = 0; i < p; ++i) {
        for (std::size_t j = i + 1; j < p; ++j) {
            const int dr = absInt(pre[i].first - pre[j].first);
            const int dc = absInt(pre[i].second - pre[j].second);

            if (dr == 0 && dc == 0) {
                continue;
            }

            if (dr == 0 || dc == 0 || dr == dc) {
                return Solutions();
            }
        }
    }

    int prev = -1;

    for (int r = 0; r < n; ++r) {
        if ((s.fixedMask >> r) & 1u) {
            continue;
        }

        unsigned mask = 0;

        for (std::size_t i = 0; i < p; ++i) {
            const int fc = pre[i].second;
            const int d = absInt(r - pre[i].first);

            mask |= 1u << fc;

            if (fc + d < n) {
                mask |= 1u << (fc + d);
            }

            if (fc - d >= 0) {
                mask |= 1u << (fc - d);
            }
        }

        if (prev >= 0) {
            s.shiftNext[s.nFree - 1] =
                static_cast<unsigned char>(r - prev);
        }

        s.blocked[s.nFree++] = mask;
        prev = r;
    }

    std::size_t total = 1;

    if (s.nFree > 0) {
        place(s, 0, 0, 0, 0);
        total = s.total;
    }

    if (total == 0) {
        return Solutions();
    }

    Solutions out(total);

    if (s.nFree == 0 ||
        s.stashUsed == total * static_cast<std::size_t>(s.nFree)) {

        for (std::size_t i = 0; i < total; ++i) {
            out[i] = std::vector<int>(n);
            build(s, out[i], stash + i * s.nFree);
        }

    } else {
        s.direct = true;
        s.out = &out;
        s.total = 0;

        place(s, 0, 0, 0, 0);
    }

    return out;
}
