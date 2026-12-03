#define _POSIX_C_SOURCE 200809L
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

static uint64_t shifted_word(const uint64_t *bits, size_t words, size_t shift, size_t w) {
  size_t skip = shift / 64, offset = shift % 64;
  uint64_t lo = w + skip < words ? bits[w + skip] : 0;
  uint64_t hi = w + skip + 1 < words ? bits[w + skip + 1] : 0;
  return offset ? (lo >> offset) | (hi << (64 - offset)) : lo;
}

static long long part1(const Lines *lines) {
  size_t rows = lines->len;
  while (rows > 0 && lines->data[rows - 1][0] == '\0') rows--;
  if (rows == 0) return 0;

  size_t cols = strlen(lines->data[0]);
  if (cols == 0) return 0;
  size_t words = (cols + 63) / 64;

  uint64_t *trees = calloc(rows * words, sizeof *trees);
  if (!trees) abort();
  for (size_t r = 0; r < rows; r++) {
    for (size_t c = 0; c < cols && lines->data[r][c]; c++) {
      if (lines->data[r][c] == '#') trees[r * words + c / 64] |= 1ULL << (c % 64);
    }
  }

  long long squares = 0;
  uint64_t both[words];
  for (size_t top = 0; top < rows; top++) {
    const uint64_t *a = trees + top * words;
    for (size_t bottom = top + 1; bottom < rows && bottom - top < cols; bottom++) {
      const uint64_t *b = trees + bottom * words;
      size_t side = bottom - top;
      for (size_t w = 0; w < words; w++) both[w] = a[w] & b[w];
      for (size_t w = 0; w < words; w++) {
        squares += __builtin_popcountll(both[w] & shifted_word(both, words, side, w));
      }
    }
  }

  free(trees);
  return squares;
}

typedef struct {
  long x, y;
} Point;

static int tree_at(char **grid, long rows, long cols, long x, long y) {
  return x >= 0 && y >= 0 && x < cols && y < rows && grid[y][x] == '#';
}

static long long part2(const Lines *lines) {
  size_t rows = lines->len;
  while (rows > 0 && lines->data[rows - 1][0] == '\0') rows--;
  if (rows == 0) return 0;

  size_t cols = strlen(lines->data[0]);
  if (cols == 0) return 0;

  Point *trees = malloc(rows * cols * sizeof *trees);
  if (!trees) abort();
  size_t n = 0;
  for (size_t r = 0; r < rows; r++) {
    for (size_t c = 0; c < cols && lines->data[r][c]; c++) {
      if (lines->data[r][c] == '#') trees[n++] = (Point){(long)c, (long)r};
    }
  }

  long long squares = 0;
  for (size_t i = 0; i < n; i++) {
    Point p = trees[i];
    for (size_t j = i + 1; j < n; j++) {
      Point q = trees[j];
      long dx = q.x - p.x, dy = q.y - p.y;
      if (dx <= 0) continue;
      if (tree_at(lines->data, (long)rows, (long)cols, p.x - dy, p.y + dx) &&
          tree_at(lines->data, (long)rows, (long)cols, q.x - dy, q.y + dx)) {
        squares++;
      }
    }
  }

  free(trees);
  return squares;
}

int main(void) {
  Lines lines = read_lines(stdin);
  printf("part1: %lld\n", part1(&lines));
  printf("part2: %lld\n", part2(&lines));
  free_lines(&lines);
}
