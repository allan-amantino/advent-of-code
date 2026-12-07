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
  long long x, y;
} Point;

typedef struct {
  long long num, den;
} Fraction;

static long long checked_mul(long long a, long long b) {
  long long result;
  if (__builtin_mul_overflow(a, b, &result)) abort();
  return result;
}

static long long gcd(long long a, long long b) {
  if (a < 0) a = -a;
  while (b) {
    long long t = a % b;
    a = b;
    b = t;
  }
  return a;
}

static Fraction fraction(long long num, long long den) {
  if (den < 0) {
    num = -num;
    den = -den;
  }
  long long g = gcd(num, den);
  return (Fraction){num / g, den / g};
}

static Fraction sub(Fraction a, Fraction b) {
  long long num;
  if (__builtin_sub_overflow(checked_mul(a.num, b.den), checked_mul(b.num, a.den), &num)) abort();
  return fraction(num, checked_mul(a.den, b.den));
}

static Fraction mul(Fraction a, Fraction b) {
  return fraction(checked_mul(a.num, b.num), checked_mul(a.den, b.den));
}

static Fraction divide(Fraction a, Fraction b) {
  return fraction(checked_mul(a.num, b.den), checked_mul(a.den, b.num));
}

typedef struct {
  char names[3][32];
  long long coefs[3];
  int terms;
  Point value;
} Equation;

static int parse_equation(const char *s, Equation *e) {
  *e = (Equation){0};
  if (sscanf(s, "%31s is between %31s and %31s", e->names[0], e->names[1], e->names[2]) == 3) {
    e->terms = 3;
    e->coefs[0] = 2;
    e->coefs[1] = e->coefs[2] = -1;
    return 1;
  }
  if (sscanf(s, "%31s is at %lld,%lld", e->names[0], &e->value.x, &e->value.y) == 3) {
    e->terms = 1;
    e->coefs[0] = 1;
    return 1;
  }
  if (sscanf(s, "%31s is %lld,%lld from %31s", e->names[0], &e->value.x, &e->value.y, e->names[1]) == 4) {
    e->terms = 2;
    e->coefs[0] = 1;
    e->coefs[1] = -1;
    return 1;
  }
  return 0;
}

static int compare_names(const void *a, const void *b) {
  return strcmp(a, b);
}

typedef struct {
  char (*names)[32];
  size_t vars, rows, cols;
  Fraction *cells;
  long *pivot_row;
} System;

static Fraction *cell(const System *s, size_t row, size_t col) {
  return &s->cells[row * s->cols + col];
}

static long index_of(const System *s, const char *name) {
  const char(*found)[32] = bsearch(name, s->names, s->vars, sizeof *s->names, compare_names);
  return found ? found - s->names : -1;
}

static System build_system(const Lines *lines) {
  Equation *equations = malloc((lines->len ? lines->len : 1) * sizeof *equations);
  if (!equations) abort();
  size_t count = 0;
  for (size_t i = 0; i < lines->len; i++) count += (size_t)parse_equation(lines->data[i], &equations[count]);

  System s = {0};
  s.names = malloc((count ? count * 3 : 1) * sizeof *s.names);
  if (!s.names) abort();
  for (size_t i = 0; i < count; i++) {
    for (int t = 0; t < equations[i].terms; t++) memcpy(s.names[s.vars++], equations[i].names[t], sizeof *s.names);
  }
  if (s.vars) qsort(s.names, s.vars, sizeof *s.names, compare_names);
  size_t unique = 0;
  for (size_t i = 0; i < s.vars; i++) {
    if (unique == 0 || strcmp(s.names[unique - 1], s.names[i]) != 0) memcpy(s.names[unique++], s.names[i], sizeof *s.names);
  }
  s.vars = unique;

  s.rows = count;
  s.cols = s.vars + 2;
  s.cells = malloc((s.rows ? s.rows * s.cols : 1) * sizeof *s.cells);
  s.pivot_row = malloc((s.vars ? s.vars : 1) * sizeof *s.pivot_row);
  if (!s.cells || !s.pivot_row) abort();
  for (size_t i = 0; i < s.rows * s.cols; i++) s.cells[i] = (Fraction){0, 1};
  for (size_t v = 0; v < s.vars; v++) s.pivot_row[v] = -1;

  for (size_t r = 0; r < count; r++) {
    const Equation *e = &equations[r];
    for (int t = 0; t < e->terms; t++) {
      Fraction *c = cell(&s, r, (size_t)index_of(&s, e->names[t]));
      *c = sub(*c, fraction(-e->coefs[t], 1));
    }
    *cell(&s, r, s.vars) = fraction(e->value.x, 1);
    *cell(&s, r, s.vars + 1) = fraction(e->value.y, 1);
  }
  free(equations);
  return s;
}

static void eliminate(System *s) {
  size_t rank = 0;
  for (size_t c = 0; c < s->vars && rank < s->rows; c++) {
    size_t p = rank;
    while (p < s->rows && cell(s, p, c)->num == 0) p++;
    if (p == s->rows) continue;

    for (size_t k = 0; k < s->cols; k++) {
      Fraction t = *cell(s, p, k);
      *cell(s, p, k) = *cell(s, rank, k);
      *cell(s, rank, k) = t;
    }

    Fraction pivot = *cell(s, rank, c);
    for (size_t k = 0; k < s->cols; k++) *cell(s, rank, k) = divide(*cell(s, rank, k), pivot);

    for (size_t r = 0; r < s->rows; r++) {
      Fraction factor = *cell(s, r, c);
      if (r == rank || factor.num == 0) continue;
      for (size_t k = 0; k < s->cols; k++) {
        if (cell(s, rank, k)->num) *cell(s, r, k) = sub(*cell(s, r, k), mul(factor, *cell(s, rank, k)));
      }
    }
    s->pivot_row[c] = (long)rank++;
  }
}

static int locate(const System *s, const char *name, Point *at) {
  long col = index_of(s, name);
  if (col < 0 || s->pivot_row[col] < 0) return 0;
  size_t row = (size_t)s->pivot_row[col];
  for (size_t k = 0; k < s->vars; k++) {
    if (k != (size_t)col && cell(s, row, k)->num) return 0;
  }
  Fraction x = *cell(s, row, s->vars), y = *cell(s, row, s->vars + 1);
  if (x.den != 1 || y.den != 1) return 0;
  *at = (Point){x.num, y.num};
  return 1;
}

static int solve_for(const Lines *lines, const char *name, Point *at) {
  System s = build_system(lines);
  eliminate(&s);
  int found = locate(&s, name, at);
  free(s.names);
  free(s.cells);
  free(s.pivot_row);
  return found;
}

static void print_answer(const char *label, const Lines *lines, const char *name) {
  Point at;
  if (solve_for(lines, name, &at)) {
    printf("%s: %lld,%lld\n", label, at.x, at.y);
  } else {
    printf("%s: %s cannot be located\n", label, name);
  }
}

int main(void) {
  Lines lines = read_lines(stdin);
  print_answer("part1", &lines, "SHOVEL");
  print_answer("part2", &lines, "X");
  free_lines(&lines);
}
