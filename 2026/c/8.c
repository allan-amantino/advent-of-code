#define _POSIX_C_SOURCE 200809L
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

typedef struct {
  const char *seed;
  long long start, length;
} Params;

static Params parse_params(const Lines *lines) {
  Params p = {"", 0, 0};
  for (size_t i = 0; i < lines->len; i++) {
    const char *s = lines->data[i];
    if (strncmp(s, "Seed: ", 6) == 0) p.seed = s + 6;
    sscanf(s, "Password start: %lld", &p.start);
    sscanf(s, "Password length: %lld", &p.length);
  }
  if (p.start < 1 || p.length < 0) abort();
  return p;
}

static size_t letters_before(size_t seed_len, size_t step) {
  return seed_len + step * (step - 1) / 2;
}

static size_t step_of(size_t seed_len, size_t pos) {
  size_t lo = 1, hi = 2;
  while (letters_before(seed_len, hi) <= pos) hi *= 2;
  while (hi - lo > 1) {
    size_t mid = lo + (hi - lo) / 2;
    if (letters_before(seed_len, mid) <= pos) {
      lo = mid;
    } else {
      hi = mid;
    }
  }
  return lo;
}

static char letter_at(const char *seed, size_t seed_len, size_t pos) {
  while (pos >= seed_len) {
    size_t step = step_of(seed_len, pos);
    size_t source = 2 * step - 2 - (pos - letters_before(seed_len, step));
    if (source >= pos) abort();
    pos = source;
  }
  return seed[pos];
}

static char *password(const Lines *lines, long long shift) {
  Params p = parse_params(lines);
  size_t seed_len = strlen(p.seed);
  if (seed_len == 0) abort();
  size_t first = (size_t)(p.start + shift - 1);

  char *result = malloc((size_t)p.length + 1);
  if (!result) abort();
  for (size_t i = 0; i < (size_t)p.length; i++) result[i] = letter_at(p.seed, seed_len, first + i);
  result[p.length] = '\0';
  return result;
}

int main(void) {
  Lines lines = read_lines(stdin);
  char *first = password(&lines, 0);
  char *second = password(&lines, 100000000000000LL);
  printf("part1: %s\n", first);
  printf("part2: %s\n", second);
  free(first);
  free(second);
  free_lines(&lines);
}
