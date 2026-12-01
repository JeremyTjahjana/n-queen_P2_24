// Walled N-Queens: bitmask + branch and bound (Russian Doll Search)
#include <string>
#include <utility>
#include <vector>

#include "nqueens.h"
using namespace std;

namespace {

struct Solver{
    int n, arah;          // arah: bit 0 = transpose, bit 1 = balik baris
    int perlu = 0;        // minimal jumlah ratu agar cabang masih dilanjutkan
    bool kumpul = false;  // false: cari maksimum, true: kumpulkan papan
    unsigned F[12] = {};  // bit petak kosong (bukan dinding) tiap baris
    unsigned q[12] = {};  // bit ratu tiap baris
    int maks[13] = {};    // maks[r] = ratu terbanyak jika papan hanya baris r..n-1
    vector<vector<pair<int, int>>> hasil;

    // banyak segmen pada baris r yang masih punya petak di dalam x
    int segmen(int r, unsigned x) const{
        return __builtin_popcount((F[r] + x) & ~F[r]);
    }

    // posisi petak (r, c) hasil putaran pada papan asli
    pair<int, int> asli(int r, int c, int o) const{
        if(o & 2) r = n-1-r;
        if(o & 1) return {c, r};
        return {r, c};
    }

    // pilih putaran papan dengan segmen sedikit dan berada di baris atas
    void siapkan(const vector<string> &grid){
        double terbaik = 1e9;
        for(int o=0; o<4; o++){
            int m=0, tot=0;
            for(int r=0; r<n; r++){
                bool lanjut = false;
                for(int c=0; c<n; c++){
                    pair<int, int> p = asli(r, c, o);
                    bool kosong = grid[p.first][p.second] != 'W';
                    if(kosong && !lanjut){
                        m++;
                        tot += r;
                    }
                    lanjut = kosong;
                }
            }
            double nilai = m ? 3.0*m + 4.0*tot/m : 0;
            if(nilai < terbaik){
                terbaik = nilai;
                arah = o;
            }
        }

        for(int r=0; r<n; r++) for(int c=0; c<n; c++){
            pair<int, int> p = asli(r, c, arah);
            if(grid[p.first][p.second] != 'W') F[r] |= 1u << c;
        }
    }

    void simpan(int cnt){
        hasil.emplace_back();
        vector<pair<int, int>> &papan = hasil.back();
        papan.reserve(cnt);
        for(int r=0; r<n; r++){
            for(unsigned x=q[r]; x; x &= x-1) papan.push_back(asli(r, __builtin_ctz(x), arah));
        }
    }

    // cek apakah baris r ke bawah masih bisa memberi "butuh" ratu lagi
    bool cukup(int r, unsigned col, unsigned d1, unsigned d2, int butuh) const{
        int ada = 0;
        while(ada < butuh){
            ada += segmen(r, F[r] & ~(col | d1 | d2));
            if(ada + maks[r+1] < butuh) return false;
            if(++r == n) break;
            col &= F[r];
            d1 = (d1 << 1) & F[r];
            d2 = (d2 >> 1) & F[r];
        }
        return true;
    }

    // sisa: petak yang belum diserang pada segmen yang belum diputuskan di baris r
    // col, d1, d2: serangan dari baris atas, isi: ratu pada baris r
    void cari(int r, unsigned sisa, unsigned col, unsigned d1, unsigned d2, unsigned isi, int cnt){
        while(true){
            if(cnt + segmen(r, sisa) + maks[r+1] < perlu) return;

            if(!sisa){
                // baris selesai, turun ke baris berikutnya
                q[r] = isi;
                if(++r == n) break;
                col = (col | isi) & F[r];
                d1 = ((d1 | isi) << 1) & F[r];
                d2 = ((d2 | isi) >> 1) & F[r];
                isi = 0;
                sisa = F[r] & ~(col | d1 | d2);
                if(!cukup(r, col, d1, d2, perlu - cnt)) return;
                continue;
            }

            // segmen paling kiri: taruh satu ratu, atau dikosongkan
            unsigned seg = sisa & ~(F[r] + (sisa & -sisa));
            sisa ^= seg;
            for(; seg; seg &= seg-1){
                cari(r, sisa, col, d1, d2, isi | (seg & -seg), cnt+1);
            }
        }

        if(cnt < perlu) return;
        if(kumpul) simpan(cnt);
        else perlu = cnt+1;
    }

    void mulai(int r){
        cari(r, F[r], 0, 0, 0, 0, 0);
    }

    void solve(const vector<string> &grid){
        siapkan(grid);

        // tahap 1: cari jumlah maksimum, dari baris paling bawah ke atas
        for(int r=n-1; r>=0; r--){
            perlu = maks[r+1] + 1;
            mulai(r);
            maks[r] = perlu - 1;
        }

        // tahap 2: kumpulkan semua papan dengan jumlah maksimum
        perlu = maks[0];
        kumpul = true;
        hasil.reserve(1 << 18);  // memori yang hanya dipesan tidak ditulis
        mulai(0);
    }
};

}  // namespace

vector<vector<pair<int, int>>> solveWalled(int n, const vector<string> &grid){
    Solver s;
    s.n = n;
    s.solve(grid);
    return std::move(s.hasil);
}