
#define _GNU_SOURCE
#define VK_USE_PLATFORM_VI_NN 1
#include <switch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <malloc.h>
#include <errno.h>
#include <pthread.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <time.h>
#include <sys/iosupport.h>
#include <signal.h>
#include <sys/mman.h>

#include <SDL2/SDL.h>
#include <SDL2/SDL_vulkan.h>
#include <vulkan/vulkan.h>

extern void nx2_log_clocks(void);
extern void nx2_overlay_poll(u64 buttons);
extern int nx2_overlay_menu_open(void);

/* ---------------- logging ---------------- */
static FILE *g_log;
static FILE *g_log2;
static pthread_mutex_t g_log_mu = PTHREAD_MUTEX_INITIALIZER;
static unsigned g_log_writes;

static int log_keep_flushed(const char *s, size_t n) {
    /* Keep crash, error and periodic fps/trace lines on disk immediately. */
    for (size_t i = 0; i + 4 < n; i++) {
        if ((s[i] == '[' && s[i+1] == 'f' && s[i+2] == 'p' && s[i+3] == 's') ||
            (s[i] == '[' && s[i+1] == 't' && s[i+2] == 'r' && s[i+3] == 'a') ||
            (s[i] == '[' && s[i+1] == 'c' && s[i+2] == 'r' && s[i+3] == 'a') ||
            (s[i] == 'F' && s[i+1] == 'A' && s[i+2] == 'I' && s[i+3] == 'L') ||
            (s[i] == 'e' && s[i+1] == 'r' && s[i+2] == 'r' && s[i+3] == 'o'))
            return 1;
    }
    return 0;
}

static void log_line_unlocked(const char *s, size_t n) {
    if (g_log) fwrite(s, 1, n, g_log);
    if (g_log2) fwrite(s, 1, n, g_log2);
    g_log_writes++;
    if (g_log_writes >= 32 || log_keep_flushed(s, n)) {
        g_log_writes = 0;
        if (g_log) fflush(g_log);
        if (g_log2) fflush(g_log2);
    }
}

void nx2_log(const char *fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if (n >= (int)sizeof buf) n = (int)sizeof buf - 1;
    pthread_mutex_lock(&g_log_mu);
    log_line_unlocked(buf, (size_t)n);
    pthread_mutex_unlock(&g_log_mu);
}

/* stdout/stderr: libnx socketpair is unreliable on Switch 2, so hook the
 * stdio devices directly. Every write is copied into both log files and flushed. */
static ssize_t nx2_stdio_write(struct _reent *r, void *fd, const char *ptr, size_t len) {
    (void)r; (void)fd;
    if (!ptr || len == 0) return (ssize_t)len;
    pthread_mutex_lock(&g_log_mu);
    log_line_unlocked(ptr, len);
    pthread_mutex_unlock(&g_log_mu);
    return (ssize_t)len;
}
static int nx2_stdio_open(struct _reent *r, void *fileStruct, const char *path, int flags, int mode) {
    (void)r; (void)fileStruct; (void)path; (void)flags; (void)mode;
    return 0;
}
static int nx2_stdio_close(struct _reent *r, void *fd) {
    (void)r; (void)fd;
    return 0;
}
static devoptab_t g_stdio_tab = {
    .name = "nx2log",
    .write_r = nx2_stdio_write,
    .open_r = nx2_stdio_open,
    .close_r = nx2_stdio_close,
};

/* ---------------- core placement ---------------- */
static unsigned g_core_seen;
static unsigned g_core_threads;

void nx2_log_cores(const char *why) {
    u64 proc = 0;
    s32 ideal = -9;
    u64 mask = 0;
    Result a = svcGetInfo(&proc, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0);
    Result b = svcGetThreadCoreMask(&ideal, &mask, CUR_THREAD_HANDLE);
    nx2_log("[cores] %s process_mask=0x%llx cores=%d ideal=%d thread_mask=0x%llx on=%u rc=0x%x/0x%x seen=0x%x threads=%u\n",
            why ? why : "?",
            (unsigned long long)proc, proc ? __builtin_popcountll(proc) : 0,
            (int)ideal, (unsigned long long)mask,
            (unsigned)svcGetCurrentProcessorNumber(),
            (unsigned)a, (unsigned)b,
            g_core_seen, g_core_threads);
}

void nx2_note_thread_core(const char *who)
{
    s32 ideal = -9;
    u64 mask = 0;
    u32 on = svcGetCurrentProcessorNumber();
    svcGetThreadCoreMask(&ideal, &mask, CUR_THREAD_HANDLE);
    unsigned n = __atomic_add_fetch(&g_core_threads, 1, __ATOMIC_RELAXED);
    unsigned bit = on < 32 ? (1u << on) : 0;
    unsigned seen = __atomic_or_fetch(&g_core_seen, bit, __ATOMIC_RELAXED);
    if (n <= 48 || (n % 32) == 0)
        nx2_log("[cores] %s #%u ideal=%d mask=0x%llx on=%u seen=0x%x\n",
                who ? who : "thread", n, (int)ideal, (unsigned long long)mask, (unsigned)on, seen);
}


/* ---------------- perf & HighGraphics wait counters ---------------- */
unsigned long long nx2_perf_fifo_ns;
unsigned long long nx2_perf_present_ns;
unsigned long long nx2_perf_draw_ns;
unsigned long long nx2_perf_wait_ns;
unsigned long long nx2_perf_submit_ns;
unsigned nx2_perf_draws;
unsigned nx2_perf_waits;

/* v28 producer-consumer trace counters */
unsigned long long nx2_trace_ppu_sim_ns;
unsigned long long nx2_trace_fifo_q_ns;
unsigned long long nx2_trace_slot_wait_ns;
unsigned nx2_trace_slot_waits;
unsigned nx2_trace_kicks;
static unsigned long long g_nx2_last_flip_end_ns;
static unsigned long long g_nx2_last_kick_ns;

static __thread int g_nx2_is_hg;
static unsigned g_nx2_nat_hits;
static unsigned long long g_nx2_hg_lwm;
static unsigned long long g_nx2_hg_sem;
static unsigned long long g_nx2_hg_ef;

unsigned long long nx2_cntpct_ns(void) {
#if defined(__aarch64__)
    unsigned long long cnt, frq;
    __asm__ volatile("mrs %0, cntpct_el0" : "=r"(cnt));
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(frq));
    return frq ? (cnt / frq) * 1000000000ull + ((cnt % frq) * 1000000000ull) / frq : 0ull;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000000000ull + (unsigned long long)ts.tv_nsec;
#endif
}

void nx2_trace_on_flip_kick(void) {
    unsigned long long now = nx2_cntpct_ns();
    unsigned long long prev_end = __atomic_load_n(&g_nx2_last_flip_end_ns, __ATOMIC_RELAXED);
    if (prev_end && now > prev_end) {
        unsigned long long dt = now - prev_end;
        if (dt < 500000000ull)
            __atomic_fetch_add(&nx2_trace_ppu_sim_ns, dt, __ATOMIC_RELAXED);
    }
    __atomic_store_n(&g_nx2_last_kick_ns, now, __ATOMIC_RELAXED);
    __atomic_fetch_add(&nx2_trace_kicks, 1u, __ATOMIC_RELAXED);
}

void nx2_trace_on_present_begin(void) {
    unsigned long long now = nx2_cntpct_ns();
    unsigned long long kick = __atomic_exchange_n(&g_nx2_last_kick_ns, 0ull, __ATOMIC_RELAXED);
    if (kick && now > kick) {
        unsigned long long dt = now - kick;
        if (dt < 500000000ull)
            __atomic_fetch_add(&nx2_trace_fifo_q_ns, dt, __ATOMIC_RELAXED);
    }
}

void nx2_trace_on_present_end(void) {
    __atomic_store_n(&g_nx2_last_flip_end_ns, nx2_cntpct_ns(), __ATOMIC_RELAXED);
}

/* v29: read-only power / battery / dock / temperature status. Never writes clocks or boost modes. */
static int g_nx2_psm_ok, g_nx2_ts_ok;
static char g_nx2_pwr_last[160];

void nx2_power_init(void) {
    Result rc = psmInitialize();
    g_nx2_psm_ok = R_SUCCEEDED(rc);
    nx2_log("[pwr] psmInitialize rc=0x%x\n", (unsigned)rc);
    rc = tsInitialize();
    g_nx2_ts_ok = R_SUCCEEDED(rc);
    nx2_log("[pwr] tsInitialize rc=0x%x\n", (unsigned)rc);
}

/* Compact field: pwr=bat|ac|usb|na dock=0|1 bat=NN% cfg=0x... temp=NN.N/NN.NC (unknown on error). */
void nx2_power_str(char* out, unsigned n) {
    char pwr[8] = "na", bat[8] = "?", cfg[16] = "?", tmp[32] = "?";
    int dock = -1;
    if (g_nx2_psm_ok) {
        PsmChargerType ct;
        if (R_SUCCEEDED(psmGetChargerType(&ct)))
            snprintf(pwr, sizeof pwr, "%s", ct == PsmChargerType_Unconnected ? "bat" : ct == PsmChargerType_EnoughPower ? "ac" : "usb");
        u32 pct = 0;
        if (R_SUCCEEDED(psmGetBatteryChargePercentage(&pct))) snprintf(bat, sizeof bat, "%u%%", (unsigned)pct);
    }
    dock = appletGetOperationMode() == AppletOperationMode_Console ? 1 : 0;
    u32 c = 0;
    if (R_SUCCEEDED(appletGetCurrentPerformanceConfiguration(&c))) snprintf(cfg, sizeof cfg, "0x%x", (unsigned)c);
    if (g_nx2_ts_ok) {
        s32 ti = 0, te = 0;
        Result a = tsGetTemperature(TsLocation_Internal, &ti), b = tsGetTemperature(TsLocation_External, &te);
        if (R_SUCCEEDED(a) && R_SUCCEEDED(b)) snprintf(tmp, sizeof tmp, "%d.%d/%d.%dC", (int)(ti/1000), (int)((ti%1000)/100), (int)(te/1000), (int)((te%1000)/100));
        else if (R_SUCCEEDED(b)) snprintf(tmp, sizeof tmp, "soc=%d.%dC", (int)(te/1000), (int)((te%1000)/100));
    }
    snprintf(out, n, "pwr=%s dock=%s bat=%s cfg=%s temp=%s", pwr, dock < 0 ? "?" : dock ? "1" : "0", bat, cfg, tmp);
}

void nx2_power_log_startup(void) {
    char b[160];
    nx2_power_str(b, sizeof b);
    snprintf(g_nx2_pwr_last, sizeof g_nx2_pwr_last, "%s", b);
    nx2_log("[pwr] startup %s (read-only)\n", b);
}

/* v29: honest per-flip frame trace. One record per presented guest flip, closed at the end of its present.
 * Units: every *_pf value printed from here is milliseconds PER FLIP (window sum / flips in the window). */
extern unsigned long long nx2_perf_fifo_ns;
extern unsigned long long nx2_trace_gpu_ns;
extern volatile int g_nx2_liartes_ppu_hooks;          /* rsx_vulkan_backend: sum of completed slot GPU spans */
extern unsigned nx2_trace_gpu_n;
#define NX2_FR_MAX 512
static struct { unsigned fr, rsx, gpu, sw, pr, ppu; } g_fr[NX2_FR_MAX];
static unsigned g_fr_n;
static unsigned long long g_fr_prev_end, g_fr_prev_fifo, g_fr_prev_gpu, g_fr_prev_sw;
static unsigned long long g_hg_lwm_total, g_hg_sem_total, g_hg_ef_total;
static unsigned long long g_hg_lwm_prev, g_hg_sem_prev, g_hg_ef_prev;
static unsigned long long g_flip_prev_ns, g_flip_gap_sum, g_flip_gap_max;
static unsigned g_flip_gap_n;

static unsigned nx2_us32(unsigned long long ns) { unsigned long long u = ns / 1000ull; return u > 0xFFFFFFFFull ? 0xFFFFFFFFu : (unsigned)u; }

/* Guest flip executed by the RSX walker (FIFO 0xFEAD word) or requested through the HLE. */
void nx2_trace_on_guest_flip(void) {
    unsigned long long now = nx2_cntpct_ns();
    if (g_flip_prev_ns && now > g_flip_prev_ns) {
        unsigned long long dt = now - g_flip_prev_ns;
        if (dt < 1000000000ull) {
            g_flip_gap_sum += dt; g_flip_gap_n++;
            if (dt > g_flip_gap_max) g_flip_gap_max = dt;
        }
    }
    g_flip_prev_ns = now;
    __atomic_fetch_add(&nx2_trace_kicks, 1u, __ATOMIC_RELAXED);
}

void nx2_trace_frame_close(unsigned long long present_ns) {
    unsigned long long now = nx2_cntpct_ns();
    unsigned long long fifo = nx2_perf_fifo_ns;
    unsigned long long gpu = __atomic_load_n(&nx2_trace_gpu_ns, __ATOMIC_RELAXED);
    unsigned long long sw = nx2_trace_slot_wait_ns;
    if (g_fr_prev_end && now > g_fr_prev_end && g_fr_n < NX2_FR_MAX) {
        unsigned long long fr = now - g_fr_prev_end;
        unsigned long long rsx = fifo >= g_fr_prev_fifo ? fifo - g_fr_prev_fifo : fifo;
        unsigned long long gp = gpu >= g_fr_prev_gpu ? gpu - g_fr_prev_gpu : gpu;
        unsigned long long s = sw >= g_fr_prev_sw ? sw - g_fr_prev_sw : sw;
        if (fr < 2000000000ull) {
            unsigned long long busy = present_ns + s;
            g_fr[g_fr_n].fr = nx2_us32(fr);
            g_fr[g_fr_n].rsx = nx2_us32(rsx);
            g_fr[g_fr_n].gpu = nx2_us32(gp);
            g_fr[g_fr_n].sw = nx2_us32(s);
            g_fr[g_fr_n].pr = nx2_us32(present_ns);
            g_fr[g_fr_n].ppu = nx2_us32(fr > busy ? fr - busy : 0);
            g_fr_n++;
        }
    }
    g_fr_prev_end = now; g_fr_prev_fifo = fifo; g_fr_prev_gpu = gpu; g_fr_prev_sw = sw;
}

static int nx2_cmp_u(const void* a, const void* b) { unsigned x = *(const unsigned*)a, y = *(const unsigned*)b; return x < y ? -1 : x > y; }

void nx2_trace_window_print(double frames_unused) {
    (void)frames_unused;
    unsigned n = g_fr_n;
    double sum_fr = 0, sum_rsx = 0, sum_gpu = 0, sum_sw = 0, sum_pr = 0, sum_ppu = 0;
    unsigned worst = 0;
    static unsigned gpu_s[NX2_FR_MAX];
    for (unsigned i = 0; i < n; i++) {
        sum_fr += g_fr[i].fr; sum_rsx += g_fr[i].rsx; sum_gpu += g_fr[i].gpu;
        sum_sw += g_fr[i].sw; sum_pr += g_fr[i].pr; sum_ppu += g_fr[i].ppu;
        gpu_s[i] = g_fr[i].gpu;
        if (g_fr[i].fr > g_fr[worst].fr) worst = i;
    }
    double d = n ? (double)n : 1.0;
    double gpu_p95 = 0;
    if (n) { qsort(gpu_s, n, sizeof gpu_s[0], nx2_cmp_u); gpu_p95 = gpu_s[(n * 95u) / 100u < n ? (n * 95u) / 100u : n - 1] / 1000.0; }
    unsigned long long lwm = g_hg_lwm_total - g_hg_lwm_prev, sem = g_hg_sem_total - g_hg_sem_prev, ef = g_hg_ef_total - g_hg_ef_prev;
    g_hg_lwm_prev = g_hg_lwm_total; g_hg_sem_prev = g_hg_sem_total; g_hg_ef_prev = g_hg_ef_total;
    char pwr[160];
    nx2_power_str(pwr, sizeof pwr);
    const char* hooks = __atomic_load_n(&g_nx2_liartes_ppu_hooks, __ATOMIC_RELAXED) ? "LIARTES66" : "BASE7";
    extern unsigned nx2_vk_nslots(void);
    fprintf(stderr, "[trace] v29 pf: n=%u frame=%.2fms ppu_work=%.2fms rsx_cmd=%.2fms gpu=%.2fms gpu_p95=%.2fms slot_wait=%.2fms present=%.2fms"
            " spu_wait=%.3fms(sem=%.3f ef=%.3f lwm=%.3f) hgwait_sum=%.1fms guest_flip=%.2fms(%u) kicks=%u slots=%u hooks=%s %s\n",
            n, sum_fr / d / 1000.0, sum_ppu / d / 1000.0, sum_rsx / d / 1000.0, sum_gpu / d / 1000.0, gpu_p95,
            sum_sw / d / 1000.0, sum_pr / d / 1000.0,
            (double)(sem + ef + lwm) / 1e6 / d, (double)sem / 1e6 / d, (double)ef / 1e6 / d, (double)lwm / 1e6 / d,
            (double)(sem + ef + lwm) / 1e6,
            g_flip_gap_n ? (double)g_flip_gap_sum / 1e6 / g_flip_gap_n : 0.0, g_flip_gap_n,
            __atomic_exchange_n(&nx2_trace_kicks, 0u, __ATOMIC_RELAXED), nx2_vk_nslots(), hooks, pwr);
    if (n)
        fprintf(stderr, "[trace] v29 worst=%.1fms(rsx=%.1f gpu=%.1f sw=%.1f pr=%.1f ppu_work=%.1f) gpu_samples=%u\n",
                g_fr[worst].fr / 1000.0, g_fr[worst].rsx / 1000.0, g_fr[worst].gpu / 1000.0,
                g_fr[worst].sw / 1000.0, g_fr[worst].pr / 1000.0, g_fr[worst].ppu / 1000.0,
                __atomic_exchange_n(&nx2_trace_gpu_n, 0u, __ATOMIC_RELAXED));
    g_fr_n = 0; g_flip_gap_sum = 0; g_flip_gap_max = 0; g_flip_gap_n = 0;
}

int nx2_thread_is_hg(void) { return g_nx2_is_hg; }
void nx2_nat_hit(void) { __atomic_fetch_add(&g_nx2_nat_hits, 1u, __ATOMIC_RELAXED); }
unsigned nx2_nat_hits_take(void) { return __atomic_exchange_n(&g_nx2_nat_hits, 0u, __ATOMIC_RELAXED); }

void nx2_hg_add(int kind, unsigned long long ns) {
    if (!g_nx2_is_hg) return;
    if (kind == 0) { __atomic_fetch_add(&g_nx2_hg_lwm, ns, __ATOMIC_RELAXED); __atomic_fetch_add(&g_hg_lwm_total, ns, __ATOMIC_RELAXED); }
    else if (kind == 1) { __atomic_fetch_add(&g_nx2_hg_sem, ns, __ATOMIC_RELAXED); __atomic_fetch_add(&g_hg_sem_total, ns, __ATOMIC_RELAXED); }
    else { __atomic_fetch_add(&g_nx2_hg_ef, ns, __ATOMIC_RELAXED); __atomic_fetch_add(&g_hg_ef_total, ns, __ATOMIC_RELAXED); }
}
unsigned long long nx2_hg_lwm_take(void) { return __atomic_exchange_n(&g_nx2_hg_lwm, 0ull, __ATOMIC_RELAXED); }
unsigned long long nx2_hg_sem_take(void) { return __atomic_exchange_n(&g_nx2_hg_sem, 0ull, __ATOMIC_RELAXED); }
unsigned long long nx2_hg_ef_take(void)  { return __atomic_exchange_n(&g_nx2_hg_ef,  0ull, __ATOMIC_RELAXED); }

/* v16 placement on the confirmed 6-core mask 0x3f.
 * Boot/RSX thread is already thread_mask=0x1 (core 0). Keep heavy guest
 * threads off core 0 and pin the named hot ones so they do not bounce.
 * Switch 1 nx_place kept HighGraphics and spu2 off the system core; here
 * the boot thread owns core 0, so guests use cores 1..5. */
void nx2_place_thread(const char *name)
{
    if (!name) name = "";
    g_nx2_is_hg = !strcmp(name, "HighGraphics");
    s32 ideal = -1;
    u64 mask = 0x3E; /* cores 1..5 */
    if (!strcmp(name, "HighGraphics")) { ideal = 1; mask = 0x02; }
    else if (!strcmp(name, "Havok PPU Thread")) { ideal = 2; mask = 0x04; }
    else if (!strcmp(name, "(Dantelion2)SPURuntimeService")) { ideal = 3; mask = 0x08; }
    /* v19: mixer threads stay on cores 1..5 (mask 0x3e), not pinned to core 5. */
    Result rc = svcSetThreadCoreMask(CUR_THREAD_HANDLE, ideal, mask);
    s32 got_ideal = -9;
    u64 got = 0;
    svcGetThreadCoreMask(&got_ideal, &got, CUR_THREAD_HANDLE);
    nx2_log("[cores] place %s ideal=%d mask=0x%llx got_ideal=%d got_mask=0x%llx on=%u rc=0x%x\n",
            name, (int)ideal, (unsigned long long)mask, (int)got_ideal,
            (unsigned long long)got, (unsigned)svcGetCurrentProcessorNumber(), (unsigned)rc);
}

void nx2_log_open(void) {
    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/demons-souls", 0777);
    mkdir("sdmc:/switch/demons-souls/saves", 0777);
    g_log  = fopen("sdmc:/switch/demons-souls/demons_souls_log.txt", "wb");
    g_log2 = fopen("sdmc:/switch/demons_souls_log.txt", "wb");
    if (g_log)  setvbuf(g_log,  NULL, _IOFBF, 65536);
    if (g_log2) setvbuf(g_log2, NULL, _IOFBF, 65536);
    nx2_log("Demon's Souls NX2 (WIP) 0.1.0-nx2-v29b\n");
    nx2_log("Port made by CATLANTERN with Grok Bot\n");
    devoptab_list[STD_OUT] = &g_stdio_tab;
    devoptab_list[STD_ERR] = &g_stdio_tab;
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    if (g_log) {
        fflush(stdout);
        fflush(stderr);
    }
    nx2_log("[nx2] stdout/stderr hooked to demons_souls_log.txt\n");
    nx2_log_cores("boot");
    nx2_log_clocks();
    nx2_power_init();
    nx2_power_log_startup();
}

/* ---------------- heap carve & guest mmap ---------------- */
extern char *fake_heap_start;
extern char *fake_heap_end;

static void *g_guest;
static size_t g_guest_size;
static int g_heap_ok;

void *nx2_guest_base(void) { return g_guest; }
size_t nx2_guest_size(void) { return g_guest_size; }
int nx2_heap_ok(void) { return g_heap_ok; }

void __libnx_initheap(void) {
    char *start = NULL;
    char *end = NULL;
    if (envHasHeapOverride()) {
        uintptr_t base = (uintptr_t)envGetHeapOverrideAddr();
        size_t size = (size_t)envGetHeapOverrideSize();
        /* Prefer 4 GiB guest window if override heap > 4.25 GiB, else 3.5 GiB. */
        size_t want = (size > 0x13fffffffULL) ? 0x100000000ULL : 0xe0000000ULL;
        uintptr_t aligned = (base + 0xffffffffULL) & ~0xffffffffULL;
        if (base != 0 && aligned >= base &&
            aligned + want <= base + size &&
            size - want > 0x0fffffffULL) {
            g_guest = (void *)aligned;
            g_guest_size = want;
            g_heap_ok = 1;
            size_t lo = aligned - base;
            size_t hi = (base + size) - (aligned + want);
            if (lo >= hi) {
                start = (char *)base;
                end = (char *)aligned;
            } else {
                start = (char *)(aligned + want);
                end = (char *)(base + size);
            }
        } else {
            start = (char *)base;
            end = (char *)(base + size);
        }
    } else {
        void *addr = NULL;
        Result rc = svcSetHeapSize(&addr, 0x20000000u);
        if (R_FAILED(rc)) diagAbortWithResult(rc);
        start = (char *)addr;
        end = start + 0x20000000u;
    }
    fake_heap_start = start;
    fake_heap_end = end;
}

void *mmap(void *addr, size_t len, int prot, int flags, int fd, off_t offset) {
    (void)addr; (void)fd; (void)offset;
    if (g_guest && len >= 0xe0000000ULL && len <= 0x200000000ULL) {
        nx2_log("[nx2] guest mmap request %zu MiB, window %zu MiB at %p\n",
                len >> 20, g_guest_size >> 20, g_guest);
        if ((prot & (PROT_READ | PROT_WRITE)) != 0) {
            nx2_log("[nx2] zeroing guest window...\n");
            memset(g_guest, 0, g_guest_size);
            nx2_log("[nx2] guest window zeroed\n");
        }
        return g_guest;
    }
    if (flags & MAP_FIXED) {
        errno = ENOMEM;
        return MAP_FAILED;
    }
    if (len == 0) {
        errno = EINVAL;
        return MAP_FAILED;
    }
    size_t aligned = (len + 0xfffULL) & ~0xfffULL;
    void *p = memalign(0x1000, aligned);
    if (!p) {
        errno = ENOMEM;
        return MAP_FAILED;
    }
    if (prot != PROT_NONE) memset(p, 0, len);
    return p;
}

int munmap(void *addr, size_t len) {
    if (g_guest && (uintptr_t)addr >= (uintptr_t)g_guest &&
        (uintptr_t)addr + len >= (uintptr_t)addr &&
        (uintptr_t)addr + len <= (uintptr_t)g_guest + g_guest_size)
        return 0;
    if (g_guest && addr == g_guest) return 0;
    free(addr);
    return 0;
}

int mprotect(void *addr, size_t len, int prot) { (void)addr; (void)len; (void)prot; return 0; }
int madvise(void *addr, size_t len, int advice) { (void)addr; (void)len; (void)advice; return 0; }

/* ---------------- dlopen / dlsym (static Vulkan) ---------------- */
static int g_vk_handle = 1;

void *dlopen(const char *filename, int flag) {
    (void)flag;
    if (!filename || strstr(filename, "vulkan")) return &g_vk_handle;
    return NULL;
}

void *dlsym(void *handle, const char *symbol) {
    (void)handle;
    if (!symbol) return NULL;
    if (strcmp(symbol, "vkGetInstanceProcAddr") == 0)
        return (void *)&vkGetInstanceProcAddr;
    return (void *)vkGetInstanceProcAddr(VK_NULL_HANDLE, symbol);
}

int dlclose(void *handle) { (void)handle; return 0; }
char *dlerror(void) { return "static vulkan"; }

/* ---------------- SDL2 video / Vulkan surface ---------------- */
static char g_sdl_err[128] = "";
static uint32_t g_sdl_init;
static int g_window = 1;

const char *SDL_GetError(void) { return g_sdl_err; }
uint32_t SDL_WasInit(uint32_t flags) { return g_sdl_init & flags; }
void SDL_QuitSubSystem(uint32_t flags) { g_sdl_init &= ~flags; }

uint32_t SDL_GetTicks(void) {
    return (uint32_t)(armTicksToNs(armGetSystemTick()) / 1000000ull);
}

void SDL_Delay(uint32_t ms) {
    svcSleepThread((s64)ms * 1000000ll);
}

int SDL_SetHint(const char *name, const char *value) { (void)name; (void)value; return 1; }

SDL_Window *SDL_CreateWindow(const char *title, int x, int y, int w, int h, uint32_t flags) {
    (void)title; (void)x; (void)y; (void)w; (void)h; (void)flags;
    return (SDL_Window *)&g_window;
}
void SDL_DestroyWindow(SDL_Window *window) { (void)window; }
void SDL_GetWindowSize(SDL_Window *window, int *w, int *h) {
    (void)window;
    if (w) *w = 1280;
    if (h) *h = 720;
}
uint32_t SDL_GetWindowFlags(SDL_Window *window) {
    (void)window;
    return SDL_WINDOW_SHOWN | SDL_WINDOW_INPUT_FOCUS;
}
int SDL_SetWindowFullscreen(SDL_Window *window, uint32_t flags) { (void)window; (void)flags; return 0; }
const char *SDL_GetCurrentVideoDriver(void) { return "switch2-vi"; }

SDL_bool SDL_Vulkan_GetInstanceExtensions(SDL_Window *window, unsigned int *count, const char **names) {
    (void)window;
    if (!count) return SDL_FALSE;
    if (!names) { *count = 2; return SDL_TRUE; }
    if (*count < 2) return SDL_FALSE;
    names[0] = "VK_KHR_surface";
    names[1] = "VK_NN_vi_surface";
    *count = 2;
    return SDL_TRUE;
}

SDL_bool SDL_Vulkan_CreateSurface(SDL_Window *window, VkInstance instance, VkSurfaceKHR *surface) {
    (void)window;
    VkViSurfaceCreateInfoNN ci;
    memset(&ci, 0, sizeof ci);
    ci.sType = VK_STRUCTURE_TYPE_VI_SURFACE_CREATE_INFO_NN;
    ci.window = nwindowGetDefault();
    nx2_log("[boot] vkCreateViSurfaceNN begin\n");
    VkResult rc = vkCreateViSurfaceNN(instance, &ci, NULL, surface);
    nx2_log("[boot] vkCreateViSurfaceNN rc=%d\n", (int)rc);
    if (rc != VK_SUCCESS) {
        snprintf(g_sdl_err, sizeof g_sdl_err, "vkCreateViSurfaceNN %d", (int)rc);
        return SDL_FALSE;
    }
    return SDL_TRUE;
}

void SDL_Vulkan_GetDrawableSize(SDL_Window *window, int *w, int *h) {
    SDL_GetWindowSize(window, w, h);
}

/* ---------------- SDL2 controller (libnx PadState) ---------------- */
static PadState g_pad;
static int g_pad_ready;

static void pad_refresh(void) {
    if (!g_pad_ready) {
        padConfigureInput(1, HidNpadStyleSet_NpadStandard);
        padInitializeDefault(&g_pad); /* player 1 + handheld */
        g_pad_ready = 1;
    }
    padUpdate(&g_pad);
    nx2_overlay_poll(padGetButtons(&g_pad));
}

int SDL_InitSubSystem(uint32_t flags) {
    if ((flags & SDL_INIT_GAMECONTROLLER) && !g_pad_ready) {
        padConfigureInput(1, HidNpadStyleSet_NpadStandard);
        padInitializeDefault(&g_pad); /* player 1 + handheld */
        g_pad_ready = 1;
    }
    g_sdl_init |= flags;
    return 0;
}

int SDL_NumJoysticks(void) { pad_refresh(); return 1; }
SDL_bool SDL_IsGameController(int index) { return index == 0 ? SDL_TRUE : SDL_FALSE; }
SDL_GameController *SDL_GameControllerOpen(int index) {
    if (index != 0) return NULL;
    pad_refresh();
    return (SDL_GameController *)&g_pad;
}
void SDL_GameControllerClose(SDL_GameController *gc) { (void)gc; }
const char *SDL_GameControllerName(SDL_GameController *gc) { (void)gc; return "Switch Controller"; }
SDL_bool SDL_GameControllerGetAttached(SDL_GameController *gc) { (void)gc; return SDL_TRUE; }

void SDL_GameControllerUpdate(void) {
    static unsigned n;
    pad_refresh();
    if (n < 8u) {
        nx2_log("[boot] pad update %u\n", n);
        n++;
    }
}

SDL_bool SDL_GameControllerHasRumble(SDL_GameController *gc) { (void)gc; return SDL_FALSE; }
int SDL_GameControllerRumble(SDL_GameController *gc, uint16_t low, uint16_t high, uint32_t ms) {
    (void)gc; (void)low; (void)high; (void)ms; return 0;
}
const char *SDL_JoystickNameForIndex(int index) { (void)index; return "Switch Controller"; }
SDL_JoystickID SDL_JoystickGetDeviceInstanceID(int index) { return index; }
SDL_JoystickGUID SDL_JoystickGetDeviceGUID(int index) {
    SDL_JoystickGUID g;
    memset(&g, 0, sizeof g);
    g.data[0] = (uint8_t)index;
    return g;
}

uint8_t SDL_GameControllerGetButton(SDL_GameController *gc, SDL_GameControllerButton button) {
    (void)gc;
    u64 b = padGetButtons(&g_pad);
    if (nx2_overlay_menu_open()) {
        if (button == SDL_CONTROLLER_BUTTON_A || button == SDL_CONTROLLER_BUTTON_B ||
            (button >= SDL_CONTROLLER_BUTTON_DPAD_UP && button <= SDL_CONTROLLER_BUTTON_DPAD_RIGHT))
            return 0;
    }
    switch (button) {
    case SDL_CONTROLLER_BUTTON_A:             return (uint8_t)((b & HidNpadButton_B) != 0);
    case SDL_CONTROLLER_BUTTON_B:             return (uint8_t)((b & HidNpadButton_A) != 0);
    case SDL_CONTROLLER_BUTTON_X:             return (uint8_t)((b & HidNpadButton_Y) != 0);
    case SDL_CONTROLLER_BUTTON_Y:             return (uint8_t)((b & HidNpadButton_X) != 0);
    case SDL_CONTROLLER_BUTTON_BACK:          return (uint8_t)((b & HidNpadButton_Minus) != 0);
    case SDL_CONTROLLER_BUTTON_START:         return (uint8_t)((b & HidNpadButton_Plus) != 0);
    case SDL_CONTROLLER_BUTTON_LEFTSTICK:     return (uint8_t)((b & HidNpadButton_StickL) != 0);
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK:    return (uint8_t)((b & HidNpadButton_StickR) != 0);
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:  return (uint8_t)((b & HidNpadButton_L) != 0);
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return (uint8_t)((b & HidNpadButton_R) != 0);
    case SDL_CONTROLLER_BUTTON_DPAD_UP:       return (uint8_t)((b & HidNpadButton_Up) != 0);
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:     return (uint8_t)((b & HidNpadButton_Down) != 0);
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:     return (uint8_t)((b & HidNpadButton_Left) != 0);
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:    return (uint8_t)((b & HidNpadButton_Right) != 0);
    default: return 0;
    }
}

static int16_t clamp_s16(int32_t v) {
    if (v < -32768) v = -32768;
    if (v > 32767) v = 32767;
    return (int16_t)v;
}

int16_t SDL_GameControllerGetAxis(SDL_GameController *gc, SDL_GameControllerAxis axis) {
    (void)gc;
    u64 b = padGetButtons(&g_pad);
    HidAnalogStickState ls = padGetStickPos(&g_pad, 0);
    HidAnalogStickState rs = padGetStickPos(&g_pad, 1);
    switch (axis) {
    case SDL_CONTROLLER_AXIS_LEFTX:        return clamp_s16(ls.x);
    case SDL_CONTROLLER_AXIS_LEFTY:        return clamp_s16(-ls.y);
    case SDL_CONTROLLER_AXIS_RIGHTX:       return clamp_s16(rs.x);
    case SDL_CONTROLLER_AXIS_RIGHTY:       return clamp_s16(-rs.y);
    case SDL_CONTROLLER_AXIS_TRIGGERLEFT:  return (b & HidNpadButton_ZL) ? 32767 : 0;
    case SDL_CONTROLLER_AXIS_TRIGGERRIGHT: return (b & HidNpadButton_ZR) ? 32767 : 0;
    default: return 0;
    }
}

/* ---------------- SDL2 audio (libnx audout) ---------------- */
enum { NX2_AOB_N = 8, NX2_AOB_BYTES = 4096 };
static AudioOutBuffer g_aob[NX2_AOB_N];
static int16_t *g_abuf[NX2_AOB_N];
static float *g_fq;
static size_t g_fq_len;
static size_t g_fq_cap;
static pthread_mutex_t g_aq_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_t g_audio_th;
static int g_audio_ok;
static int g_audio_run;

static void *audio_thread(void *arg) {
    (void)arg;
    Result prc = svcSetThreadPriority(CUR_THREAD_HANDLE, 0x1C);
    nx2_log("[nx2] audout thread priority 0x1C rc=0x%x\n", (unsigned)prc);
    nx2_note_thread_core("audout");
    while (g_audio_run) {
        pthread_mutex_lock(&g_aq_mu);
        size_t frames = g_fq_len >> 1;
        if (frames > 1024u) frames = 1024u;
        if (frames > 0) {
            AudioOutBuffer *rel = NULL;
            u32 rel_count = 0;
            audoutGetReleasedAudioOutBuffer(&rel, &rel_count);
            int slot = -1;
            for (int i = 0; i < NX2_AOB_N; i++) {
                bool contains = false;
                audoutContainsAudioOutBuffer(&g_aob[i], &contains);
                if (!contains) { slot = i; break; }
            }
            if (slot >= 0) {
                size_t samples = frames << 1;
                int16_t *dst = g_abuf[slot];
                for (size_t i = 0; i < samples; i++) {
                    float v = g_fq[i];
                    if (v > 1.0f) v = 1.0f;
                    else if (v < -1.0f) v = -1.0f;
                    dst[i] = (int16_t)(v * 32767.0f);
                }
                g_aob[slot].next = NULL;
                g_aob[slot].buffer = dst;
                g_aob[slot].buffer_size = NX2_AOB_BYTES;
                g_aob[slot].data_size = frames << 2;
                g_aob[slot].data_offset = 0;
                audoutAppendAudioOutBuffer(&g_aob[slot]);
                size_t rem = g_fq_len - samples;
                memmove(g_fq, g_fq + samples, rem * sizeof(float));
                g_fq_len = rem;
            }
        }
        pthread_mutex_unlock(&g_aq_mu);
        svcSleepThread(4000000ll);
    }
    return NULL;
}

SDL_AudioDeviceID SDL_OpenAudioDevice(const char *device, int iscapture,
                                      const SDL_AudioSpec *desired,
                                      SDL_AudioSpec *obtained, int allowed_changes) {
    (void)device; (void)iscapture; (void)allowed_changes;
    if (obtained && desired) *obtained = *desired;
    if (g_audio_ok) return 1;
    Result rc = audoutInitialize();
    if (R_FAILED(rc)) {
        nx2_log("[nx2] audoutInitialize failed 0x%x\n", (unsigned)rc);
        return 0;
    }
    u32 rate = audoutGetSampleRate();
    u32 ch = audoutGetChannelCount();
    nx2_log("[nx2] audoutInitialize ok, already opened default device %u Hz %u ch\n", rate, ch);
    for (int i = 0; i < NX2_AOB_N; i++) {
        g_abuf[i] = (int16_t *)memalign(0x1000, NX2_AOB_BYTES);
        memset(&g_aob[i], 0, sizeof g_aob[i]);
    }
    g_fq_cap = 96000u; /* 0x17700 floats = 1s stereo at 48 kHz */
    g_fq = (float *)calloc(g_fq_cap, sizeof(float));
    audoutStartAudioOut();
    g_audio_ok = 1;
    g_audio_run = 1;
    pthread_create(&g_audio_th, NULL, audio_thread, NULL);
    nx2_log("[nx2] audout started %u Hz %u ch\n", rate, ch);
    return 1;
}

void SDL_CloseAudioDevice(SDL_AudioDeviceID dev) { (void)dev; g_audio_run = 0; }
void SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause_on) { (void)dev; (void)pause_on; }

int SDL_QueueAudio(SDL_AudioDeviceID dev, const void *data, uint32_t len) {
    (void)dev;
    if (!g_audio_ok || !data) return -1;
    size_t n = (size_t)(len >> 2);
    pthread_mutex_lock(&g_aq_mu);
    size_t avail = g_fq_cap - g_fq_len;
    if (n > avail) n = avail;
    memcpy(g_fq + g_fq_len, data, n * sizeof(float));
    g_fq_len += n;
    pthread_mutex_unlock(&g_aq_mu);
    return 0;
}

uint32_t SDL_GetQueuedAudioSize(SDL_AudioDeviceID dev) {
    (void)dev;
    pthread_mutex_lock(&g_aq_mu);
    uint32_t bytes = (uint32_t)(g_fq_len << 2);
    pthread_mutex_unlock(&g_aq_mu);
    return bytes;
}

void SDL_ClearQueuedAudio(SDL_AudioDeviceID dev) {
    (void)dev;
    pthread_mutex_lock(&g_aq_mu);
    g_fq_len = 0;
    pthread_mutex_unlock(&g_aq_mu);
}

const char *SDL_GetCurrentAudioDriver(void) { return "audout"; }

/* ---------------- SDL2 events / mouse stubs ---------------- */
int SDL_PollEvent(SDL_Event *event) { (void)event; return 0; }
int SDL_PeepEvents(SDL_Event *events, int numevents, SDL_eventaction action, uint32_t minType, uint32_t maxType) {
    (void)events; (void)numevents; (void)action; (void)minType; (void)maxType; return 0;
}
void SDL_AddEventWatch(SDL_EventFilter filter, void *userdata) { (void)filter; (void)userdata; }
void SDL_DelEventWatch(SDL_EventFilter filter, void *userdata) { (void)filter; (void)userdata; }
int SDL_SetRelativeMouseMode(SDL_bool enabled) { (void)enabled; return 0; }
uint32_t SDL_GetMouseState(int *x, int *y) { if (x) *x = 0; if (y) *y = 0; return 0; }
void SDL_WarpMouseInWindow(SDL_Window *window, int x, int y) { (void)window; (void)x; (void)y; }

/* ---------------- POSIX helpers ---------------- */
int timespec_get(struct timespec *ts, int base) {
    (void)base;
    return clock_gettime(CLOCK_REALTIME, ts) == 0 ? 1 : 0;
}

int pipe(int fds[2]) {
    return socketpair(AF_UNIX, SOCK_STREAM, 0, fds);
}

int pthread_setname_np(pthread_t thread, const char *name) {
    (void)thread; (void)name; return 0;
}

int sigaction(int signum, const struct sigaction *act, struct sigaction *oldact) {
    (void)signum; (void)act;
    if (oldact) memset(oldact, 0, sizeof *oldact);
    return 0;
}

/* ---------------- crash handler ---------------- */
alignas(16) u8 __nx_exception_stack[0x8000];
u64 __nx_exception_stack_size = sizeof(__nx_exception_stack);
extern char __code_start[];

static void crash_write(FILE *f, const char *s) {
    if (f) { fputs(s, f); fflush(f); }
}

static void crash_all(FILE *f, const char *s) {
    crash_write(g_log, s);
    crash_write(g_log2, s);
    crash_write(f, s);
}

static void crash_reg(FILE *f, const char *name, u64 value) {
    char line[160];
    snprintf(line, sizeof line, "%s 0x%016llx\n", name, (unsigned long long)value);
    crash_all(f, line);
}

void __libnx_exception_handler(ThreadExceptionDump *ctx) {
    if (g_log) fflush(g_log);
    if (g_log2) fflush(g_log2);
    fflush(stderr);
    FILE *f = fopen("sdmc:/switch/demons-souls/crash.txt", "w");
    char line[160];
    crash_all(f, "\n[crash] __libnx_exception_handler\n");
    if (!ctx) {
        crash_write(f, "null context\n");
    } else {
        u64 base = (u64)(uintptr_t)__code_start;
        snprintf(line, sizeof line, "type 0x%08x esr 0x%08x\n", (unsigned)ctx->error_desc, (unsigned)ctx->esr);
        crash_all(f, line);
        crash_reg(f, "pc", ctx->pc.x);
        crash_reg(f, "pc_offset", ctx->pc.x - base);
        crash_reg(f, "lr", ctx->lr.x);
        crash_reg(f, "lr_offset", ctx->lr.x - base);
        crash_reg(f, "sp", ctx->sp.x);
        crash_reg(f, "fp", ctx->fp.x);
        crash_reg(f, "far", ctx->far.x);
        crash_reg(f, "text_base", base);
        if (g_guest && ctx->far.x >= (u64)(uintptr_t)g_guest &&
            ctx->far.x < (u64)(uintptr_t)g_guest + g_guest_size) {
            snprintf(line, sizeof line, "far_in_guest 1 guest_addr 0x%08llx\n",
                     (unsigned long long)(ctx->far.x - (u64)(uintptr_t)g_guest));
            crash_all(f, line);
        } else {
            crash_all(f, "far_in_guest 0\n");
        }
        for (int i = 0; i < 8; i++) {
            char name[8];
            snprintf(name, sizeof name, "x%d", i);
            crash_reg(f, name, ctx->cpu_gprs[i].x);
        }
    }
    FILE *files[3] = {g_log, g_log2, f};
    for (int i = 0; i < 3; i++) {
        if (files[i]) {
            fflush(files[i]);
            fsync(fileno(files[i]));
        }
    }
    if (f) fclose(f);
    svcExitProcess();
}
