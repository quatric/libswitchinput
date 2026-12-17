/* libswitchinput: see include/input_switch.h. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <switch.h>
#include "input_switch.h"

#define SLOTS    9 /* players 1-8 and handheld */
#define HANDHELD 8
#define KEYQ     32
#define MOVE_PX  4

static bool inited;
static uint32_t flags_;
static int scr_w = 1280, scr_h = 720;

static PadState pads[SLOTS];
static uint32_t pad_held, pad_down, held, down, up_, prev_held;
static const char *source_ = "";

/* ── Button folding ──────────────────────────────────────────────────────── */

static uint32_t fold(u64 b)
{
    uint32_t r = 0;
    if (b & (HidNpadButton_StickL | HidNpadButton_StickR)) r |= WPAD_BUTTON_HOME; /* the real HOME is the system's */
    if (b & HidNpadButton_A) r |= WPAD_BUTTON_A;
    if (b & HidNpadButton_B) r |= WPAD_BUTTON_B;
    if (b & HidNpadButton_X) r |= WPAD_BUTTON_2;
    if (b & HidNpadButton_Y) r |= WPAD_BUTTON_1;
    if (b & (HidNpadButton_Plus | HidNpadButton_R | HidNpadButton_ZR)) r |= WPAD_BUTTON_PLUS;
    if (b & (HidNpadButton_Minus | HidNpadButton_L | HidNpadButton_ZL)) r |= WPAD_BUTTON_MINUS;
    if (b & HidNpadButton_Up) r |= WPAD_BUTTON_UP;
    if (b & HidNpadButton_Down) r |= WPAD_BUTTON_DOWN;
    if (b & HidNpadButton_Left) r |= WPAD_BUTTON_LEFT;
    if (b & HidNpadButton_Right) r |= WPAD_BUTTON_RIGHT;
    return r;
}

static input_device_kind kind_of(u32 style, const char **name)
{
    if (style & HidNpadStyleTag_NpadHandheld) {
        *name = "Handheld";
        return INPUT_DEV_HANDHELD;
    }
    if (style & HidNpadStyleTag_NpadJoyDual) {
        *name = "Joy-Con";
        return INPUT_DEV_JOYCON_PAIR;
    }
    if (style & HidNpadStyleTag_NpadJoyLeft) {
        *name = "Joy-Con";
        return INPUT_DEV_JOYCON_LEFT;
    }
    if (style & HidNpadStyleTag_NpadJoyRight) {
        *name = "Joy-Con";
        return INPUT_DEV_JOYCON_RIGHT;
    }
    if (style & HidNpadStyleTag_NpadGc) {
        *name = "GameCube";
        return INPUT_DEV_GAMECUBE;
    }
    *name = "Pro Controller";
    return INPUT_DEV_PRO;
}

/* ── Touch, mouse, keyboard state ────────────────────────────────────────── */

static bool touching, touch_active;
static int touch_x, touch_y;
static uint32_t touch_button;

static int mouse_x, mouse_y, mouse_dx, mouse_dy, mouse_wheel, mouse_speed = 1;
static uint32_t mouse_btn, mouse_btn_down;
static bool mouse_on;

static u64 keys_cur[4], keys_old[4];
static u32 kmods;
static bool kbd_on;
static input_key_event kq[KEYQ];
static int kq_head, kq_tail;
static uint32_t kmap_cur, kmap_down, kmap_prev;

typedef struct {
    uint8_t code;
    uint32_t button;
} kmap_t;
#define KMAP_MAX 32
static kmap_t kmap[KMAP_MAX];
static int kmap_n;

static uint32_t cursor_modes = INPUT_CURSOR_MOUSE | INPUT_CURSOR_TOUCH;
static bool cursor_active, cursor_moved;
static int cur_x, cur_y, last_cx, last_cy;

static HidSixAxisSensorHandle sixaxis[1 + 1 + 2 + 1];
static int sixaxis_n;

static void key_default_map(void)
{
    kmap_n = 0;
    INPUT_KeyboardMapSet(0x52, WPAD_BUTTON_UP);
    INPUT_KeyboardMapSet(0x51, WPAD_BUTTON_DOWN);
    INPUT_KeyboardMapSet(0x50, WPAD_BUTTON_LEFT);
    INPUT_KeyboardMapSet(0x4F, WPAD_BUTTON_RIGHT);
    INPUT_KeyboardMapSet(0x28, WPAD_BUTTON_A);
    INPUT_KeyboardMapSet(0x2A, WPAD_BUTTON_B);
    INPUT_KeyboardMapSet(0x1B, WPAD_BUTTON_1);     /* X */
    INPUT_KeyboardMapSet(0x1C, WPAD_BUTTON_2);     /* Y */
    INPUT_KeyboardMapSet(0x4C, WPAD_BUTTON_MINUS); /* Delete */
    INPUT_KeyboardMapSet(0x29, WPAD_BUTTON_HOME);  /* Esc */
    INPUT_KeyboardMapSet(0x4A, WPAD_BUTTON_HOME);  /* Home */
}

int32_t INPUT_InitEx(uint32_t flags)
{
    if (inited) return 0;
    flags_ = flags;
    if (!(flags & INPUT_INIT_NO_PADS)) {
        padConfigureInput(8, HidNpadStyleSet_NpadStandard | HidNpadStyleTag_NpadGc);
        for (int i = 0; i < SLOTS; i++)
            padInitializeWithMask(&pads[i],
                                  BITL(i < HANDHELD ? (int)HidNpadIdType_No1 + i : (int)HidNpadIdType_Handheld));
    }
    if (!(flags & INPUT_INIT_NO_POINTER)) hidInitializeTouchScreen();
    if (!(flags & INPUT_INIT_NO_MOUSE)) hidInitializeMouse();
    if (!(flags & INPUT_INIT_NO_KEYBOARD)) hidInitializeKeyboard();
    hidPermitVibration(true);
    if (!(flags & INPUT_INIT_NO_MOTION)) {
        HidSixAxisSensorHandle h[2];
        if (R_SUCCEEDED(hidGetSixAxisSensorHandles(h, 1, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld)))
            sixaxis[sixaxis_n++] = h[0];
        if (R_SUCCEEDED(hidGetSixAxisSensorHandles(h, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey)))
            sixaxis[sixaxis_n++] = h[0];
        if (R_SUCCEEDED(hidGetSixAxisSensorHandles(h, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual))) {
            sixaxis[sixaxis_n++] = h[0];
            sixaxis[sixaxis_n++] = h[1];
        }
        for (int i = 0; i < sixaxis_n; i++)
            hidStartSixAxisSensor(sixaxis[i]);
    }
    key_default_map();
    mouse_x = scr_w / 2;
    mouse_y = scr_h / 2;
    cur_x = mouse_x;
    cur_y = mouse_y;
    inited = true;
    return 0;
}

int32_t INPUT_Init(void)
{
    return INPUT_InitEx(0);
}

void INPUT_Shutdown(void)
{
    if (!inited) return;
    for (int i = 0; i < INPUT_DeviceCount(); i++)
        INPUT_DeviceRumble(i, false);
    for (int i = 0; i < sixaxis_n; i++)
        hidStopSixAxisSensor(sixaxis[i]);
    sixaxis_n = 0;
    inited = false;
}

void INPUT_SetScreenSize(int w, int h)
{
    if (w > 0) scr_w = w;
    if (h > 0) scr_h = h;
}

/* ── Keyboard helpers ────────────────────────────────────────────────────── */

static bool bit(const u64 *k, uint8_t code)
{
    return (k[code >> 6] >> (code & 63)) & 1;
}

static char to_ascii(uint8_t code, bool shift)
{
    static const char digits[] = ")!@#$%^&*(";
    static const char sym[] = "\n\x1b\b\t -=[]\\#;'`,./"; /* 0x28..0x38 */
    static const char symS[] = "\n\x1b\b\t _+{}|~:\"~<>?";
    if (code >= 0x04 && code <= 0x1D) return (char)((shift ? 'A' : 'a') + code - 4);
    if (code >= 0x1E && code <= 0x27)
        return code == 0x27 ? (shift ? ')' : '0') : (shift ? digits[code - 0x1D] : (char)('1' + code - 0x1E));
    if (code >= 0x28 && code <= 0x38) return (shift ? symS : sym)[code - 0x28];
    return 0;
}

/* ── Update ──────────────────────────────────────────────────────────────── */

static float stick_len(int which, float *ox, float *oy, const char **src, bool clamp)
{
    float bx = 0, by = 0, bl = 0;
    const char *bn = "";
    for (int i = 0; i < SLOTS; i++) {
        if (!padIsConnected(&pads[i])) continue;
        HidAnalogStickState s = padGetStickPos(&pads[i], which);
        float x = s.x / 32767.0f, y = s.y / 32767.0f, l = sqrtf(x * x + y * y);
        if (l > bl) {
            bl = l;
            bx = x;
            by = y;
            kind_of(padGetStyleSet(&pads[i]), &bn);
        }
    }
    if (clamp && bl > 1.0f) {
        bx /= bl;
        by /= bl;
        bl = 1.0f;
    }
    if (ox) *ox = bx;
    if (oy) *oy = by;
    if (src) *src = bn;
    return bl;
}

float INPUT_Stick(int which, float *x, float *y, const char **src)
{
    return stick_len(which, x, y, src, true);
}
float INPUT_StickRaw(int which, float *x, float *y, const char **src)
{
    return stick_len(which, x, y, src, false);
}

void INPUT_Update(void)
{
    if (!inited) return;
    uint32_t ph = 0;
    if (!(flags_ & INPUT_INIT_NO_PADS)) {
        for (int i = 0; i < SLOTS; i++) {
            padUpdate(&pads[i]);
            if (!padIsConnected(&pads[i])) continue;
            u64 b = padGetButtons(&pads[i]);
            ph |= fold(b);
            if (padGetButtonsDown(&pads[i])) {
                const char *n;
                kind_of(padGetStyleSet(&pads[i]), &n);
                source_ = n;
            }
        }
    }
    uint32_t pd = ph & ~(pad_held);
    pad_held = ph;
    pad_down = pd;

    /* touch */
    touching = false;
    if (!(flags_ & INPUT_INIT_NO_POINTER)) {
        HidTouchScreenState ts = {0};
        if (hidGetTouchScreenStates(&ts, 1) && ts.count > 0) {
            touching = true;
            touch_x = (int)(ts.touches[0].x * scr_w / 1280.0f);
            touch_y = (int)(ts.touches[0].y * scr_h / 720.0f);
            source_ = "Touch";
        }
    }

    /* mouse */
    mouse_dx = mouse_dy = mouse_wheel = 0;
    uint32_t mb_prev = mouse_btn;
    if (!(flags_ & INPUT_INIT_NO_MOUSE)) {
        HidMouseState ms = {0};
        static u64 last_ts;
        if (hidGetMouseStates(&ms, 1) && ms.sampling_number != last_ts) {
            last_ts = ms.sampling_number;
            mouse_on = true;
            mouse_dx = ms.delta_x * mouse_speed;
            mouse_dy = ms.delta_y * mouse_speed;
            mouse_wheel = ms.wheel_delta_y;
            mouse_x += mouse_dx;
            mouse_y += mouse_dy;
            if (mouse_x < 0) mouse_x = 0;
            if (mouse_y < 0) mouse_y = 0;
            if (mouse_x >= scr_w) mouse_x = scr_w - 1;
            if (mouse_y >= scr_h) mouse_y = scr_h - 1;
            mouse_btn = 0;
            if (ms.buttons & HidMouseButton_Left) mouse_btn |= INPUT_MOUSE_LEFT;
            if (ms.buttons & HidMouseButton_Right) mouse_btn |= INPUT_MOUSE_RIGHT;
            if (ms.buttons & HidMouseButton_Middle) mouse_btn |= INPUT_MOUSE_MIDDLE;
            if (mouse_dx || mouse_dy || mouse_btn) source_ = "Mouse";
        }
    }
    mouse_btn_down = mouse_btn & ~mb_prev;

    /* keyboard */
    memcpy(keys_old, keys_cur, sizeof keys_cur);
    if (!(flags_ & INPUT_INIT_NO_KEYBOARD)) {
        HidKeyboardState ks;
        if (hidGetKeyboardStates(&ks, 1)) {
            memcpy(keys_cur, ks.keys, sizeof keys_cur);
            kmods = 0;
            if (ks.modifiers & HidKeyboardModifier_Shift) kmods |= INPUT_MOD_SHIFT;
            if (ks.modifiers & HidKeyboardModifier_Control) kmods |= INPUT_MOD_CTRL;
            if (ks.modifiers & (HidKeyboardModifier_LeftAlt | HidKeyboardModifier_RightAlt)) kmods |= INPUT_MOD_ALT;
            if (ks.modifiers & HidKeyboardModifier_Gui) kmods |= INPUT_MOD_GUI;
            for (int c = 4; c < 232; c++)
                if (bit(keys_cur, c) && !bit(keys_old, c)) {
                    kbd_on = true;
                    source_ = "Keyboard";
                    if (c >= 224) continue; /* modifier keys alone */
                    input_key_event ev = {(uint8_t)c, to_ascii((uint8_t)c, kmods & INPUT_MOD_SHIFT), (uint8_t)kmods};
                    int n = (kq_tail + 1) % KEYQ;
                    if (n != kq_head) {
                        kq[kq_tail] = ev;
                        kq_tail = n;
                    }
                }
        }
    }
    kmap_cur = 0;
    for (int i = 0; i < kmap_n; i++)
        if (bit(keys_cur, kmap[i].code)) kmap_cur |= kmap[i].button;
    kmap_down = kmap_cur & ~kmap_prev;
    kmap_prev = kmap_cur;

    held = pad_held | kmap_cur | (touching ? touch_button : 0);
    down = held & ~prev_held;
    up_ = prev_held & ~held;
    prev_held = held;

    /* cursor */
    cursor_moved = false;
    int nx = cur_x, ny = cur_y;
    bool act = false;
    if ((cursor_modes & INPUT_CURSOR_TOUCH) && touching) {
        nx = touch_x;
        ny = touch_y;
        act = true;
    } else if ((cursor_modes & INPUT_CURSOR_MOUSE) && mouse_on) {
        nx = mouse_x;
        ny = mouse_y;
        act = true;
    } else if (cursor_modes & INPUT_CURSOR_STICK) {
        float x, y;
        if (INPUT_Stick(INPUT_STICK_LEFT, &x, &y, NULL) > 0.2f) {
            nx = cur_x + (int)(x * 12);
            ny = cur_y - (int)(y * 12);
            nx = nx < 0 ? 0 : nx >= scr_w ? scr_w - 1 : nx;
            ny = ny < 0 ? 0 : ny >= scr_h ? scr_h - 1 : ny;
            act = true;
        }
    }
    if (act) {
        cursor_active = true;
        cur_x = nx;
        cur_y = ny;
        if (abs(cur_x - last_cx) > MOVE_PX || abs(cur_y - last_cy) > MOVE_PX) {
            cursor_moved = true;
            last_cx = cur_x;
            last_cy = cur_y;
        }
    }
    touch_active = touching;
}

uint32_t INPUT_PadsHeld(void)
{
    return pad_held;
}
uint32_t INPUT_PadsDown(void)
{
    return pad_down;
}
uint32_t INPUT_ButtonsHeld(void)
{
    return held;
}
uint32_t INPUT_ButtonsDown(void)
{
    return down;
}
uint32_t INPUT_ButtonsUp(void)
{
    return up_;
}
const char *INPUT_Source(void)
{
    return source_;
}

bool INPUT_Pointer(float *x, float *y)
{
    (void)x;
    (void)y;
    return false;
}

float INPUT_Gforce(void)
{
    float best = 0;
    for (int i = 0; i < sixaxis_n; i++) {
        HidSixAxisSensorState st;
        if (!hidGetSixAxisSensorStates(sixaxis[i], &st, 1)) continue;
        float a = sqrtf(st.acceleration.x * st.acceleration.x + st.acceleration.y * st.acceleration.y +
                        st.acceleration.z * st.acceleration.z);
        if (a > best) best = a;
    }
    return best;
}

bool INPUT_Touch(int *x, int *y)
{
    if (!touch_active) return false;
    if (x) *x = touch_x;
    if (y) *y = touch_y;
    return true;
}
void INPUT_SetTouchButton(uint32_t b)
{
    touch_button = b;
}

void INPUT_SetCursorMode(uint32_t m)
{
    cursor_modes = m;
    cursor_active = cursor_active && m;
}
uint32_t INPUT_GetCursorMode(void)
{
    return cursor_modes;
}
bool INPUT_CursorActive(void)
{
    return cursor_active && cursor_modes;
}
void INPUT_CursorPosition(int *x, int *y)
{
    if (x) *x = cur_x;
    if (y) *y = cur_y;
}
bool INPUT_CursorMoved(void)
{
    return cursor_moved;
}

/* ── Devices ─────────────────────────────────────────────────────────────── */

static int dev_slot(int index)
{
    int n = 0;
    for (int i = 0; i < SLOTS; i++)
        if (padIsConnected(&pads[i]) && n++ == index) return i;
    return -1;
}

int INPUT_DeviceCount(void)
{
    if (!inited || (flags_ & INPUT_INIT_NO_PADS)) return 0;
    int n = 0;
    for (int i = 0; i < SLOTS; i++)
        n += padIsConnected(&pads[i]);
    return n;
}

bool INPUT_DeviceGet(int index, input_device *out)
{
    int s = dev_slot(index);
    if (s < 0 || !out) return false;
    PadState *p = &pads[s];
    memset(out, 0, sizeof *out);
    out->kind = kind_of(padGetStyleSet(p), &out->name);
    out->port = s;
    out->raw = padGetButtons(p);
    out->held = fold(out->raw);
    out->down = fold(padGetButtonsDown(p));
    HidAnalogStickState l = padGetStickPos(p, 0), r = padGetStickPos(p, 1);
    out->lx = l.x / 32767.0f;
    out->ly = l.y / 32767.0f;
    out->rx = r.x / 32767.0f;
    out->ry = r.y / 32767.0f;
    out->lt = (out->raw & (HidNpadButton_L | HidNpadButton_ZL)) ? 1.0f : 0.0f;
    out->rt = (out->raw & (HidNpadButton_R | HidNpadButton_ZR)) ? 1.0f : 0.0f;
    out->battery = -1;
    return true;
}

void INPUT_DeviceRumble(int index, bool on)
{
    int s = dev_slot(index);
    if (s < 0) return;
    u32 style = padGetStyleSet(&pads[s]);
    HidNpadIdType id = s < HANDHELD ? (HidNpadIdType)(HidNpadIdType_No1 + s) : HidNpadIdType_Handheld;
    HidNpadStyleTag tag;
    int n = 1;
    if (style & HidNpadStyleTag_NpadHandheld)
        tag = HidNpadStyleTag_NpadHandheld;
    else if (style & HidNpadStyleTag_NpadJoyDual) {
        tag = HidNpadStyleTag_NpadJoyDual;
        n = 2;
    } else if (style & HidNpadStyleTag_NpadJoyLeft)
        tag = HidNpadStyleTag_NpadJoyLeft;
    else if (style & HidNpadStyleTag_NpadJoyRight)
        tag = HidNpadStyleTag_NpadJoyRight;
    else if (style & HidNpadStyleTag_NpadGc)
        tag = HidNpadStyleTag_NpadGc;
    else
        tag = HidNpadStyleTag_NpadFullKey;
    HidVibrationDeviceHandle h[2];
    if (R_FAILED(hidInitializeVibrationDevices(h, n, id, tag))) return;
    if (tag == HidNpadStyleTag_NpadGc) {
        hidSendVibrationGcErmCommand(h[0], on ? HidVibrationGcErmCommand_Start : HidVibrationGcErmCommand_Stop);
        return;
    }
    HidVibrationValue v = {
        .amp_low = on ? 0.6f : 0.0f, .freq_low = 160.0f, .amp_high = on ? 0.6f : 0.0f, .freq_high = 320.0f};
    for (int i = 0; i < n; i++)
        hidSendVibrationValue(h[i], &v);
}

/* ── Keyboard / mouse accessors ──────────────────────────────────────────── */

bool INPUT_KeyboardConnected(void)
{
    return kbd_on;
}
bool INPUT_KeyHeld(uint8_t c)
{
    return bit(keys_cur, c);
}
bool INPUT_KeyPressed(uint8_t c)
{
    return bit(keys_cur, c) && !bit(keys_old, c);
}
bool INPUT_KeyReleased(uint8_t c)
{
    return !bit(keys_cur, c) && bit(keys_old, c);
}
uint8_t INPUT_KeyModifiers(void)
{
    return (uint8_t)kmods;
}

bool INPUT_KeyPop(input_key_event *ev)
{
    if (kq_head == kq_tail) return false;
    *ev = kq[kq_head];
    kq_head = (kq_head + 1) % KEYQ;
    return true;
}

void INPUT_KeyboardMapClear(void)
{
    kmap_n = 0;
}
void INPUT_KeyboardMapSet(uint8_t code, uint32_t button)
{
    for (int i = 0; i < kmap_n; i++)
        if (kmap[i].code == code) {
            kmap[i].button = button;
            return;
        }
    if (kmap_n < KMAP_MAX) kmap[kmap_n++] = (kmap_t){code, button};
}
uint32_t INPUT_KeyboardPadHeld(void)
{
    return kmap_cur;
}
uint32_t INPUT_KeyboardPadDown(void)
{
    return kmap_down;
}

bool INPUT_MouseConnected(void)
{
    return mouse_on;
}
void INPUT_MousePosition(int *x, int *y)
{
    if (x) *x = mouse_x;
    if (y) *y = mouse_y;
}
void INPUT_MouseSetPosition(int x, int y)
{
    mouse_x = x < 0 ? 0 : x >= scr_w ? scr_w - 1 : x;
    mouse_y = y < 0 ? 0 : y >= scr_h ? scr_h - 1 : y;
}
void INPUT_MouseSetSpeed(int m)
{
    mouse_speed = m > 0 ? m : 1;
}
void INPUT_MouseDelta(int *dx, int *dy, int *w)
{
    if (dx) *dx = mouse_dx;
    if (dy) *dy = mouse_dy;
    if (w) *w = mouse_wheel;
}
uint32_t INPUT_MouseButtonsHeld(void)
{
    return mouse_btn;
}
uint32_t INPUT_MouseButtonsDown(void)
{
    return mouse_btn_down;
}
