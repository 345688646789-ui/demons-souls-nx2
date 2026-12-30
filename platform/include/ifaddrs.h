#pragma once
struct ifaddrs {
    struct ifaddrs *ifa_next;
    char *ifa_name;
    unsigned int ifa_flags;
    void *ifa_addr;
    void *ifa_netmask;
    void *ifa_dstaddr;
    void *ifa_data;
};
#ifdef __cplusplus
extern "C" {
#endif
static inline int getifaddrs(struct ifaddrs **ifap) { if (ifap) *ifap = 0; return -1; }
static inline void freeifaddrs(struct ifaddrs *ifa) { (void)ifa; }
#ifdef __cplusplus
}
#endif
