/* livejq - what changed between two runs' outputs. */
#ifndef LIVEJQ_DIFF_H
#define LIVEJQ_DIFF_H

#include <jv.h>

#include "defines.h"

typedef enum {
  MARK_NONE = 0,
  MARK_ADDED,
  MARK_CHANGED, /* a scalar with another value, or a value of another kind */
  MARK_INSIDE,  /* a container holding changes */
  MARK_REMOVED, /* a value a reload took away, kept on screen; never in diff_outputs' marks */
} mark_kind;

typedef struct {
  i32 added;
  i32 changed;
  i32 removed;
} diff_counts;

/* The marks of after against before, both arrays of outputs, which arrays
 * pair by index and objects by key. A mark is a value's: null for none,
 * else an object a container's marks hold its children's in, reached with
 * diff_child. Values the same in both are skipped without a look when they
 * are the same jv. Polls cancel now and then and gives back invalid when it
 * is set. Nothing is consumed. */
jv diff_outputs(jv before, jv after, diff_counts* counts, const i32* cancel);
/* A mark of kind, with no children's in. */
jv diff_mark(mark_kind kind);
/* The kind of a mark. mark is not consumed. */
mark_kind diff_kind(jv mark);
/* The mark of the child at key, an index or a member name, null for none.
 * Nothing is consumed. */
jv diff_child(jv mark, jv key);
/* The children a container's mark lost, as an array of [key, old value]
 * pairs in the order they had, empty for none. mark is not consumed. */
jv diff_gone(jv mark);

#endif /* LIVEJQ_DIFF_H */
