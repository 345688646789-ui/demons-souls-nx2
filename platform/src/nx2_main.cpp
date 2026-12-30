
#include <switch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

extern "C" void nx2_log_open(void);
extern "C" void nx2_log(const char *fmt, ...);
extern "C" void *nx2_guest_base(void);
extern "C" size_t nx2_guest_size(void);
extern "C" int nx2_heap_ok(void);
int ds_boot_main(int argc, char **argv);

static int exists(const char *p) {
    struct stat st;
    return stat(p, &st) == 0;
}

static int mount_user(void) {
    FsFileSystem user_fs;
    Result rc = fsOpenBisFileSystem(&user_fs, FsBisPartitionId_User, "");
    if (R_FAILED(rc)) {
        nx2_log("[nx2] fsOpenBisFileSystem(User) failed: 0x%08x\n", (unsigned)rc);
        return 0;
    }
    if (fsdevMountDevice("user", user_fs) == -1) {
        nx2_log("[nx2] fsdevMountDevice(user) failed\n");
        fsFsClose(&user_fs);
        return 0;
    }
    nx2_log("[nx2] mounted user:/\n");
    return 1;
}

/* Returns path to EBOOT.elf, or NULL. */
static const char *find_game(char *out, size_t cap) {
    static const char *roots[] = {
        "sdmc:/switch/demons-souls/game/PS3_GAME",
        "user:/demons-souls/game/PS3_GAME",
        "user:/switch/demons-souls/game/PS3_GAME",
        "sdmc:/switch/demons-souls/PS3_GAME",
        "user:/demons_souls/PS3_GAME",
        "sdmc:/switch/demons_souls/PS3_GAME",
        "sdmc:/switch/demons-souls/game",
        "user:/demons-souls/game",
        "sdmc:/switch/demons-souls",
    };
    for (size_t i = 0; i < sizeof roots / sizeof roots[0]; i++) {
        char elf[512], bin[512], usr[512];
        snprintf(elf, sizeof elf, "%s/USRDIR/EBOOT.elf", roots[i]);
        snprintf(bin, sizeof bin, "%s/USRDIR/EBOOT.BIN", roots[i]);
        snprintf(usr, sizeof usr, "%s/USRDIR", roots[i]);
        nx2_log("[nx2] probe %s elf=%d bin=%d usrdir=%d\n", roots[i], exists(elf), exists(bin), exists(usr));
        if (exists(elf)) {
            snprintf(out, cap, "%s", elf);
            return out;
        }
        if (exists(bin) || exists(usr)) {
            /* Encrypted SELF cannot be loaded by the recomp loader. Use the decrypted ELF shipped in romfs. */
            if (exists("romfs:/EBOOT.elf")) {
                snprintf(out, cap, "%s", "romfs:/EBOOT.elf");
                nx2_log("[nx2] found game data at %s but no EBOOT.elf; using romfs:/EBOOT.elf\n", roots[i]);
                /* VFS root must be the folder that contains PS3_GAME. */
                char root[512];
                snprintf(root, sizeof root, "%s", roots[i]);
                size_t n = strlen(root);
                const char *suffix = "/PS3_GAME";
                size_t sl = strlen(suffix);
                if (n > sl && strcmp(root + n - sl, suffix) == 0) root[n - sl] = 0;
                setenv("PS3_VFS_ROOT", root, 1);
                nx2_log("[nx2] PS3_VFS_ROOT=%s\n", root);
                return out;
            }
        }
    }
    return NULL;
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    nx2_log_open();
    Result romfs_rc = romfsInit();
    nx2_log("[nx2] romfsInit rc=0x%08x\n", (unsigned)romfs_rc);
    nx2_log("[nx2] heap carve ok=%d guest=%p size=%zu MiB\n", nx2_heap_ok(), nx2_guest_base(), nx2_guest_size() >> 20);
    if (envHasHeapOverride())
        nx2_log("[nx2] override heap %p + %llu MiB\n", envGetHeapOverrideAddr(), (unsigned long long)(envGetHeapOverrideSize() >> 20));
    else
        nx2_log("[nx2] no heap override\n");

    mount_user();
    mkdir("sdmc:/switch/demons-souls/saves", 0777);
    setenv("PS3_GAMEDATA_ROOT", "sdmc:/switch/demons-souls/saves", 1);
    setenv("PS3_HDD0_ROOT", "sdmc:/switch/demons-souls/hdd0", 1);
    setenv("PS3_HDD1_ROOT", "sdmc:/switch/demons-souls/hdd1", 1);
    setenv("PS3_DEV_FLASH", "sdmc:/switch/demons-souls/no_flash", 1);
    mkdir("sdmc:/switch/demons-souls/hdd0", 0777);
    mkdir("sdmc:/switch/demons-souls/hdd1", 0777);
    mkdir("sdmc:/switch/demons-souls/no_flash", 0777);
    setenv("PS3_NO_SAIL", "1", 1);
    setenv("PS3RECOMP_VK_WINDOW", "1", 1);
    nx2_log("[nx2] PS3RECOMP_VK_WINDOW=1\n");
    /* PC play.sh and Android set this. Without it vk_guest_init leaves
     * s_g.on = 0, the Vulkan backend stays on the vtable path, and
     * vk_cb_draw_indexed drops every DRAW_INDEX_ARRAY. The v7 log says
     * "vtable path" and [fps] stays at 0 draws a frame. */
    setenv("PS3RECOMP_VK_GUEST_PROGRAMS", "1", 1);
    setenv("PS3_VERBOSE", "0", 1);
    setenv("VK_DRAW_BATCH", "1", 1);
    setenv("VK_INFLIGHT", "3", 0);
    mkdir("sdmc:/switch/demons-souls/spirv", 0777);
    setenv("PS3RECOMP_SPIRV_CACHE", "sdmc:/switch/demons-souls/spirv", 1);
    setenv("RSX_VK_PIPELINE_CACHE", "1", 1);
    {
        const char *scale = "0.6667";
        FILE *rf = fopen("sdmc:/switch/demons-souls/nx2_res.txt", "r");
        char rb[32] = {0};
        if (rf) {
            if (fgets(rb, sizeof rb, rf)) {
                if (rb[0] == '0' && rb[2] == '5' && rb[3] != '6') scale = "0.5";
                else if (rb[0] == '1') scale = "1";
            }
            fclose(rf);
        }
        setenv("DES_RES_SCALE", scale, 1);
        int mk = mkdir("sdmc:/switch/demons-souls/spirv", 0777);
        FILE *probe = fopen("sdmc:/switch/demons-souls/spirv/nx2_probe.tmp", "wb");
        int wrote = probe && fputs("ok", probe) >= 0;
        if (probe) fclose(probe);
        int ren = wrote && rename("sdmc:/switch/demons-souls/spirv/nx2_probe.tmp", "sdmc:/switch/demons-souls/spirv/nx2_probe.txt") == 0;
        nx2_log("[nx2] spirv mkdir=%d probe_write=%d rename=%d DES_RES_SCALE=%s pipeline_cache=1\n", mk, wrote, ren, scale);
        remove("sdmc:/switch/demons-souls/spirv/nx2_probe.tmp");
    }
    nx2_log("[nx2] PS3RECOMP_VK_GUEST_PROGRAMS=1 VK_DRAW_BATCH=1 VK_INFLIGHT=%s\n", getenv("VK_INFLIGHT") ? getenv("VK_INFLIGHT") : "4");
    setenv("PS3_NP_STRICT_OFFLINE", "1", 1);
    /* Demon's Souls launchers (play.sh, PLAY.bat, android_main) set these.
     * SPURS_JC_EVENTS defaults to ON: jc_signal_done posts a synthetic
     * completion into EVERY attached SPURS queue. DeS attaches one queue per
     * Havok SPU port; the command-dispatcher chain 0x1065DE00 fills them
     * (capacity 50) and the next Havok report gets EBUSY, so the physics step
     * never finishes and the main thread waits. NOTES.md fix 15.
     * GCM_NO_TITLE_RECYCLE=1: the ring-recycle rescue rewinds FromSoft's own
     * 32 KB ring (NOTES.md fix 9). v4 logged that recycle twice.
     * SPU_INTERP_UNLIFTED=1: MultiStream's ATRAC decoder is copied into LS at
     * run time and is not a lifted image. */
    setenv("SPURS_JC_EVENTS", "0", 1);
    setenv("GCM_NO_TITLE_RECYCLE", "1", 1);
    setenv("SPU_INTERP_UNLIFTED", "1", 1);
    nx2_log("[nx2] SPURS_JC_EVENTS=0 GCM_NO_TITLE_RECYCLE=1 SPU_INTERP_UNLIFTED=1\n");
    setenv("PS3_TITLE", "Demon's Souls NX2 (WIP)", 1);

    char elf[512];
    const char *path = find_game(elf, sizeof elf);
    if (!path) {
        nx2_log("[nx2] game data not found. Expected sdmc:/switch/demons-souls/game/PS3_GAME/USRDIR\n");
        nx2_log("[nx2] stopping before boot\n");
        while (appletMainLoop()) svcSleepThread(16000000ull);
        return 1;
    }
    nx2_log("[nx2] booting %s\n", path);
    char *av[] = {(char *)"demons_souls_nx2", (char *)path, NULL};
    int rc = ds_boot_main(2, av);
    nx2_log("[nx2] ds_boot_main returned %d\n", rc);
    while (appletMainLoop()) svcSleepThread(16000000ull);
    return rc;
}
