/* livejq - other ways to show a value: bases, sizes, times, decodings. */
#ifndef LIVEJQ_VIEWS_H
#define LIVEJQ_VIEWS_H

#include <jv.h>

#include "defines.h"

typedef enum {
  VIEW_DEFAULT = 0,
  VIEW_HEX,
  VIEW_OCTAL,
  VIEW_BINARY,
  VIEW_EXPONENT,
  VIEW_SEPARATED, /* thousands grouped */
  VIEW_PREFIXED,  /* scaled by a power of a thousand, as 4k or 250n */
  VIEW_BYTES,    /* 1024-based units */
  VIEW_BYTES_SI, /* 1000-based units */
  VIEW_DURATION, /* the number as seconds */
  VIEW_UTC,      /* integers as times, the unit guessed from their size, dates and uuids */
  VIEW_LOCAL,
  VIEW_DATE,
  VIEW_AGO,
  VIEW_BASE64,   /* base64 or base64url as text, or as bytes */
  VIEW_URL,      /* percent-encoding undone */
  VIEW_UNHEX,    /* hex digits as text, or as bytes */
  VIEW_UUID,     /* version, and time for the versions that hold one */
  VIEW_JSON,     /* a string holding an object or array, as that tree */
  VIEW_JWT,      /* a json web token's header and payload */
  VIEW_QUERY,    /* a query string, or a url's, as its fields */
  VIEW_COUNT,
} view_id;

typedef enum {
  UNIT_AUTO = 0, /* guessed from the size */
  UNIT_S,
  UNIT_MS,
  UNIT_US,
  UNIT_NS,
  UNIT_COUNT,
} time_unit;

/* what a view needs besides the value. */
typedef struct {
  i64 now_ms;     /* since the epoch */
  u8 setting;     /* one of the view's, see view_settings: a time_unit for times and durations */
  char separator; /* between thousands by default, 0 for a space */
} view_ctx;

/* The views that apply to v into out, VIEW_DEFAULT first. Returns how many.
 * v is not consumed. */
i32 views_of(jv v, view_id* out, i32 cap);
/* Whether view id applies to v, as text or as a tree. v is not consumed. */
b8 view_applies(jv v, view_id id);
/* The view's short name, as shown next to the value. */
const char* view_name(view_id id);
/* How many settings view id has for v, 0 for none. Setting 0 is the
 * default, and a setting the view_text of v does not apply in is skipped:
 * times read integers in a time_unit, durations read numbers in one but
 * UNIT_S, their default, sep groups with the ctx's separator, then with
 * each other one, and pfx picks the prefix that fits, then each of k M G
 * T P E m µ n p. v is not consumed. */
i32 view_settings(jv v, view_id id);
/* The setting's short name in view id, "" for the default. */
const char* setting_name(view_id id, u8 setting);
/* Whether views a and b read a setting the same way, so it can pass from
 * one to the other. */
b8 settings_alike(view_id a, view_id b);
/* s as a separator between thousands: one of , . _ ' and space, 0 for
 * anything else, as a locale's thousands_sep may be. */
char view_separator(const char* s);
/* v as a string in view id, invalid when the view does not apply to it or
 * shows it as a tree. v is not consumed. ctx may be NULL when only whether
 * it applies matters. */
jv view_text(jv v, view_id id, const view_ctx* ctx);
/* v as the object or array view id derives from it, invalid when the view
 * shows no tree for it. v is not consumed. */
jv view_tree(jv v, view_id id);
/* The jq filter that derives view id's tree from the value, NULL when the
 * view makes none. */
const char* view_jq(view_id id);
/* The local time of ms since the epoch into buf: 14:53:20 on now_ms's
 * day, 30 Oct 14:53:20 in its year, 30 Oct 2024 14:53:20 otherwise. */
void view_clock(i64 ms, i64 now_ms, char* buf, usz cap);

#endif /* LIVEJQ_VIEWS_H */
