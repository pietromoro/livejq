/* livejq - the application core: events in, a rendered grid out. */
#ifndef LIVEJQ_APP_H
#define LIVEJQ_APP_H

#include <jv.h>

#include "defines.h"
#include "grid.h"

/* keys that are not text sit above the unicode range. */
enum {
  APP_KEY_BACKSPACE = 0x110000,
  APP_KEY_BACKTAB,
  APP_KEY_UP,
  APP_KEY_DOWN,
  APP_KEY_LEFT,
  APP_KEY_RIGHT,
  APP_KEY_PAGE_UP,
  APP_KEY_PAGE_DOWN,
  APP_KEY_HOME,
  APP_KEY_END,
  APP_KEY_ENTER,
  APP_KEY_DELETE,
  APP_KEY_WORD_LEFT,
  APP_KEY_WORD_RIGHT,
  APP_KEY_WORD_BACKSPACE,
  APP_KEY_F1,
  APP_KEY_ALT_S,
};

typedef enum {
  EV_KEY = 0,
  EV_TICK,
  EV_FILE_CHANGED, /* reads the file again and reruns the query */
  EV_MOUSE,
} app_event_kind;

typedef enum {
  APP_MOUSE_PRESS = 0, /* the left button */
  APP_MOUSE_WHEEL_UP,
  APP_MOUSE_WHEEL_DOWN,
} app_mouse;

typedef enum {
  FOCUS_QUERY = 0,
  FOCUS_TREE,
  FOCUS_SIDEBAR,
} app_focus;

typedef struct {
  app_event_kind kind;
  u32 key;
  app_mouse mouse;
  i32 x; /* the mouse's cell */
  i32 y;
  i64 now_ms;  /* monotonic */
  i64 wall_ms; /* since the epoch */
} app_event;

typedef struct {
  const char* path;   /* the file, or with latest the folder */
  const char* latest; /* a name pattern: the newest match in path is read */
  const char* query;  /* default "." */
  b8 raw;
  b8 slurp;
  jv args;                  /* object of $name bindings, owned by the app */
  usz cap;                  /* default 10000 */
  i64 watch_ms;             /* 0 when not watching */
  const char* query_folder; /* NULL without a sidebar */
  char separator;           /* between thousands in the sep view, 0 for a space */
  b8 diff;                  /* marks what changed at each reload */
} app_opts;

typedef struct app app;

/* NULL when the file or the query folder cannot be read, with the reason in
 * err. */
app* app_new(const app_opts* opts, char* err, usz errlen);
void app_free(app* a);
/* True when the screen changed and needs app_render again. */
b8 app_feed(app* a, app_event ev);
/* Runs a pending edit without waiting for the debounce, then waits for its
 * result. False if it is still running after timeout_ms. */
b8 app_settle(app* a, i64 timeout_ms);
void app_render(app* a, grid* g);
app_focus app_focused(const app* a);
/* The sequence that puts copied text on the terminal's clipboard, once
 * after the key that copied it, for the front-end to write as is and free.
 * NULL when nothing was copied. */
char* app_take_clipboard(app* a);
/* True after a quit key: Ctrl-C anywhere, q in the tree or the sidebar. */
b8 app_quitting(const app* a);

#endif /* LIVEJQ_APP_H */
