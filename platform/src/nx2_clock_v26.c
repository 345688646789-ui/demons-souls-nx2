#include <switch.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

extern void nx2_log(const char *fmt, ...);

enum { NX2_PROF_OC_SAFE = 0, NX2_PROF_OC_MAX = 1, NX2_PROF_FASTLOAD = 2, NX2_PROF_STOCK = 3 };

static int g_clk_inited;
static int g_clk_open[3];
static ClkrstSession g_clk_ses[3];
static int g_profile = NX2_PROF_FASTLOAD;
static int g_clk_atexit;
static const PcvModuleId g_clk_id[3] = { PcvModuleId_CpuBus, PcvModuleId_GPU, PcvModuleId_EMC };
static const char* g_clk_name[3] = { "CPU", "GPU", "EMC" };

static const char* nx2_prof_name(int p)
{
    switch (p) {
    case NX2_PROF_OC_SAFE: return "OC SAFE";
    case NX2_PROF_OC_MAX: return "OC MAX";
    case NX2_PROF_FASTLOAD: return "FASTLOAD";
    default: return "STOCK";
    }
}

static void nx2_clk_close_all(void)
{
    for (int i = 0; i < 3; i++) {
        if (g_clk_open[i]) {
            clkrstCloseSession(&g_clk_ses[i]);
            g_clk_open[i] = 0;
        }
    }
    if (g_clk_inited) {
        clkrstExit();
        g_clk_inited = 0;
    }
}

static void nx2_clock_shutdown(void)
{
    nx2_clk_close_all();
    appletSetCpuBoostMode(ApmCpuBoostMode_Normal);
    nx2_log("[clock] shutdown: clkrst sessions closed, boost normal\n");
}

static int nx2_clk_ensure(void)
{
    if (!g_clk_inited) {
        Result irc = clkrstInitialize();
        nx2_log("[clock] clkrstInitialize rc=0x%x\n", (unsigned)irc);
        if (R_FAILED(irc)) return 0;
        g_clk_inited = 1;
    }
    for (int i = 0; i < 3; i++) {
        if (!g_clk_open[i]) {
            Result orc = clkrstOpenSession(&g_clk_ses[i], g_clk_id[i], 3);
            if (R_SUCCEEDED(orc)) g_clk_open[i] = 1;
            else nx2_log("[clock] open %s rc=0x%x\n", g_clk_name[i], (unsigned)orc);
        }
    }
    return g_clk_open[0] && g_clk_open[1] && g_clk_open[2];
}

static void nx2_clk_log_possible(void)
{
    for (int i = 0; i < 3; i++) {
        if (!g_clk_open[i]) continue;
        u32 rates[16];
        s32 count = 0;
        PcvClockRatesListType type = 0;
        Result rc = clkrstGetPossibleClockRates(&g_clk_ses[i], rates, 16, &type, &count);
        char buf[192];
        int n = 0;
        buf[0] = 0;
        if (R_SUCCEEDED(rc)) {
            if (count > 16) count = 16;
            for (s32 k = 0; k < count && n < (int)sizeof buf - 12; k++)
                n += snprintf(buf + n, sizeof buf - (size_t)n, "%u ", rates[k] / 1000000u);
        }
        nx2_log("[clock] possible %s rc=0x%x count=%d mhz: %s\n", g_clk_name[i], (unsigned)rc, (int)count, buf);
    }
}

static void nx2_clk_read(u32 hz[3], Result grc[3])
{
    for (int i = 0; i < 3; i++) {
        hz[i] = 0;
        grc[i] = 0;
        if (g_clk_open[i]) grc[i] = clkrstGetClockRate(&g_clk_ses[i], &hz[i]);
    }
}

static void nx2_clk_set_one(int i, u32 hz, Result* src)
{
    if (!g_clk_open[i]) { *src = (Result)-1; return; }
    *src = clkrstSetClockRate(&g_clk_ses[i], hz);
}

void nx2_clock_apply(int profile)
{
    if (profile < 0 || profile > 3) profile = NX2_PROF_FASTLOAD;
    g_profile = profile;
    if (!g_clk_atexit) {
        g_clk_atexit = 1;
        atexit(nx2_clock_shutdown);
    }
    if (profile == NX2_PROF_FASTLOAD || profile == NX2_PROF_STOCK) {
        nx2_clk_close_all();
        int boost = profile == NX2_PROF_FASTLOAD ? ApmCpuBoostMode_FastLoad : ApmCpuBoostMode_Normal;
        Result brc = appletSetCpuBoostMode(boost);
        nx2_log("[clock] profile=%s boost rc=0x%x (clkrst sessions closed)\n", nx2_prof_name(profile), (unsigned)brc);
        return;
    }
    /* Leave FASTLOAD: it holds the GPU at its minimum. */
    Result nrc = appletSetCpuBoostMode(ApmCpuBoostMode_Normal);
    nx2_log("[clock] profile=%s leave FASTLOAD rc=0x%x\n", nx2_prof_name(profile), (unsigned)nrc);
    if (!nx2_clk_ensure()) {
        nx2_log("[clock] profile=%s clkrst unavailable, clocks unchanged\n", nx2_prof_name(profile));
        return;
    }
    u32 cpu = 1702400000u;
    u32 gpu = profile == NX2_PROF_OC_MAX ? 1007250000u : 561000000u;
    u32 emc = profile == NX2_PROF_OC_MAX ? 3750000000u : 3200000000u;
    Result src[3] = {0, 0, 0};
    /* Memory first, then GPU, then CPU. */
    nx2_clk_set_one(2, emc, &src[2]);
    nx2_clk_set_one(1, gpu, &src[1]);
    nx2_clk_set_one(0, cpu, &src[0]);
    u32 hz[3];
    Result grc[3];
    nx2_clk_read(hz, grc);
    nx2_log("[clock] profile=%s cpu=%uMHz(rc=0x%x) gpu=%uMHz(rc=0x%x) emc=%uMHz(rc=0x%x) get=0x%x/0x%x/0x%x\n",
            nx2_prof_name(profile),
            hz[0] / 1000000u, (unsigned)src[0],
            hz[1] / 1000000u, (unsigned)src[1],
            hz[2] / 1000000u, (unsigned)src[2],
            (unsigned)grc[0], (unsigned)grc[1], (unsigned)grc[2]);
}

int nx2_clock_profile(void) { return g_profile; }

void nx2_clock_tick(void)
{
    static u64 last;
    u64 now = armGetSystemTick();
    if (last && armTicksToNs(now - last) < 5000000000ull) return;
    last = now;
    if (g_profile != NX2_PROF_OC_SAFE && g_profile != NX2_PROF_OC_MAX) return;
    if (!g_clk_open[0] && !g_clk_open[1] && !g_clk_open[2]) return;
    u32 hz[3];
    Result grc[3];
    nx2_clk_read(hz, grc);
    u32 cpu_t = 1702400000u;
    u32 gpu_t = g_profile == NX2_PROF_OC_MAX ? 1007250000u : 561000000u;
    u32 emc_t = g_profile == NX2_PROF_OC_MAX ? 3750000000u : 3200000000u;
    int drift = (g_clk_open[0] && hz[0] + 1000000u < cpu_t) ||
                (g_clk_open[1] && hz[1] + 1000000u < gpu_t) ||
                (g_clk_open[2] && hz[2] + 1000000u < emc_t);
    if (drift) {
        nx2_log("[clock] drift profile=%s clk=%u/%u/%u, reapply\n",
                nx2_prof_name(g_profile), hz[0] / 1000000u, hz[1] / 1000000u, hz[2] / 1000000u);
        nx2_clock_apply(g_profile);
        nx2_clk_read(hz, grc);
    }
    nx2_log("[clock] live profile=%s clk=%u/%u/%u\n",
            nx2_prof_name(g_profile), hz[0] / 1000000u, hz[1] / 1000000u, hz[2] / 1000000u);
}

void nx2_log_clocks(void)
{
    /* v27: v24's startup. FASTLOAD only; clkrst is touched only when OC SAFE / OC MAX is picked by hand. */
    u32 cfg = 0;
    Result rc = appletGetCurrentPerformanceConfiguration(&cfg);
    nx2_log("[clock] appletGetCurrentPerformanceConfiguration rc=0x%x cfg=0x%x\n", (unsigned)rc, cfg);
    Result brc = appletSetCpuBoostMode(ApmCpuBoostMode_FastLoad);
    cfg = 0;
    appletGetCurrentPerformanceConfiguration(&cfg);
    g_profile = NX2_PROF_FASTLOAD;
    nx2_log("[clock] startup CPU BOOST=FASTLOAD rc=0x%x cfg=0x%x\n", (unsigned)brc, cfg);
}
