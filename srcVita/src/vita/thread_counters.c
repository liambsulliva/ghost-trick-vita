#include <string.h>
#include <psp2/kernel/threadmgr.h>
#include "thread_counters.h"

void thread_counters_read(struct thread_counters *counters)
{
    SceKernelThreadInfo info;

    memset(counters, 0, sizeof(*counters));
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);
    if (sceKernelGetThreadInfo(sceKernelGetThreadId(), &info) < 0) {
        return;
    }
    counters->ran = info.runClocks;
    counters->interrupt_preempts = info.intrPreemptCount;
    counters->thread_preempts = info.threadPreemptCount;
    counters->releases = info.threadReleaseCount;
    counters->cpu = info.currentCpuId;
}
