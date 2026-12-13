
#include <string>
#include <utility>
#include <vector>

#include "nqueens.h"
using namespace std;

namespace {

struct Solver{
    int n;
    unsigned F[12];
    unsigned q[12];
    unsigned char maks[13];
    int perlu = 0;
    bool kumpul = false;
    vector<vector<pair<int, int>>> hasil;

    void siapkan(const vector<string> &grid){
        for(int r=0; r<n; r++){
            F[r] = 0;
            for(int c=0; c<n; c++) if(grid[r][c] != 'W') F[r] |= 1u << c;
            maks[r] = 255;
        }
        maks[n] = 0;
    }

    int segmen(int r, unsigned ok, int c) const{
        ok &= ~0u << c;
        return __builtin_popcount((F[r] + ok) & ~F[r]);
    }

    int batas(int r, int c, unsigned serang) const{
        int tot = maks[r+1] + segmen(r, F[r] & ~serang, c);
        return tot < maks[r] ? tot : maks[r];
    }

    bool cukup(int r, unsigned kol, unsigned kiri, unsigned kanan, int butuh) const{
        int ada = 0;
        while(true){
            ada += segmen(r, F[r] & ~(kol | kiri | kanan), 0);
            if(ada >= butuh) return true;
            if(ada + maks[r+1] < butuh) return false;
            r++;
            kol &= F[r];
            kiri = (kiri << 1) & F[r];
            kanan = (kanan >> 1) & F[r];
        }
    }

    void simpan(int cnt){
        hasil.emplace_back();
        vector<pair<int, int>> &v = hasil.back();
        v.reserve(cnt);
        for(int r=0; r<n; r++){
            for(int c=0; c<n; c++) if((q[r] >> c) & 1) v.emplace_back(r, c);
        }
    }

    void cari(int r, int c, unsigned kol, unsigned kiri, unsigned kanan, unsigned isi, int cnt){
        if(cnt + batas(r, c, kol | kiri | kanan) < perlu) return;

        while(c < n && !((F[r] >> c) & 1)) c++;

        if(c >= n){
            q[r] = isi;
            if(r+1 == n){
                if(kumpul) simpan(cnt);
                else perlu = cnt+1;
                return;
            }
            int b = r+1;
            kol = (kol | isi) & F[b];
            kiri = ((kiri | isi) << 1) & F[b];
            kanan = ((kanan | isi) >> 1) & F[b];
            if(cukup(b, kol, kiri, kanan, perlu - cnt)) cari(b, 0, kol, kiri, kanan, 0, cnt);
            return;
        }

        int e = c;
        while(e+1 < n && ((F[r] >> (e+1)) & 1)) e++;

        unsigned serang = kol | kiri | kanan;
        for(int x=c; x<=e; x++){
            if((serang >> x) & 1) continue;
            cari(r, e+1, kol, kiri, kanan, isi | (1u << x), cnt+1);
        }
        cari(r, e+1, kol, kiri, kanan, isi, cnt);
    }
};

}

vector<vector<pair<int, int>>> solveWalled(int n, const vector<string> &grid){
    Solver s;
    s.n = n;
    s.siapkan(grid);

    for(int r=n-1; r>=0; r--){
        s.perlu = s.maks[r+1] + 1;
        s.cari(r, 0, 0, 0, 0, 0, 0);
        s.maks[r] = s.perlu - 1;
    }

    s.perlu = s.maks[0];
    s.kumpul = true;
    s.hasil.reserve(1 << 18);
    s.cari(0, 0, 0, 0, 0, 0, 0);

    return std::move(s.hasil);
}
