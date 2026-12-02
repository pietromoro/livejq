/* diff - pairs two runs' outputs by index and by key, marking what differs.
 *
 * a mark is null, or an object: "k" its mark_kind, and for a container
 * holding changes "in" its marked children by key (an index as a string),
 * "gone" the [key, old value] pairs it lost, and for an array that grew
 * "from" its first added index.
 */
#include <stdio.h>
#include <string.h>

#include "diff.h"
#include "thread.h"

#define POLL_EVERY 4096 /* values compared between looks at cancel */

typedef struct {
  diff_counts* counts;
  const i32* cancel;
  u32 seen;
  b8 stopped;
  jv added;   /* the mark every added value shares */
  jv changed; /* and every changed one */
} walk;

static jv compare(jv before, jv after, walk* w);
static jv compare_array(jv before, jv after, walk* w);
static jv compare_object(jv before, jv after, walk* w);
static jv inside(jv in, jv gone, i32 from);
static jv index_key(i32 i);
static jv field(jv mark, const char* name) { return jv_object_get(jv_copy(mark), jv_string(name)); }

jv diff_mark(mark_kind kind) { return JV_OBJECT(jv_string("k"), jv_number(kind)); }

jv diff_outputs(jv before, jv after, diff_counts* counts, const i32* cancel) {
  walk w = { counts, cancel, 0, 0, diff_mark(MARK_ADDED), diff_mark(MARK_CHANGED) };

  memset(counts, 0, sizeof(*counts));

  jv marks = compare(jv_copy(before), jv_copy(after), &w);
  jv_free(w.added);
  jv_free(w.changed);
  if (!w.stopped) return marks;

  jv_free(marks);
  return jv_invalid();
}

mark_kind diff_kind(jv mark) {
  if (jv_get_kind(mark) != JV_KIND_OBJECT) return MARK_NONE;

  jv k = field(mark, "k");
  mark_kind kind = jv_get_kind(k) == JV_KIND_NUMBER ? (mark_kind)jv_number_value(k) : MARK_NONE;
  jv_free(k);
  return kind;
}

jv diff_child(jv mark, jv key) {
  if (diff_kind(mark) != MARK_INSIDE) return jv_null();

  jv name = jv_copy(key);
  if (jv_get_kind(key) == JV_KIND_NUMBER) {
    i32 i = (i32)jv_number_value(key);
    jv from = field(mark, "from");
    b8 added = jv_get_kind(from) == JV_KIND_NUMBER && i >= (i32)jv_number_value(from);

    jv_free(from);
    jv_free(name);
    if (added) return diff_mark(MARK_ADDED);

    name = index_key(i);
  }

  jv child = jv_object_get(field(mark, "in"), name);
  return jv_is_valid(child) ? child : jv_null();
}

jv diff_gone(jv mark) {
  if (diff_kind(mark) != MARK_INSIDE) return jv_array();

  return field(mark, "gone");
}

/* the mark of after against before, both consumed. */
static jv compare(jv before, jv after, walk* w) {
  b8 alike = jv_get_kind(before) == jv_get_kind(after);
  jv mark = jv_null();

  if (!w->stopped && ++w->seen % POLL_EVERY == 0 && w->cancel && atomic_get(w->cancel))
    w->stopped = 1;

  b8 same = w->stopped || jv_identical(jv_copy(before), jv_copy(after));
  if (!same && alike && jv_get_kind(after) == JV_KIND_ARRAY) {
    mark = compare_array(before, after, w);
  } else if (!same && alike && jv_get_kind(after) == JV_KIND_OBJECT) {
    mark = compare_object(before, after, w);
  } else if (!same && (!alike || !jv_equal(jv_copy(before), jv_copy(after)))) {
    w->counts->changed++;
    mark = jv_copy(w->changed);
  }

  jv_free(before);
  jv_free(after);
  return mark;
}

/* elements pair by index: the new ones past the old length are added, the
 * old ones past the new length gone. */
static jv compare_array(jv before, jv after, walk* w) {
  i32 old_n = jv_array_length(jv_copy(before));
  i32 new_n = jv_array_length(jv_copy(after));
  jv in = jv_object();
  jv gone = jv_array();

  for (i32 i = 0; i < old_n && i < new_n && !w->stopped; i++) {
    jv mark = compare(jv_array_get(jv_copy(before), i), jv_array_get(jv_copy(after), i), w);

    if (jv_get_kind(mark) == JV_KIND_NULL) continue;

    in = jv_object_set(in, index_key(i), mark);
  }

  for (i32 i = new_n; i < old_n; i++)
    gone = jv_array_append(gone, JV_ARRAY(jv_number(i), jv_array_get(jv_copy(before), i)));

  if (new_n > old_n) w->counts->added += new_n - old_n;
  if (old_n > new_n) w->counts->removed += old_n - new_n;

  return inside(in, gone, new_n > old_n ? old_n : -1);
}

/* members pair by key, the gone ones kept in the order the old object had
 * them. */
static jv compare_object(jv before, jv after, walk* w) {
  jv in = jv_object();
  jv gone = jv_array();

  jv_object_foreach(after, key, value) {
    jv old = jv_object_get(jv_copy(before), jv_copy(key));
    jv mark;

    if (jv_is_valid(old)) {
      mark = compare(old, value, w);
    } else {
      jv_free(old);
      jv_free(value);
      w->counts->added++;
      mark = jv_copy(w->added);
    }

    if (jv_get_kind(mark) == JV_KIND_NULL) jv_free(key);
    else in = jv_object_set(in, key, mark);
  }

  jv_object_foreach(before, key, value) {
    if (jv_object_has(jv_copy(after), jv_copy(key))) {
      jv_free(key);
      jv_free(value);
      continue;
    }

    w->counts->removed++;
    gone = jv_array_append(gone, JV_ARRAY(key, value));
  }

  return inside(in, gone, -1);
}

/* the mark of a container with the children's marks in, null when it holds
 * no change. */
static jv inside(jv in, jv gone, i32 from) {
  if (jv_object_length(jv_copy(in)) == 0 && jv_array_length(jv_copy(gone)) == 0 && from < 0) {
    jv_free(in);
    jv_free(gone);
    return jv_null();
  }

  jv mark = diff_mark(MARK_INSIDE);
  mark = jv_object_set(mark, jv_string("in"), in);
  mark = jv_object_set(mark, jv_string("gone"), gone);
  if (from >= 0) mark = jv_object_set(mark, jv_string("from"), jv_number(from));

  return mark;
}

static jv index_key(i32 i) {
  char buf[16];

  snprintf(buf, sizeof(buf), "%d", i);
  return jv_string(buf);
}
