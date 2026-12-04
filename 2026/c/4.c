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

static int fits(const char *s, size_t n, size_t p) {
  char seen[p];
  memset(seen, 0, p);
  for (size_t i = 0; i < n; i++) {
    if (s[i] == '?') continue;
    char *slot = &seen[i % p];
    if (*slot && *slot != s[i]) return 0;
    *slot = s[i];
  }
  return 1;
}

static size_t min_period(const char *s, size_t n) {
  size_t p = 1;
  while (!fits(s, n, p)) p++;
  return p;
}

static long long part1(const Lines *lines) {
  long long total = 0;
  for (size_t i = 0; i < lines->len; i++) {
    size_t n = strlen(lines->data[i]);
    if (n > 0) total += (long long)min_period(lines->data[i], n);
  }
  return total;
}

static long long part2(const Lines *lines) {
  size_t total = 0;
  for (size_t i = 0; i < lines->len; i++) total += strlen(lines->data[i]);
  if (total == 0) return 0;

  char *barcode = malloc(total);
  if (!barcode) abort();
  size_t len = 0;
  for (size_t i = 0; i < lines->len; i++) {
    size_t n = strlen(lines->data[i]);
    memcpy(barcode + len, lines->data[i], n);
    len += n;
  }

  size_t result = min_period(barcode, len);
  free(barcode);
  return (long long)result;
}

int main(void) {
  Lines lines = read_lines(stdin);
  printf("part1: %lld\n", part1(&lines));
  printf("part2: %lld\n", part2(&lines));
  free_lines(&lines);
}
