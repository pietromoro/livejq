/* diff tests - marks between two runs' outputs. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <jv.h>

#include "defines.h"
#include "diff.h"

#include "test_helper.in"

static jv marks_of(const char* before, const char* after, diff_counts* counts);
static mark_kind kind_at(jv marks, const char* path);
static void test_nothing_changed(void);
static void test_scalars(void);
static void test_arrays_by_index(void);
static void test_objects_by_key(void);
static void test_ancestors(void);
static void test_shared_values(void);
static void test_cancel(void);

/* the marks of the outputs after against before, both json arrays. */
static jv marks_of(const char* before, const char* after, diff_counts* counts) {
  jv b = jv_parse(before);
  jv a = jv_parse(after);
  jv marks = diff_outputs(b, a, counts, NULL);

  jv_free(b);
  jv_free(a);
  return marks;
}

/* the kind of the mark at path, its keys split by /, digits taken as
 * indices. */
static mark_kind kind_at(jv marks, const char* path) {
  jv mark = jv_copy(marks);
  char buf[128];

  snprintf(buf, sizeof(buf), "%s", path);
  for (char* s = strtok(buf, "/"); s; s = strtok(NULL, "/")) {
    jv key = strspn(s, "0123456789") == strlen(s) ? jv_number(atoi(s)) : jv_string(s);
    jv child = diff_child(mark, key);

    jv_free(key);
    jv_free(mark);
    mark = child;
  }

  mark_kind kind = diff_kind(mark);
  jv_free(mark);
  return kind;
}

static void test_nothing_changed(void) {
  diff_counts c;
  jv marks = marks_of("[{\"a\": [1, 2]}, 3]", "[{\"a\": [1, 2]}, 3]", &c);

  ASSERT_EQ(jv_get_kind(marks), JV_KIND_NULL);
  ASSERT_EQ(c.added + c.changed + c.removed, 0);
  jv_free(marks);
}

static void test_scalars(void) {
  diff_counts c;
  jv marks = marks_of("[1, \"a\", true, null, 2]", "[1, \"b\", false, 0, 2.0]", &c);

  ASSERT_EQ(kind_at(marks, "0"), MARK_NONE);
  ASSERT_EQ(kind_at(marks, "1"), MARK_CHANGED);
  ASSERT_EQ(kind_at(marks, "2"), MARK_CHANGED);
  ASSERT_EQ(kind_at(marks, "3"), MARK_CHANGED);
  ASSERT_EQ(kind_at(marks, "4"), MARK_NONE);
  ASSERT_EQ(c.changed, 3);
  jv_free(marks);

  marks = marks_of("[{\"a\": 1}]", "[[1]]", &c);
  ASSERT_EQ(kind_at(marks, "0"), MARK_CHANGED);
  ASSERT_EQ(kind_at(marks, "0/0"), MARK_NONE);
  jv_free(marks);
}

static void test_arrays_by_index(void) {
  diff_counts c;
  jv marks = marks_of("[[1, 2, 3]]", "[[1, 9, 3, 4, 5]]", &c);

  ASSERT_EQ(kind_at(marks, "0"), MARK_INSIDE);
  ASSERT_EQ(kind_at(marks, "0/0"), MARK_NONE);
  ASSERT_EQ(kind_at(marks, "0/1"), MARK_CHANGED);
  ASSERT_EQ(kind_at(marks, "0/3"), MARK_ADDED);
  ASSERT_EQ(kind_at(marks, "0/4"), MARK_ADDED);
  ASSERT_EQ(c.added, 2);
  ASSERT_EQ(c.changed, 1);
  jv_free(marks);

  marks = marks_of("[[1, 2, 3], 7]", "[[1]]", &c);
  ASSERT_EQ(c.removed, 3);

  jv root_gone = diff_gone(marks);
  ASSERT_EQ(jv_array_length(jv_copy(root_gone)), 1);
  CHECK(jv_equal(jv_array_get(jv_copy(root_gone), 0), jv_parse("[1, 7]")));
  jv_free(root_gone);

  jv first = diff_child(marks, jv_number(0));
  jv gone = diff_gone(first);
  CHECK(jv_equal(jv_copy(gone), jv_parse("[[1, 2], [2, 3]]")));
  jv_free(gone);
  jv_free(first);
  jv_free(marks);
}

static void test_objects_by_key(void) {
  diff_counts c;
  jv marks = marks_of(
    "[{\"a\": 1, \"gone\": {\"x\": 1}, \"b\": 2, \"also\": 0}]",
    "[{\"b\": 3, \"a\": 1, \"new\": [1]}]",
    &c
  );

  ASSERT_EQ(kind_at(marks, "0/a"), MARK_NONE);
  ASSERT_EQ(kind_at(marks, "0/b"), MARK_CHANGED);
  ASSERT_EQ(kind_at(marks, "0/new"), MARK_ADDED);
  ASSERT_EQ(kind_at(marks, "0/new/0"), MARK_NONE);
  ASSERT_EQ(c.added, 1);
  ASSERT_EQ(c.changed, 1);
  ASSERT_EQ(c.removed, 2);

  jv first = diff_child(marks, jv_number(0));
  jv gone = diff_gone(first);
  CHECK(jv_equal(jv_copy(gone), jv_parse("[[\"gone\", {\"x\": 1}], [\"also\", 0]]")));
  jv_free(gone);
  jv_free(first);
  jv_free(marks);
}

static void test_ancestors(void) {
  diff_counts c;
  jv marks = marks_of(
    "[{\"a\": {\"b\": [0, {\"c\": 1}]}}]",
    "[{\"a\": {\"b\": [0, {\"c\": 2}]}}]",
    &c
  );

  ASSERT_EQ(diff_kind(marks), MARK_INSIDE);
  ASSERT_EQ(kind_at(marks, "0"), MARK_INSIDE);
  ASSERT_EQ(kind_at(marks, "0/a"), MARK_INSIDE);
  ASSERT_EQ(kind_at(marks, "0/a/b"), MARK_INSIDE);
  ASSERT_EQ(kind_at(marks, "0/a/b/0"), MARK_NONE);
  ASSERT_EQ(kind_at(marks, "0/a/b/1"), MARK_INSIDE);
  ASSERT_EQ(kind_at(marks, "0/a/b/1/c"), MARK_CHANGED);
  ASSERT_EQ(c.changed, 1);
  jv_free(marks);
}

/* an output shared by both runs is skipped as the same jv, as appends to
 * the inputs leave the values before them. */
static void test_shared_values(void) {
  diff_counts c;
  jv kept = jv_parse("{\"big\": [1, 2, 3]}");
  jv before = JV_ARRAY(jv_copy(kept));
  jv after = JV_ARRAY(jv_copy(kept), jv_number(4));
  jv marks = diff_outputs(before, after, &c, NULL);

  ASSERT_EQ(kind_at(marks, "0"), MARK_NONE);
  ASSERT_EQ(kind_at(marks, "1"), MARK_ADDED);
  ASSERT_EQ(c.added, 1);
  jv_free(marks);
  jv_free(before);
  jv_free(after);
  jv_free(kept);
}

static void test_cancel(void) {
  diff_counts c;
  i32 cancel = 1;
  jv before = jv_array();
  jv after = jv_array();

  for (i32 i = 0; i < 10000; i++) {
    before = jv_array_append(before, jv_number(i));
    after = jv_array_append(after, jv_number(i + 1));
  }

  jv marks = diff_outputs(before, after, &c, &cancel);
  CHECK(!jv_is_valid(marks));
  jv_free(marks);

  cancel = 0;
  marks = diff_outputs(before, after, &c, &cancel);
  ASSERT_EQ(c.changed, 10000);
  jv_free(marks);
  jv_free(before);
  jv_free(after);
}

/* curufmt skip translation-unit-order */
#define TESTS(f)              \
   f(test_nothing_changed)    \
   f(test_scalars)            \
   f(test_arrays_by_index)    \
   f(test_objects_by_key)     \
   f(test_ancestors)          \
   f(test_shared_values)      \
   f(test_cancel)

#define TEST_HELPER_MAIN

/* curufmt skip translation-unit-order */
#include "test_helper.in"
