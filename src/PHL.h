/* Platform interface, following the layout of the Hydra Castle Labyrinth port
 * (PHL = "Portable Homebrew Library"): code outside src/<platform>/ only uses
 * this header and never talks to the device directly.
 *
 * Unlike HCL, drawing itself is NOT per platform: it lives in gfx.c, so the PC
 * build produces the same pixels as the handheld. */
#ifndef PHL_H
#define PHL_H

#include <stdint.h>

#define SCREEN_W 640
#define SCREEN_H 480

typedef struct {
	int pressed, held, released;
} Button;

/* A = jump, B = attack; B/Start confirm and A cancels in menus (as in HCL). */
extern Button btnUp, btnDown, btnLeft, btnRight;
extern Button btnA, btnB, btnX, btnY, btnL, btnR;
extern Button btnStart, btnSelect;

int  PHL_Init(void);            /* 0 on success */
void PHL_Deinit(void);
int  PHL_MainLoop(void);        /* 0 once the program should quit */
void PHL_GameQuit(void);
void PHL_ScanInput(void);       /* SELECT+START quits at once */

/* The 640x480 RGB565 frame to draw into, and how to put it on screen. */
uint16_t *PHL_Framebuffer(void);
void PHL_Present(void);

/* Clocks in nanoseconds: wall, this thread's CPU, the whole process's CPU. */
int64_t PHL_Now(void);
int64_t PHL_ThreadCpu(void);
int64_t PHL_ProcessCpu(void);
void    PHL_SleepUntil(int64_t wall_ns);

#endif
