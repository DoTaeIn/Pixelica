#include "performance.h"
#include <math.h>
void console_performance_add(ConsolePerformance *p,double game,double lower)
{
    double total=game+lower;unsigned bucket;
    if(!isfinite(total) || game<0 || lower<0)return;
    bucket=total>=100.0?1000u:(unsigned)ceil(total*10.0);
    ++p->count;++p->buckets[bucket];p->game_sum+=game;p->lower_sum+=lower;p->total_sum+=total;
    if(total>p->maximum)p->maximum=total;
    if(total>1000.0/60.0)++p->over_budget;
}
double console_performance_p95(const ConsolePerformance *p)
{
    uint64_t sum=0,target=p->count-p->count/20u;
    if(!p->count)return 0;
    for(unsigned i=0;i<=1000u;++i){sum+=p->buckets[i];if(sum>=target)return i==1000u?p->maximum:(double)i/10.0;}
    return p->maximum;
}
