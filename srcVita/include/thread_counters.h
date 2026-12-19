#ifndef THREAD_COUNTERS_H
#define THREAD_COUNTERS_H

struct thread_counters {
    unsigned long long ran;
    unsigned int interrupt_preempts;
    unsigned int thread_preempts;
    unsigned int releases;
    int cpu;
};

void thread_counters_read(struct thread_counters *counters);

#endif
