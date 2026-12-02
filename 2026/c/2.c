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

#define N_COLORS 6

static const char COLORS[] = "roygbv";

static int color_index(char c) {
  const char *p = c ? strchr(COLORS, c) : NULL;
  return p ? (int)(p - COLORS) : -1;
}

static int distance(int from, int to) {
  int d = ((to - from) % N_COLORS + N_COLORS) % N_COLORS;
  return d ? d : N_COLORS;
}

static long long part1(const Lines *lines) {
  long long total = 0;
  int pos = 0;

  for (size_t i = 0; i < lines->len; i++) {
    for (const char *s = lines->data[i]; *s; s++) {
      int color = color_index(*s);
      if (color < 0) continue;
      total += distance(pos, color);
      pos = color;
    }
  }
  return total;
}

static long long part2(const Lines *lines) {
  size_t left[N_COLORS] = {0};
  size_t remaining = 0;

  for (size_t i = 0; i < lines->len; i++) {
    for (const char *s = lines->data[i]; *s; s++) {
      int color = color_index(*s);
      if (color < 0) continue;
      left[color]++;
      remaining++;
    }
  }

  long long total = 0;
  int pos = 0;
  for (; remaining > 0; remaining--) {
    int back = 0;
    while (left[(pos - back + N_COLORS) % N_COLORS] == 0) back++;
    pos = (pos - back + N_COLORS) % N_COLORS;
    left[pos]--;
    total += N_COLORS - back;
  }
  return total;
}

int main(void) {
  Lines lines = read_lines(stdin);
  printf("part1: %lld\n", part1(&lines));
  printf("part2: %lld\n", part2(&lines));
  free_lines(&lines);
}
