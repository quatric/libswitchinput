/* Controller test: lists every controller and the folded buttons. + and - together quit. */
#include <stdio.h>
#include <switch.h>
#include <input_switch.h>

int main(void)
{
    consoleInit(NULL);
    INPUT_Init();
    while (appletMainLoop()) {
        INPUT_Update();
        uint32_t h = INPUT_ButtonsHeld();
        if ((h & WPAD_BUTTON_PLUS) && (h & WPAD_BUTTON_MINUS)) break;
        printf("\x1b[2J\x1b[1;1Hlibswitchinput test  (+ and - to quit)\n\nsource: %s\nbuttons: %04x\n\n",
               INPUT_Source(), h);
        for (int i = 0; i < INPUT_DeviceCount(); i++) {
            input_device d;
            if (!INPUT_DeviceGet(i, &d)) continue;
            printf("%d: %-14s slot %d held %04x L(%5.2f,%5.2f) R(%5.2f,%5.2f)\n", i, d.name, d.port, d.held, d.lx, d.ly,
                   d.rx, d.ry);
        }
        int x, y;
        if (INPUT_CursorActive()) {
            INPUT_CursorPosition(&x, &y);
            printf("\ncursor %d,%d\n", x, y);
        }
        printf("gforce %.2f\n", INPUT_Gforce());
        consoleUpdate(NULL);
    }
    INPUT_Shutdown();
    consoleExit(NULL);
    return 0;
}
