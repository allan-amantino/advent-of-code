#define _POSIX_C_SOURCE 200809L
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  char **data;
  size_t len, cap;
} Lines;

static Lines read_lines(FILE *f) {
  Lines lines = {0};
  char *buf = NULL;
  size_t cap = 0;
  ssize_t n;

  while ((n = getline(&buf, &cap, f)) != -1) {
    buf[strcspn(buf, "\r\n")] = '\0';
    if (lines.len == lines.cap) {
      lines.cap = lines.cap ? lines.cap * 2 : 64;
      lines.data = realloc(lines.data, lines.cap * sizeof *lines.data);
      if (!lines.data) abort();
    }
    lines.data[lines.len++] = strdup(buf);
  }
  free(buf);
  return lines;
}

static void free_lines(Lines *lines) {
  for (size_t i = 0; i < lines->len; i++) free(lines->data[i]);
  free(lines->data);
}

typedef enum { APPEND, MUL, DIV, REPLACE, OCT, BKSP } Kind;

typedef struct {
  Kind kind;
  long long a, b;
} Button;

typedef struct {
  Button *data;
  size_t len;
} Buttons;

static Button parse_button(const char *text) {
  if (strcmp(text, "oct") == 0) return (Button){OCT, 0, 0};
  if (strcmp(text, "bksp") == 0) return (Button){BKSP, 0, 0};
  if (text[0] == '*') return (Button){MUL, strtoll(text + 1, NULL, 10), 0};
  if (text[0] == '/') return (Button){DIV, strtoll(text + 1, NULL, 10), 0};
  const char *arrow = strstr(text, "->");
  if (arrow) return (Button){REPLACE, strtoll(text, NULL, 10), strtoll(arrow + 2, NULL, 10)};
  return (Button){APPEND, strtoll(text, NULL, 10), 0};
}

static Buttons parse_buttons(const Lines *lines) {
  size_t max = 0;
  for (size_t i = 0; i < lines->len; i++) {
    for (const char *p = lines->data[i]; *p; p++) max += *p == '[';
  }

  Buttons buttons = {malloc((max ? max : 1) * sizeof(Button)), 0};
  if (!buttons.data) abort();
  for (size_t i = 0; i < lines->len; i++) {
    for (const char *p = strchr(lines->data[i], '['); p; p = strchr(p, '[')) {
      const char *end = strchr(++p, ']');
      if (!end) break;
      char text[64];
      size_t len = (size_t)(end - p);
      if (len >= sizeof text) len = sizeof text - 1;
      memcpy(text, p, len);
      text[len] = '\0';
      buttons.data[buttons.len++] = parse_button(text);
      p = end;
    }
  }
  return buttons;
}

static int digit_count(long long x) {
  int n = 0;
  do {
    n++;
    x /= 10;
  } while (x);
  return n;
}

static long long append_number(long long x, long long a) {
  if (x == 0) return a;
  for (int i = digit_count(a); i > 0; i--) x *= 10;
  return x + a;
}

static long long octal_digits(long long x) {
  long long result = 0, place = 1;
  do {
    result += (x % 8) * place;
    place *= 10;
    x /= 8;
  } while (x);
  return result;
}

static long long replace_all(long long x, long long a, long long b) {
  char from[24], to[24], in[24], out[512];
  snprintf(from, sizeof from, "%lld", a);
  snprintf(to, sizeof to, "%lld", b);
  snprintf(in, sizeof in, "%lld", x);

  size_t from_len = strlen(from), to_len = strlen(to), len = 0;
  for (const char *p = in; *p;) {
    if (strncmp(p, from, from_len) == 0) {
      memcpy(out + len, to, to_len);
      len += to_len;
      p += from_len;
    } else {
      out[len++] = *p++;
    }
  }
  out[len] = '\0';
  return strtoll(out, NULL, 10);
}

static long long press(Button button, long long x) {
  switch (button.kind) {
    case APPEND: return append_number(x, button.a);
    case MUL: return x * button.a;
    case DIV: return x / button.a;
    case REPLACE: return replace_all(x, button.a, button.b);
    case OCT: return octal_digits(x);
    case BKSP: return x / 10;
  }
  return x;
}

#define EMPTY (-1LL)

typedef struct {
  long long *keys;
  size_t cap, len;
} Set;

static size_t find_slot(const long long *keys, size_t cap, long long key) {
  uint64_t hash = (uint64_t)key * 0x9E3779B97F4A7C15ULL;
  size_t i = (size_t)(hash >> 32) & (cap - 1);
  while (keys[i] != EMPTY && keys[i] != key) i = (i + 1) & (cap - 1);
  return i;
}

static void set_grow(Set *set) {
  size_t cap = set->cap ? set->cap * 2 : 64;
  long long *keys = malloc(cap * sizeof *keys);
  if (!keys) abort();
  for (size_t i = 0; i < cap; i++) keys[i] = EMPTY;
  for (size_t i = 0; i < set->cap; i++) {
    if (set->keys[i] != EMPTY) keys[find_slot(keys, cap, set->keys[i])] = set->keys[i];
  }
  free(set->keys);
  set->keys = keys;
  set->cap = cap;
}

static int set_add(Set *set, long long key) {
  if ((set->len + 1) * 2 > set->cap) set_grow(set);
  size_t i = find_slot(set->keys, set->cap, key);
  if (set->keys[i] == key) return 0;
  set->keys[i] = key;
  set->len++;
  return 1;
}

typedef struct {
  long long *data;
  size_t len, cap;
} Vec;

static void vec_push(Vec *vec, long long value) {
  if (vec->len == vec->cap) {
    vec->cap = vec->cap ? vec->cap * 2 : 64;
    vec->data = realloc(vec->data, vec->cap * sizeof *vec->data);
    if (!vec->data) abort();
  }
  vec->data[vec->len++] = value;
}

static long long reachable_sum(Buttons buttons, int presses, long long limit) {
  Set seen = {0};
  Vec layer = {0}, next = {0};
  set_add(&seen, 0);
  vec_push(&layer, 0);

  long long sum = 0;
  for (int step = 0; step < presses && layer.len > 0; step++) {
    next.len = 0;
    for (size_t i = 0; i < layer.len; i++) {
      for (size_t j = 0; j < buttons.len; j++) {
        long long value = press(buttons.data[j], layer.data[i]);
        if (value > limit) continue;
        if (set_add(&seen, value)) {
          vec_push(&next, value);
          sum += value;
        }
      }
    }
    Vec tmp = layer;
    layer = next;
    next = tmp;
  }

  free(seen.keys);
  free(layer.data);
  free(next.data);
  return sum;
}

static long long part1(const Lines *lines) {
  Buttons buttons = parse_buttons(lines);
  long long sum = reachable_sum(buttons, 3, LLONG_MAX);
  free(buttons.data);
  return sum;
}

static long long part2(const Lines *lines) {
  Buttons buttons = parse_buttons(lines);
  long long sum = reachable_sum(buttons, INT_MAX, 9999);
  free(buttons.data);
  return sum;
}

int main(void) {
  Lines lines = read_lines(stdin);
  printf("part1: %lld\n", part1(&lines));
  printf("part2: %lld\n", part2(&lines));
  free_lines(&lines);
}
