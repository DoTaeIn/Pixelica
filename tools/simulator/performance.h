#ifndef CONSOLE_PERFORMANCE_H
#define CONSOLE_PERFORMANCE_H
#include <stdint.h>
/* Histogram uses 0.1 ms upper bounds, with an overflow bucket. */
typedef struct ConsolePerformance {
    uint64_t count,over_budget,buckets[1001];
    double game_sum,lower_sum,total_sum,maximum;
} ConsolePerformance;
void console_performance_add(ConsolePerformance *p,double game,double lower);
double console_performance_p95(const ConsolePerformance *p);
#endif
