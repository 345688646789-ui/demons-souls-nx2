#pragma once
#include "SDL.h"
typedef struct SDL_version { uint8_t major, minor, patch; } SDL_version;
#define SDL_VERSION(x) do { (x)->major = 2; (x)->minor = 0; (x)->patch = 0; } while (0)
typedef struct SDL_SysWMinfo {
    SDL_version version;
    int subsystem;
    struct { struct { void *window; } android; } info;
} SDL_SysWMinfo;
#ifdef __cplusplus
extern "C" {
#endif
SDL_bool SDL_GetWindowWMInfo(SDL_Window *window, SDL_SysWMinfo *info);
#ifdef __cplusplus
}
#endif
