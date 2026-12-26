# libswitchinput

Controller input for Switch homebrew through one set of calls, built on libnx.
The Switch port of [libwiiinput](https://github.com/quatric/libwiiinput) and
[libwiiuinput](https://github.com/quatric/libwiiuinput): the same `INPUT_*`
names and the same `WPAD_BUTTON_*` button bits, so ported code keeps its input
handling.

- Handheld controls, Joy-Con pairs and single Joy-Con, Pro Controller and the
  GameCube controller adapter pads, folded into one button mask
- Touch screen, USB/Bluetooth keyboard (with key events and a keyboard-as-pad
  map) and USB mouse
- One pointer cursor driven by touch, mouse and optionally the left stick
- Every controller listed one by one with sticks, buttons and rumble
- Gyro/accelerometer strength with `INPUT_Gforce()`

Default layout: A = A, B = B, X = 2, Y = 1, D-pad = D-pad, + / R / ZR = PLUS,
- / L / ZL = MINUS. The Switch's HOME button belongs to the system and cannot be
read, so a click of either stick stands in for `WPAD_BUTTON_HOME` (as do the
keyboard's Esc and Home keys). `INPUT_Pointer()` exists for libwiiinput's API
and always returns false; touches come through `INPUT_Touch()`.

## Build

```sh
export DEVKITPRO=/opt/devkitpro
make            # lib/libswitchinput.a
make install    # into $DEVKITPRO/portlibs/switch
```

Link `-lswitchinput` ahead of `-lnx`.

## Use

```c
#include <input_switch.h>

INPUT_Init();
while (appletMainLoop()) {
    INPUT_Update();
    if (INPUT_ButtonsDown() & WPAD_BUTTON_A) select();
    float x, y;
    INPUT_Stick(INPUT_STICK_LEFT, &x, &y, NULL);
    if (INPUT_CursorActive()) { int cx, cy; INPUT_CursorPosition(&cx, &cy); }
}
INPUT_Shutdown();
```

See `include/input_switch.h` for the full API and `example/` for a controller
test program.

## Not tested on hardware yet

The library compiles and links with devkitA64; behaviour on a console or in
Ryujinx is untested. Battery level is not read (`battery` is always -1).


---

## Contact

- Email: quatricsoftware@gmail.com
- Discord: https://discord.gg/GDsUqK498S

---

More open-source projects from [quatric software](https://quatricsoftware.com/).
