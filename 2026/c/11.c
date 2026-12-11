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

#include <limits.h>

#define INF (LLONG_MAX / 4)

enum { ADD, FLIP };

typedef struct {
  int kind;
  long long x;
  char cond;
  long long y;
} Instruction;

typedef struct {
  Instruction *data;
  size_t len;
} Program;

static Program parse_program(const Lines *lines) {
  Program program = {malloc(lines->len * sizeof *program.data), 0};
  if (!program.data) abort();
  for (size_t i = 0; i < lines->len; i++) {
    const char *line = lines->data[i];
    if (line[0] == '\0') continue;
    Instruction ins = {ADD, 0, 0, 0};
    if (sscanf(line, "acc = acc + %lld", &ins.x) == 1) ins.kind = ADD;
    else if (sscanf(line, "acc = %lld - acc", &ins.x) == 1) ins.kind = FLIP;
    else abort();
    const char *cond = strstr(line, " if ");
    if (cond && (sscanf(cond, " if acc %c %lld", &ins.cond, &ins.y) != 2 || (ins.cond != '<' && ins.cond != '>')))
      abort();
    if (ins.x > INF / 8 || ins.x < -INF / 8 || ins.y > INF / 8 || ins.y < -INF / 8) abort();
    program.data[program.len++] = ins;
  }
  return program;
}

static long long run(const Program *program, long long acc) {
  for (size_t i = 0; i < program->len; i++) {
    const Instruction *ins = &program->data[i];
    if (ins->cond == '<' && !(acc < ins->y)) continue;
    if (ins->cond == '>' && !(acc > ins->y)) continue;
    acc = ins->kind == ADD ? acc + ins->x : ins->x - acc;
  }
  return acc;
}

typedef struct {
  long long lo, hi, count;
} Segment;

typedef struct {
  Segment *data;
  size_t len;
} Density;

typedef struct {
  long long at, delta;
} Event;

static long long clamp(long long value) { return value > INF / 2 ? INF : value < -INF / 2 ? -INF : value; }

static void add_piece(Event *events, size_t *n, long long lo, long long hi, long long count) {
  if (lo > hi) return;
  events[(*n)++] = (Event){lo, count};
  events[(*n)++] = (Event){hi + 1, -count};
}

static int by_position(const void *a, const void *b) {
  long long x = ((const Event *)a)->at, y = ((const Event *)b)->at;
  return (x > y) - (x < y);
}

static Density apply(const Density *density, const Instruction *ins) {
  long long from = ins->cond == '>' ? ins->y + 1 : -INF;
  long long to = ins->cond == '<' ? ins->y - 1 : INF;
  Event *events = malloc((6 * density->len + 1) * sizeof *events);
  if (!events) abort();
  size_t n = 0;

  for (size_t i = 0; i < density->len; i++) {
    Segment s = density->data[i];
    long long lo = s.lo > from ? s.lo : from, hi = s.hi < to ? s.hi : to;
    if (lo <= hi) {
      if (ins->kind == ADD) add_piece(events, &n, clamp(lo + ins->x), clamp(hi + ins->x), s.count);
      else add_piece(events, &n, clamp(ins->x - hi), clamp(ins->x - lo), s.count);
    }
    add_piece(events, &n, s.lo, s.hi < from - 1 ? s.hi : from - 1, s.count);
    add_piece(events, &n, s.lo > to + 1 ? s.lo : to + 1, s.hi, s.count);
  }
  qsort(events, n, sizeof *events, by_position);

  Density next = {malloc((n + 1) * sizeof *next.data), 0};
  if (!next.data) abort();
  long long count = 0;
  for (size_t i = 0; i < n;) {
    long long at = events[i].at;
    while (i < n && events[i].at == at) count += events[i++].delta;
    if (count <= 0 || i == n) continue;
    Segment *last = next.len ? &next.data[next.len - 1] : NULL;
    if (last && last->count == count && last->hi + 1 == at) last->hi = events[i].at - 1;
    else next.data[next.len++] = (Segment){at, events[i].at - 1, count};
  }
  free(events);
  return next;
}

static long long preimages(const Program *program, long long target) {
  Density density = {malloc(sizeof *density.data), 1};
  if (!density.data) abort();
  density.data[0] = (Segment){-INF, INF, 1};
  for (size_t i = 0; i < program->len; i++) {
    Density next = apply(&density, &program->data[i]);
    free(density.data);
    density = next;
  }

  long long total = 0;
  for (size_t i = 0; i < density.len; i++)
    if (density.data[i].lo <= target && target <= density.data[i].hi) total += density.data[i].count;
  free(density.data);
  return total;
}

int main(void) {
  Lines lines = read_lines(stdin);
  Program program = parse_program(&lines);
  printf("part1: %lld\n", run(&program, 2026));
  printf("part2: %lld\n", preimages(&program, 2026));
  free(program.data);
  free_lines(&lines);
}
