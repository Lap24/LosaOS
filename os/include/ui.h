/* Losa OS - graphics toolkit + window manager + desktop API (desktop/) */
#pragma once
#include "losa.h"
#include "drivers.h"

typedef uint32_t Color;
#define RGB(r,g,b) ((Color)(((r)<<16)|((g)<<8)|(b)))
#define CW 8      /* text cell width  */
#define CH 16     /* text cell height */

extern int gfx_w, gfx_h;
void gfx_init(void); void gfx_present(void);
void gfx_clip(int x, int y, int w, int h); void gfx_noclip(void);
void gfx_pixel(int x, int y, Color c);
void gfx_rect(int x, int y, int w, int h, Color c);
void gfx_rect_a(int x, int y, int w, int h, Color c, int alpha);         /* alpha 0..255 */
void gfx_frame(int x, int y, int w, int h, Color c);
void gfx_rrect(int x, int y, int w, int h, int r, Color c);
void gfx_rrect_ex(int x, int y, int w, int h, int rtop, int rbot, Color c);
void gfx_rrect_a(int x, int y, int w, int h, int r, Color c, int alpha);
void gfx_circle(int cx, int cy, int r, Color c);
void gfx_line(int x0, int y0, int x1, int y1, int thick, Color c);
void gfx_gradient(int x, int y, int w, int h, Color top, Color bot);
void gfx_shadow(int x, int y, int w, int h);
void gfx_char(int x, int y, char ch, Color c);
void gfx_pixel_a(int x, int y, Color c, int alpha);
void gfx_text(int x, int y, const char *s, Color c);          /* proportional UI font (TrueType) */
void gfx_text_bold(int x, int y, const char *s, Color c);
void gfx_text_small(int x, int y, const char *s, Color c);
void gfx_text_big(int x, int y, const char *s, Color c);      /* 30px bold */
void gfx_text_head(int x, int y, const char *s, Color c);     /* 20px bold */
void gfx_mono(int x, int y, const char *s, Color c);          /* fixed 8x16 bitmap font (terminal, editor) */
int  gfx_mono_w(const char *s);
int  gfx_text_bold_w(const char *s); int gfx_text_big_w(const char *s); int gfx_text_head_w(const char *s); int gfx_text_small_w(const char *s);
enum { FONT_REG, FONT_SMALL, FONT_BOLD, FONT_BIG, FONT_HEAD, FONT_HUGE, FONT_COUNT };
void gfx_text_huge(int x, int y, const char *s, Color c); int gfx_text_huge_w(const char *s);   /* 72px bold */
bool gfx_save_screenshot(char *path_out, size_t n);
void gfx_blit(int x, int y, int w, int h, const uint32_t *px);   /* fast opaque copy (clipped) */
int isin(int deg); int icos(int deg);                           /* integer sine/cosine, result * 1000 */
void ttf_init(void); bool ttf_ready(void);
int ttf_text_w(int font,const char *s); int ttf_line_h(int font); void ttf_text(int font,int x,int y,const char *s,Color c);
void gfx_text_center(int x, int y, int w, const char *s, Color c);
int  gfx_text_w(const char *s);
Color gfx_blend(Color a, Color b, int alpha256);
void gfx_panic(const char *msg);                              /* draws on hw fb */
void gfx_icon(const char *id, int x, int y, int size);        /* builtin ids or "app:<Name>" */
void gfx_wallpaper_render(void); void gfx_wallpaper_draw(void);
static inline bool in_rect(int px, int py, int x, int y, int w, int h){ return px>=x && py>=y && px<x+w && py<y+h; }

/* theme + user settings */
typedef struct { Color desk_top, desk_bot, accent, accent_dark, win_bg, win_text, panel, panel_text, button, button_hot, field, border, bar, muted, sel; } Theme;
typedef struct { int preset, accent, dark, wallpaper, taskbar_top, clock24, show_icons, widget; } Settings;
extern Theme theme; extern Settings g_set;
enum { THEME_COUNT = 4, ACCENT_COUNT = 8, WALL_COUNT = 5 };
extern const char *theme_names[]; extern const char *accent_names[]; extern const char *wall_names[]; extern const Color accent_palette[];
void theme_set(int preset);        /* choose a preset (resets the accent) */
void theme_apply(void);            /* recompute theme from g_set */
void settings_load(void); void settings_save(void);

/* widgets */
bool ui_button(int x, int y, int w, int h, const char *label, int mx, int my);
void ui_checkbox(int x, int y, bool on, const char *label);
void ui_field(int x, int y, int w, const char *text, bool focus);

/* window manager */
enum { MOUSE_DOWN = 1, MOUSE_UP, MOUSE_MOVE };
typedef struct Window Window;
struct Window {
    int x, y, w, h;
    int rx, ry, rw, rh;
    char title[48]; char icon[24];
    bool minimized, maximized, fixed, alive;
    void (*draw)(Window *, int cx, int cy, int cw, int ch);
    void (*on_key)(Window *, int key, int mods);
    void (*on_mouse)(Window *, int lx, int ly, int buttons, int ev);
    void (*on_tick)(Window *);
    void (*on_close)(Window *);
    void *data;
};
#define TITLE_H 28
Window *wm_create(const char *title, int w, int h);
Window *wm_create_i(const char *icon, const char *title, int w, int h);
void    wm_close(Window *w);
void    wm_focus(Window *w);
void    wm_dirty(void);
Window *wm_focused(void);
void    wm_msgbox(const char *title, const char *text);
void    wm_toast(const char *text);                                         /* small notification */
void    wm_prompt(const char *title, const char *label, const char *initial, void (*cb)(const char *text, void *ctx), void *ctx);

/* desktop + apps */
void desktop_run(bool install_mode) __attribute__((noreturn));
void app_launch(const char *id);     /* terminal notepad files store calc snake about online settings, or "las:/apps/x.las" */
Window *app_terminal(void);
Window *app_notepad(const char *path);
Window *app_files(void);
Window *app_store(void);
Window *app_calc(void);
Window *app_snake(void);
Window *app_about(void);
Window *app_online(void);
Window *app_settings(void);
Window *app_taskmgr(void);
Window *app_clock(void);
Window *app_viewer(const char *path);
Window *app_installer(void);
Window *app_script(const char *path);            /* LosaScript (.las) apps */
bool    las_meta(const char *path, char *name, size_t nsz);   /* reads "# name:" header */
