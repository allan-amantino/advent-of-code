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
  long long id;
  size_t count;
} IdCount;

static int compare_ids(const void *pa, const void *pb){
  long long a = *(const long long *)pa;
  long long b = *(const long long *)pb;
  return (a > b) - (a < b);
}

static int compare_count_desc(const void *pa, const void *pb){
  const IdCount *a = pa;
  const IdCount *b = pb;
  return (b->count > a->count) - (b->count < a->count);
}

static size_t count_ids(const Lines *lines, IdCount *counts) {
  long long ids[lines->len];
  size_t distinct = 0;

  for (size_t i = 0; i < lines->len; i++) {
    ids[i] = strtoll(lines->data[i], NULL, 10);
  }

  qsort(ids, lines->len, sizeof ids[0], compare_ids);
  for (size_t i = 0; i < lines->len; i++) {
    if (i == 0 || (ids[i] != ids[i-1])) {
      counts[distinct].id = ids[i];
      counts[distinct].count = 1;
      distinct++;
    } else {
      counts[distinct-1].count++;
    }
  }
  qsort(counts, distinct, sizeof counts[0], compare_count_desc);
  return distinct;
}


static long long part1(const Lines *lines) {
  IdCount counts[lines->len];
  count_ids(lines, counts);
  return counts[0].id * counts[1].id * counts[2].id;
}

static long long part2(const Lines *lines) {
  IdCount counts[lines->len];
  size_t distinct = count_ids(lines, counts);
  return counts[distinct-1].id * counts[distinct-2].id * counts[distinct-3].id;
}

int main(void) {
  Lines lines = read_lines(stdin);
  printf("part1: %lld\n", part1(&lines));
  printf("part2: %lld\n", part2(&lines));
  free_lines(&lines);
}
