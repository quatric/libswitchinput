#ifndef INPUT_SWITCH_H
#define INPUT_SWITCH_H

/* libswitchinput: every Switch controller through one set of calls, the
 * Switch port of libwiiinput / libwiiuinput. Built on libnx.
 *
 * Buttons are folded into the same WPAD_BUTTON_* bit layout the Wii and Wii U
 * libraries use, so a port keeps its input code. The default layout:
 *   A = A, B = B, X = 2, Y = 1, D-pad = D-pad,
 *   + / R / ZR = PLUS, - / L / ZL = MINUS.
 * HOME belongs to the system on the Switch and cannot be read, so a click of
 * either stick stands in for it; the keyboard's Esc and Home keys map to it
 * too (INPUT_BUTTON_HOME). */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef WPAD_BUTTON_A
#define WPAD_BUTTON_2     0x0001
#define WPAD_BUTTON_1     0x0002
#define WPAD_BUTTON_B     0x0004
#define WPAD_BUTTON_A     0x0008
#define WPAD_BUTTON_MINUS 0x0010
#define WPAD_BUTTON_HOME  0x0080
#define WPAD_BUTTON_LEFT  0x0100
#define WPAD_BUTTON_RIGHT 0x0200
#define WPAD_BUTTON_DOWN  0x0400
#define WPAD_BUTTON_UP    0x0800
#define WPAD_BUTTON_PLUS  0x1000
#endif
#define INPUT_BUTTON_HOME WPAD_BUTTON_HOME /* a stick click, or Esc / Home on a keyboard */
#define INPUT_BUTTON_Z (1u << 28)          /* kept for libwiiinput; never set here */
#define INPUT_BUTTON_C (1u << 29)

#define INPUT_MOUSE_LEFT   (1 << 0)
#define INPUT_MOUSE_RIGHT  (1 << 1)
#define INPUT_MOUSE_MIDDLE (1 << 2)

#define INPUT_STICK_LEFT  0
#define INPUT_STICK_RIGHT 1

/* INPUT_InitEx() flags */
#define INPUT_INIT_NO_POINTER  (1u << 0) /* no touch screen cursor */
#define INPUT_INIT_NO_MOUSE    (1u << 1)
#define INPUT_INIT_NO_KEYBOARD (1u << 2)
#define INPUT_INIT_NO_PADS     (1u << 3) /* leave the controllers to the app */
#define INPUT_INIT_NO_MOTION   (1u << 4) /* no gyro / accelerometer */

/* Start everything: all controllers (handheld, Joy-Con pairs and singles,
 * Pro Controller, GameCube adapter pads), the touch screen, a USB or Bluetooth
 * keyboard and a USB mouse. Returns 0 on success. Safe to call twice. */
int32_t INPUT_Init(void);
int32_t INPUT_InitEx(uint32_t flags);
void INPUT_Shutdown(void);

/* Screen size used for touch and mouse bounds (default 1280x720). */
void INPUT_SetScreenSize(int width, int height);

/* Poll every device once. Call once per frame. */
void INPUT_Update(void);

/* ---- Controller buttons (WPAD_BUTTON_*) ---- */
uint32_t INPUT_PadsHeld(void);    /* controllers only */
uint32_t INPUT_PadsDown(void);
uint32_t INPUT_ButtonsHeld(void); /* controllers + keyboard map + touch button */
uint32_t INPUT_ButtonsDown(void);
uint32_t INPUT_ButtonsUp(void);

/* Name of the device that most recently produced input ("Handheld",
 * "Joy-Con", "Pro Controller", "GameCube", "Touch", "Keyboard", "Mouse"), or
 * "" if nothing has been used yet. */
const char *INPUT_Source(void);

/* ---- Analog sticks ----
 * x grows right, y grows up, range -1..1 (length clamped to 1, no deadzone).
 * The strongest stick across all connected controllers wins. Returns the
 * length; *src (optional) receives the device name. */
float INPUT_Stick(int which, float *x, float *y, const char **src);
float INPUT_StickRaw(int which, float *x, float *y, const char **src);

/* ---- Wii Remote pointer, kept for libwiiinput's API: there is none on the Switch ---- */
bool INPUT_Pointer(float *x, float *y);

/* ---- Motion ---- */
/* Largest acceleration magnitude (in g) over the controllers (0 if none). */
float INPUT_Gforce(void);

/* ---- Touch screen ---- */
bool INPUT_Touch(int *x, int *y);
/* Fold a touch into the button masks as `button` (e.g. WPAD_BUTTON_A). 0, the
 * default, leaves it out. */
void INPUT_SetTouchButton(uint32_t button);

/* ---- Pointer cursor: touch screen, USB mouse and optionally the left stick ---- */
#define INPUT_CURSOR_MOUSE (1u << 1)
#define INPUT_CURSOR_STICK (1u << 2) /* off by default */
#define INPUT_CURSOR_TOUCH (1u << 3)
void     INPUT_SetCursorMode(uint32_t modes);
uint32_t INPUT_GetCursorMode(void);
bool     INPUT_CursorActive(void);
void     INPUT_CursorPosition(int *x, int *y);
bool     INPUT_CursorMoved(void);

/* ---- Every controller, one by one ---- */
typedef enum {
    INPUT_DEV_HANDHELD = 0, /* the Switch's own controls */
    INPUT_DEV_JOYCON_PAIR,  /* two Joy-Con as one pad */
    INPUT_DEV_JOYCON_LEFT,  /* a single Joy-Con, held sideways */
    INPUT_DEV_JOYCON_RIGHT,
    INPUT_DEV_PRO,          /* Pro Controller and other full-key pads */
    INPUT_DEV_GAMECUBE      /* GameCube controller through the adapter */
} input_device_kind;

typedef struct {
    input_device_kind kind;
    int         port;     /* player slot, from 0 (handheld is slot 8) */
    const char *name;
    uint32_t    held;     /* folded WPAD_BUTTON_* */
    uint32_t    down;
    uint64_t    raw;      /* libnx's HidNpadButton_* bits */
    float       lx, ly, rx, ry; /* sticks, -1..1, y up */
    float       lt, rt;   /* analog triggers 0..1 (GameCube), else 0 or 1 */
    int         battery;  /* 0..100, -1 when unknown (always, for now) */
} input_device;

int  INPUT_DeviceCount(void);
bool INPUT_DeviceGet(int index, input_device *out);
/* Rumble the device at `index` in the current list until turned off. */
void INPUT_DeviceRumble(int index, bool on);

/* ---- Keyboard (USB HID usage codes, e.g. 0x28 = Enter) ---- */
bool INPUT_KeyboardConnected(void);
bool INPUT_KeyHeld(uint8_t keycode);
bool INPUT_KeyPressed(uint8_t keycode); /* since the last INPUT_Update() */
bool INPUT_KeyReleased(uint8_t keycode);

#define INPUT_MOD_SHIFT (1 << 0)
#define INPUT_MOD_CTRL  (1 << 1)
#define INPUT_MOD_ALT   (1 << 2)
#define INPUT_MOD_GUI   (1 << 3)
uint8_t INPUT_KeyModifiers(void);

typedef struct {
    uint8_t code; /* USB HID usage code */
    char    ch;   /* printable ASCII for the press (US layout), else 0 */
    uint8_t mods; /* INPUT_MOD_* held at the time of the press */
} input_key_event;
bool INPUT_KeyPop(input_key_event *ev);

/* Keyboard-as-controller mapping. The default: arrows = D-pad, Enter = A,
 * Backspace = B, X = 1, Y = 2, Delete = -, Esc/Home = HOME. */
void     INPUT_KeyboardMapClear(void);
void     INPUT_KeyboardMapSet(uint8_t keycode, uint32_t button);
uint32_t INPUT_KeyboardPadHeld(void);
uint32_t INPUT_KeyboardPadDown(void);

/* ---- Mouse ---- */
bool INPUT_MouseConnected(void);
void INPUT_MousePosition(int *x, int *y);
void INPUT_MouseSetPosition(int x, int y);
void INPUT_MouseSetSpeed(int multiplier);
void INPUT_MouseDelta(int *dx, int *dy, int *wheel);
uint32_t INPUT_MouseButtonsHeld(void); /* INPUT_MOUSE_* held */
uint32_t INPUT_MouseButtonsDown(void);

#ifdef __cplusplus
}
#endif

#endif
