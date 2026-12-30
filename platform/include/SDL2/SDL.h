#pragma once
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int SDL_bool;
typedef uint32_t Uint32;
typedef uint8_t Uint8;
typedef int32_t Sint32;
#define SDL_FALSE 0
#define SDL_TRUE 1

typedef struct SDL_Window SDL_Window;

#define SDL_INIT_AUDIO 0x00000010u
#define SDL_INIT_VIDEO 0x00000020u
#define SDL_INIT_GAMECONTROLLER 0x00002000u

#define SDL_WINDOW_FULLSCREEN_DESKTOP 0x00001001u
#define SDL_WINDOW_VULKAN 0x10000000u
#define SDL_WINDOW_SHOWN 0x00000004u
#define SDL_WINDOW_RESIZABLE 0x00000020u
#define SDL_WINDOW_INPUT_FOCUS 0x00000200u
#define SDL_WINDOWPOS_CENTERED 0x2FFF0000u

int SDL_InitSubSystem(uint32_t flags);
void SDL_QuitSubSystem(uint32_t flags);
uint32_t SDL_WasInit(uint32_t flags);
const char *SDL_GetError(void);
uint32_t SDL_GetTicks(void);
#define SDL_TICKS_PASSED(A, B) ((int32_t)((B) - (A)) <= 0)
void SDL_Delay(uint32_t ms);
int SDL_SetHint(const char *name, const char *value);
#define SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS "SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS"
#define SDL_HINT_JOYSTICK_MFI "SDL_JOYSTICK_MFI"

SDL_Window *SDL_CreateWindow(const char *title, int x, int y, int w, int h, uint32_t flags);
void SDL_DestroyWindow(SDL_Window *window);
void SDL_GetWindowSize(SDL_Window *window, int *w, int *h);
uint32_t SDL_GetWindowFlags(SDL_Window *window);
int SDL_SetWindowFullscreen(SDL_Window *window, uint32_t flags);
const char *SDL_GetCurrentVideoDriver(void);

typedef enum {
    SDL_CONTROLLER_BUTTON_A = 0,
    SDL_CONTROLLER_BUTTON_B,
    SDL_CONTROLLER_BUTTON_X,
    SDL_CONTROLLER_BUTTON_Y,
    SDL_CONTROLLER_BUTTON_BACK,
    SDL_CONTROLLER_BUTTON_GUIDE,
    SDL_CONTROLLER_BUTTON_START,
    SDL_CONTROLLER_BUTTON_LEFTSTICK,
    SDL_CONTROLLER_BUTTON_RIGHTSTICK,
    SDL_CONTROLLER_BUTTON_LEFTSHOULDER,
    SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
    SDL_CONTROLLER_BUTTON_DPAD_UP,
    SDL_CONTROLLER_BUTTON_DPAD_DOWN,
    SDL_CONTROLLER_BUTTON_DPAD_LEFT,
    SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
    SDL_CONTROLLER_BUTTON_MAX
} SDL_GameControllerButton;

typedef enum {
    SDL_CONTROLLER_AXIS_LEFTX = 0,
    SDL_CONTROLLER_AXIS_LEFTY,
    SDL_CONTROLLER_AXIS_RIGHTX,
    SDL_CONTROLLER_AXIS_RIGHTY,
    SDL_CONTROLLER_AXIS_TRIGGERLEFT,
    SDL_CONTROLLER_AXIS_TRIGGERRIGHT,
    SDL_CONTROLLER_AXIS_MAX
} SDL_GameControllerAxis;

typedef struct SDL_GameController SDL_GameController;
typedef int32_t SDL_JoystickID;
typedef struct { uint8_t data[16]; } SDL_JoystickGUID;

int SDL_NumJoysticks(void);
SDL_bool SDL_IsGameController(int index);
SDL_GameController *SDL_GameControllerOpen(int index);
void SDL_GameControllerClose(SDL_GameController *gc);
const char *SDL_GameControllerName(SDL_GameController *gc);
SDL_bool SDL_GameControllerGetAttached(SDL_GameController *gc);
uint8_t SDL_GameControllerGetButton(SDL_GameController *gc, SDL_GameControllerButton button);
int16_t SDL_GameControllerGetAxis(SDL_GameController *gc, SDL_GameControllerAxis axis);
void SDL_GameControllerUpdate(void);
SDL_bool SDL_GameControllerHasRumble(SDL_GameController *gc);
int SDL_GameControllerRumble(SDL_GameController *gc, uint16_t low, uint16_t high, uint32_t ms);
const char *SDL_JoystickNameForIndex(int index);
SDL_JoystickID SDL_JoystickGetDeviceInstanceID(int index);
SDL_JoystickGUID SDL_JoystickGetDeviceGUID(int index);

typedef uint16_t SDL_AudioFormat;
#define AUDIO_F32SYS 0x8120
typedef void (*SDL_AudioCallback)(void *userdata, uint8_t *stream, int len);
typedef struct SDL_AudioSpec {
    int freq;
    SDL_AudioFormat format;
    uint8_t channels;
    uint8_t silence;
    uint16_t samples;
    uint16_t padding;
    uint32_t size;
    SDL_AudioCallback callback;
    void *userdata;
} SDL_AudioSpec;
typedef uint32_t SDL_AudioDeviceID;
SDL_AudioDeviceID SDL_OpenAudioDevice(const char *device, int iscapture, const SDL_AudioSpec *desired, SDL_AudioSpec *obtained, int allowed_changes);
void SDL_CloseAudioDevice(SDL_AudioDeviceID dev);
void SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause_on);
int SDL_QueueAudio(SDL_AudioDeviceID dev, const void *data, uint32_t len);
uint32_t SDL_GetQueuedAudioSize(SDL_AudioDeviceID dev);
void SDL_ClearQueuedAudio(SDL_AudioDeviceID dev);
const char *SDL_GetCurrentAudioDriver(void);

typedef int SDL_Scancode;
#ifndef SDL_SCANCODE_0
#define SDL_SCANCODE_0 100
#endif
#ifndef SDL_SCANCODE_1
#define SDL_SCANCODE_1 101
#endif
#ifndef SDL_SCANCODE_A
#define SDL_SCANCODE_A 102
#endif
#ifndef SDL_SCANCODE_APOSTROPHE
#define SDL_SCANCODE_APOSTROPHE 103
#endif
#ifndef SDL_SCANCODE_BACKSLASH
#define SDL_SCANCODE_BACKSLASH 104
#endif
#ifndef SDL_SCANCODE_BACKSPACE
#define SDL_SCANCODE_BACKSPACE 105
#endif
#ifndef SDL_SCANCODE_COMMA
#define SDL_SCANCODE_COMMA 106
#endif
#ifndef SDL_SCANCODE_DELETE
#define SDL_SCANCODE_DELETE 107
#endif
#ifndef SDL_SCANCODE_DOWN
#define SDL_SCANCODE_DOWN 108
#endif
#ifndef SDL_SCANCODE_END
#define SDL_SCANCODE_END 109
#endif
#ifndef SDL_SCANCODE_EQUALS
#define SDL_SCANCODE_EQUALS 110
#endif
#ifndef SDL_SCANCODE_ESCAPE
#define SDL_SCANCODE_ESCAPE 111
#endif
#ifndef SDL_SCANCODE_F1
#define SDL_SCANCODE_F1 112
#endif
#ifndef SDL_SCANCODE_F10
#define SDL_SCANCODE_F10 113
#endif
#ifndef SDL_SCANCODE_F11
#define SDL_SCANCODE_F11 114
#endif
#ifndef SDL_SCANCODE_F12
#define SDL_SCANCODE_F12 115
#endif
#ifndef SDL_SCANCODE_F13
#define SDL_SCANCODE_F13 116
#endif
#ifndef SDL_SCANCODE_F14
#define SDL_SCANCODE_F14 117
#endif
#ifndef SDL_SCANCODE_F15
#define SDL_SCANCODE_F15 118
#endif
#ifndef SDL_SCANCODE_F16
#define SDL_SCANCODE_F16 119
#endif
#ifndef SDL_SCANCODE_F17
#define SDL_SCANCODE_F17 120
#endif
#ifndef SDL_SCANCODE_F18
#define SDL_SCANCODE_F18 121
#endif
#ifndef SDL_SCANCODE_F19
#define SDL_SCANCODE_F19 122
#endif
#ifndef SDL_SCANCODE_F2
#define SDL_SCANCODE_F2 123
#endif
#ifndef SDL_SCANCODE_F20
#define SDL_SCANCODE_F20 124
#endif
#ifndef SDL_SCANCODE_F3
#define SDL_SCANCODE_F3 125
#endif
#ifndef SDL_SCANCODE_F4
#define SDL_SCANCODE_F4 126
#endif
#ifndef SDL_SCANCODE_F5
#define SDL_SCANCODE_F5 127
#endif
#ifndef SDL_SCANCODE_F6
#define SDL_SCANCODE_F6 128
#endif
#ifndef SDL_SCANCODE_F7
#define SDL_SCANCODE_F7 129
#endif
#ifndef SDL_SCANCODE_F8
#define SDL_SCANCODE_F8 130
#endif
#ifndef SDL_SCANCODE_F9
#define SDL_SCANCODE_F9 131
#endif
#ifndef SDL_SCANCODE_GRAVE
#define SDL_SCANCODE_GRAVE 132
#endif
#ifndef SDL_SCANCODE_HOME
#define SDL_SCANCODE_HOME 133
#endif
#ifndef SDL_SCANCODE_INSERT
#define SDL_SCANCODE_INSERT 134
#endif
#ifndef SDL_SCANCODE_KP_0
#define SDL_SCANCODE_KP_0 135
#endif
#ifndef SDL_SCANCODE_KP_1
#define SDL_SCANCODE_KP_1 136
#endif
#ifndef SDL_SCANCODE_KP_2
#define SDL_SCANCODE_KP_2 137
#endif
#ifndef SDL_SCANCODE_KP_3
#define SDL_SCANCODE_KP_3 138
#endif
#ifndef SDL_SCANCODE_KP_4
#define SDL_SCANCODE_KP_4 139
#endif
#ifndef SDL_SCANCODE_KP_5
#define SDL_SCANCODE_KP_5 140
#endif
#ifndef SDL_SCANCODE_KP_6
#define SDL_SCANCODE_KP_6 141
#endif
#ifndef SDL_SCANCODE_KP_7
#define SDL_SCANCODE_KP_7 142
#endif
#ifndef SDL_SCANCODE_KP_8
#define SDL_SCANCODE_KP_8 143
#endif
#ifndef SDL_SCANCODE_KP_9
#define SDL_SCANCODE_KP_9 144
#endif
#ifndef SDL_SCANCODE_KP_DIVIDE
#define SDL_SCANCODE_KP_DIVIDE 145
#endif
#ifndef SDL_SCANCODE_KP_ENTER
#define SDL_SCANCODE_KP_ENTER 146
#endif
#ifndef SDL_SCANCODE_KP_EQUALS
#define SDL_SCANCODE_KP_EQUALS 147
#endif
#ifndef SDL_SCANCODE_KP_MINUS
#define SDL_SCANCODE_KP_MINUS 148
#endif
#ifndef SDL_SCANCODE_KP_MULTIPLY
#define SDL_SCANCODE_KP_MULTIPLY 149
#endif
#ifndef SDL_SCANCODE_KP_PERIOD
#define SDL_SCANCODE_KP_PERIOD 150
#endif
#ifndef SDL_SCANCODE_KP_PLUS
#define SDL_SCANCODE_KP_PLUS 151
#endif
#ifndef SDL_SCANCODE_LALT
#define SDL_SCANCODE_LALT 152
#endif
#ifndef SDL_SCANCODE_LCTRL
#define SDL_SCANCODE_LCTRL 153
#endif
#ifndef SDL_SCANCODE_LEFT
#define SDL_SCANCODE_LEFT 154
#endif
#ifndef SDL_SCANCODE_LEFTBRACKET
#define SDL_SCANCODE_LEFTBRACKET 155
#endif
#ifndef SDL_SCANCODE_LSHIFT
#define SDL_SCANCODE_LSHIFT 156
#endif
#ifndef SDL_SCANCODE_MINUS
#define SDL_SCANCODE_MINUS 157
#endif
#ifndef SDL_SCANCODE_NONUSBACKSLASH
#define SDL_SCANCODE_NONUSBACKSLASH 158
#endif
#ifndef SDL_SCANCODE_NONUSHASH
#define SDL_SCANCODE_NONUSHASH 159
#endif
#ifndef SDL_SCANCODE_NUMLOCKCLEAR
#define SDL_SCANCODE_NUMLOCKCLEAR 160
#endif
#ifndef SDL_SCANCODE_PAGEDOWN
#define SDL_SCANCODE_PAGEDOWN 161
#endif
#ifndef SDL_SCANCODE_PAGEUP
#define SDL_SCANCODE_PAGEUP 162
#endif
#ifndef SDL_SCANCODE_PERIOD
#define SDL_SCANCODE_PERIOD 163
#endif
#ifndef SDL_SCANCODE_RALT
#define SDL_SCANCODE_RALT 164
#endif
#ifndef SDL_SCANCODE_RCTRL
#define SDL_SCANCODE_RCTRL 165
#endif
#ifndef SDL_SCANCODE_RETURN
#define SDL_SCANCODE_RETURN 166
#endif
#ifndef SDL_SCANCODE_RIGHT
#define SDL_SCANCODE_RIGHT 167
#endif
#ifndef SDL_SCANCODE_RIGHTBRACKET
#define SDL_SCANCODE_RIGHTBRACKET 168
#endif
#ifndef SDL_SCANCODE_RSHIFT
#define SDL_SCANCODE_RSHIFT 169
#endif
#ifndef SDL_SCANCODE_SEMICOLON
#define SDL_SCANCODE_SEMICOLON 170
#endif
#ifndef SDL_SCANCODE_SLASH
#define SDL_SCANCODE_SLASH 171
#endif
#ifndef SDL_SCANCODE_SPACE
#define SDL_SCANCODE_SPACE 172
#endif
#ifndef SDL_SCANCODE_TAB
#define SDL_SCANCODE_TAB 173
#endif
#ifndef SDL_SCANCODE_UP
#define SDL_SCANCODE_UP 174
#endif
#ifndef SDL_SCANCODE_Z
#define SDL_SCANCODE_Z 175
#endif

typedef enum {
    SDL_FIRSTEVENT = 0,
    SDL_QUIT = 0x100,
    SDL_APP_WILLENTERBACKGROUND = 0x105,
    SDL_APP_DIDENTERFOREGROUND = 0x107,
    SDL_WINDOWEVENT = 0x200,
    SDL_KEYDOWN = 0x300,
    SDL_KEYUP,
    SDL_MOUSEMOTION = 0x400,
    SDL_MOUSEBUTTONDOWN,
    SDL_MOUSEBUTTONUP,
    SDL_MOUSEWHEEL,
    SDL_JOYAXISMOTION = 0x600,
    SDL_JOYDEVICEADDED = 0x605,
    SDL_JOYDEVICEREMOVED,
    SDL_CONTROLLERDEVICEADDED = 0x653,
    SDL_CONTROLLERDEVICEREMOVED
} SDL_EventType;

typedef struct SDL_Event {
    uint32_t type;
    uint32_t timestamp;
    struct { uint32_t type; uint32_t timestamp; uint32_t windowID; uint8_t event; uint8_t padding1; uint8_t padding2; uint8_t padding3; int32_t data1; int32_t data2; } window;
    struct { uint32_t type; uint32_t timestamp; uint32_t windowID; uint8_t state; uint8_t repeat; uint8_t padding2; uint8_t padding3; struct { int scancode; int sym; uint16_t mod; uint32_t unused; } keysym; } key;
    struct { uint32_t type; uint32_t timestamp; uint32_t windowID; uint32_t which; uint8_t button; uint8_t state; uint8_t clicks; uint8_t padding1; int32_t x; int32_t y; } button;
    struct { uint32_t type; uint32_t timestamp; uint32_t windowID; uint32_t which; uint32_t state; int32_t x; int32_t y; int32_t xrel; int32_t yrel; } motion;
    struct { uint32_t type; uint32_t timestamp; uint32_t windowID; uint32_t which; int32_t x; int32_t y; uint32_t direction; float preciseX; float preciseY; } wheel;
    uint8_t padding[56];
} SDL_Event;

typedef enum { SDL_ADDEVENT, SDL_PEEKEVENT, SDL_GETEVENT } SDL_eventaction;
int SDL_PollEvent(SDL_Event *event);
int SDL_PeepEvents(SDL_Event *events, int numevents, SDL_eventaction action, uint32_t minType, uint32_t maxType);
typedef int (*SDL_EventFilter)(void *userdata, SDL_Event *event);
void SDL_AddEventWatch(SDL_EventFilter filter, void *userdata);
void SDL_DelEventWatch(SDL_EventFilter filter, void *userdata);

int SDL_SetRelativeMouseMode(SDL_bool enabled);
uint32_t SDL_GetMouseState(int *x, int *y);
void SDL_WarpMouseInWindow(SDL_Window *window, int x, int y);
#define SDL_BUTTON_LEFT 1
#define SDL_BUTTON_MIDDLE 2
#define SDL_BUTTON_RIGHT 3
#define SDL_MOUSEWHEEL_FLIPPED 1

#ifdef __cplusplus
}
#endif
#ifndef SDL_WINDOWEVENT_FOCUS_GAINED
#define SDL_WINDOWEVENT_FOCUS_GAINED 12
#define SDL_WINDOWEVENT_FOCUS_LOST 13
#define SDL_WINDOWEVENT_LEAVE 11
#endif
#ifndef KMOD_ALT
#define KMOD_ALT 0x0300
#endif
