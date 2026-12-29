#include <ui/bo1_action_row.h>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <random>
using namespace NexoActionRow;
int main(){
    Cell back={-267,32,61,14,0};
    assert(solve(&back,1,-284,284,4));
    assert(back.left==-267 && back.length==61);
    Cell right={258,20,57,12,1};
    assert(solve(&right,1,-284,284,4) && right.left+right.length==278);
    Cell centre={-15,30,78,12,.5f};
    assert(solve(&centre,1,-284,284,4) && centre.left==-39);
    Cell invalid={0,1,std::numeric_limits<float>::quiet_NaN(),0,0};
    assert(!solve(&invalid,1,-284,284,4));
    assert(!solve(&centre,1,0,6,1));
    std::mt19937 rng(140);
    int checked=0;
    for(float scale:{.5f,.75f,1.f,1.5f,2.f,3.f,4.f}){
        for(int n=1;n<=10;++n)for(int k=0;k<400;++k){
            const float w=scale*(480.f+float(rng()%441)),gap=4*scale;
            Cell row[10];
            for(int i=0;i<n;++i){
                const float fixed=(13+(rng()%2?18:0))*scale;
                const float natural=(12+float(rng()%(k%2?70:440)))*scale;
                row[i]={w*i/n-w*.5f,float(20+rng()%75)*scale,natural+fixed,fixed,i<n/2?0.f:1.f};
            }
            assert(solve(row,n,-w*.5f,w*.5f,gap));
            float cursor=-w*.5f;
            for(int i=0;i<n;++i){
                assert(row[i].left>=cursor-.002f);
                assert(row[i].length>row[i].fixed);
                cursor=row[i].left+row[i].length+gap;
                assert(cursor<=w*.5f+gap+.002f);
            }
            ++checked;
        }
    }
    std::printf("PASS %d action rows, 7 scales, 1-10 neighbours, safe insets and icon reserves\n",checked);
}
