#include "performance.h"
#include <assert.h>
#include <math.h>
int main(void)
{
    ConsolePerformance p={0};
    assert(console_performance_p95(&p)==0);
    for(int i=0;i<95;++i)console_performance_add(&p,1.02,0.03);
    for(int i=0;i<5;++i)console_performance_add(&p,120,2);
    assert(p.count==100 && p.over_budget==5 && p.maximum==122);
    assert(fabs(console_performance_p95(&p)-1.1)<0.0001);
    console_performance_add(&p,-1,0);console_performance_add(&p,NAN,1);
    assert(p.count==100);
    console_performance_add(&p,200,0);
    assert(console_performance_p95(&p)==200);
    return 0;
}
