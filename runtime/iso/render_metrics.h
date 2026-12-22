#ifndef ISO_RENDER_METRICS_H
#define ISO_RENDER_METRICS_H
/* Diagnostic player only. Unsigned subtraction handles the 32-bit us wrap. */
#ifdef STUDIO_METRICS
#include <time.h>
static inline unsigned render_us(void){
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (unsigned)t.tv_sec*1000000u+t.tv_nsec/1000;
}
typedef struct {unsigned start,draw,output,uploads,meshes,swaps,reads,cache,xform,index,flush,driver;} RenderMetrics;
extern RenderMetrics renderMetrics;
#define METRIC(...) do { __VA_ARGS__; } while(0)
#else
#define METRIC(...) ((void)0)
#endif
#endif
