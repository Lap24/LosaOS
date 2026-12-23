#pragma once
#include "ui.h"
extern int wm_work_y, wm_work_h;
void wm_draw_all(void);
bool wm_mouse(int x, int y, int buttons, int ev);
void wm_key(int key, int mods);
void wm_tick(void);
void wm_reap(void);
int  wm_count(void);
Window *wm_at(int i);
bool wm_take_dirty(void);
void wm_cycle(void);
int  wm_snap_preview(int *x,int *y,int *w,int *h);   /* 0 = none */
bool wm_hit_any(int x,int y);
