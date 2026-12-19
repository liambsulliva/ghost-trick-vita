#include <stddef.h>
#include <psp2/kernel/modulemgr.h>
#include "run_log.h"
#include "screen_recorder.h"

#define RECORDER_MODULE_PATH "app0:recorder_app.suprx"

//* tailvita-mcp's recorder, it waits for a request file and records only when asked
void screen_recorder_load(void)
{
    int module;

    module = sceKernelLoadStartModule(RECORDER_MODULE_PATH, 0, NULL, 0, NULL, NULL);
    run_log_write("recorder module loaded=%d code=0x%08x", module >= 0, (unsigned int)module);
}
