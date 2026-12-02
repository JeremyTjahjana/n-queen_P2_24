
#include <string>
#include <utility>
#include <vector>

#include "nqueens.h"
using namespace std;

namespace {

struct Solver{
    int n;
    char papan[144];
    unsigned char maks[13];
    int perlu = 0;
    bool kumpul = false;
    vector<vector<pair<int, int>>> hasil;

    void siapkan(const vector<string> &grid){
        for(int i=0; i<n*n; i++) papan[i] = grid[i/n][i%n];
        for(int r=0; r<n; r++) maks[r] = 255;
        maks[n] = 0;
    }

    int peluang(int i) const{
        if(i == n*n) return 0;
        int r = i/n, tot = maks[r+1];
        for(int j=i; j<(r+1)*n; j++){
            if(papan[j] != 'W' && (j == i || papan[j-1] == 'W')) tot++;
        }
        return tot < maks[r] ? tot : maks[r];
    }

    bool diserang(int r, int c, int dr, int dc) const{
        r += dr; c += dc;
        while(r >= 0 && c >= 0 && c < n){
            char x = papan[r*n + c];
            if(x == 'W') return false;
            if(x == 'Q') return true;
            r += dr; c += dc;
        }
        return false;
    }

    bool aman(int r, int c) const{
        return !diserang(r, c, 0, -1) && !diserang(r, c, -1, -1)
            && !diserang(r, c, -1, 0) && !diserang(r, c, -1, 1);
    }

    void simpan(int cnt){
        hasil.emplace_back();
        vector<pair<int, int>> &v = hasil.back();
        v.reserve(cnt);
        for(int i=0; i<n*n; i++) if(papan[i] == 'Q') v.emplace_back(i/n, i%n);
    }

    void cari(int i, int cnt){
        if(cnt + peluang(i) < perlu) return;

        if(i == n*n){
            if(kumpul) simpan(cnt);
            else perlu = cnt+1;
            return;
        }

        int r = i/n, c = i%n;
        if(papan[i] == '.' && aman(r, c)){
            int j = i+1;
            while(j%n != 0 && papan[j] != 'W') j++;

            papan[i] = 'Q';
            cari(j, cnt+1);
            papan[i] = '.';
        }
        cari(i+1, cnt);
    }
};

}

vector<vector<pair<int, int>>> solveWalled(int n, const vector<string> &grid){
    Solver s;
    s.n = n;
    s.siapkan(grid);

    for(int r=n-1; r>=0; r--){
        s.perlu = s.maks[r+1] + 1;
        s.cari(r*n, 0);
        s.maks[r] = s.perlu - 1;
    }

    s.perlu = s.maks[0];
    s.kumpul = true;
    s.hasil.reserve(1 << 18);
    s.cari(0, 0);

    return std::move(s.hasil);
}
