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

enum { UP = 1, DOWN = 2, LEFT = 4, RIGHT = 8, ALL = 15 };

#define SHAPE_COUNT 6

static const char SHAPES[] = "|-F7LJ";
static const int MASKS[SHAPE_COUNT] = {UP | DOWN, LEFT | RIGHT, DOWN | RIGHT, DOWN | LEFT, UP | RIGHT, UP | LEFT};
static const long long COSTS[SHAPE_COUNT] = {2, 3, 5, 7, 11, 13};

static const struct {
  int bit, back;
  long dr, dc;
} DIRS[4] = {
    {UP, DOWN, -1, 0},
    {DOWN, UP, 1, 0},
    {LEFT, RIGHT, 0, -1},
    {RIGHT, LEFT, 0, 1},
};

static int count(int mask) {
  return __builtin_popcount((unsigned)mask);
}

typedef struct {
  char *tiles;
  long rows, cols;
  size_t cells, traces;
} Board;

static Board read_board(const Lines *lines) {
  Board b = {0};
  b.rows = (long)lines->len;
  while (b.rows > 0 && lines->data[b.rows - 1][0] == '\0') b.rows--;
  b.cols = b.rows ? (long)strlen(lines->data[0]) : 0;
  b.cells = (size_t)(b.rows * b.cols);
  b.tiles = malloc(b.cells ? b.cells : 1);
  if (!b.tiles) abort();
  for (long r = 0; r < b.rows; r++) {
    if ((long)strlen(lines->data[r]) != b.cols) abort();
    memcpy(b.tiles + r * b.cols, lines->data[r], (size_t)b.cols);
  }
  for (size_t i = 0; i < b.cells; i++) b.traces += b.tiles[i] != '#';
  return b;
}

static int shape_of(char tile) {
  const char *found = tile ? strchr(SHAPES, tile) : NULL;
  return found ? (int)(found - SHAPES) : -1;
}

static int neighbor(const Board *b, size_t i, int d, size_t *j) {
  long r = (long)i / b->cols + DIRS[d].dr, c = (long)i % b->cols + DIRS[d].dc;
  if (r < 0 || c < 0 || r >= b->rows || c >= b->cols) return 0;
  *j = (size_t)(r * b->cols + c);
  return b->tiles[*j] != '#';
}

typedef struct {
  unsigned char *on, *off;
  size_t *parent, *size;
} State;

static State state_new(size_t n) {
  State s = {malloc(n), malloc(n), malloc(n * sizeof(size_t)), malloc(n * sizeof(size_t))};
  if (!s.on || !s.off || !s.parent || !s.size) abort();
  return s;
}

static State state_copy(const State *src, size_t n) {
  State s = state_new(n);
  memcpy(s.on, src->on, n);
  memcpy(s.off, src->off, n);
  memcpy(s.parent, src->parent, n * sizeof *s.parent);
  memcpy(s.size, src->size, n * sizeof *s.size);
  return s;
}

static void state_free(State *s) {
  free(s->on);
  free(s->off);
  free(s->parent);
  free(s->size);
}

static size_t find(State *s, size_t i) {
  while (s->parent[i] != i) {
    s->parent[i] = s->parent[s->parent[i]];
    i = s->parent[i];
  }
  return i;
}

typedef struct {
  size_t *data;
  size_t len, cap;
} Stack;

static void push(Stack *stack, size_t value) {
  if (stack->len == stack->cap) {
    stack->cap = stack->cap ? stack->cap * 2 : 64;
    stack->data = realloc(stack->data, stack->cap * sizeof *stack->data);
    if (!stack->data) abort();
  }
  stack->data[stack->len++] = value;
}

typedef struct {
  const Board *board;
  int one_loop;
  Stack pending;
} Solver;

static int set_edge(Solver *solver, State *s, size_t i, int d, int connected) {
  unsigned char bit = (unsigned char)DIRS[d].bit, back = (unsigned char)DIRS[d].back;
  size_t j = 0;
  int has_neighbor = neighbor(solver->board, i, d, &j);

  if (connected) {
    if ((s->off[i] & bit) || !has_neighbor) return 0;
    if (s->on[i] & bit) return 1;
    if (solver->one_loop) {
      size_t a = find(s, i), b = find(s, j);
      if (a == b && s->size[a] < solver->board->traces) return 0;
      if (a != b) {
        if (s->size[a] < s->size[b]) {
          size_t t = a;
          a = b;
          b = t;
        }
        s->parent[b] = a;
        s->size[a] += s->size[b];
      }
    }
    s->on[i] |= bit;
    s->on[j] |= back;
  } else {
    if (s->on[i] & bit) return 0;
    if (s->off[i] & bit) return 1;
    s->off[i] |= bit;
    if (has_neighbor) s->off[j] |= back;
  }

  push(&solver->pending, i);
  if (has_neighbor) push(&solver->pending, j);
  return 1;
}

static int closes_loop(Solver *solver, State *s, size_t i, int d) {
  size_t j;
  if (!solver->one_loop || !neighbor(solver->board, i, d, &j)) return 0;
  size_t root = find(s, i);
  return root == find(s, j) && s->size[root] < solver->board->traces;
}

static int propagate(Solver *solver, State *s) {
  while (solver->pending.len > 0) {
    size_t i = solver->pending.data[--solver->pending.len];
    int unknown = ALL & ~(s->on[i] | s->off[i]);
    int connected = count(s->on[i]), possible = count(s->on[i] | unknown);
    if (connected > 2 || possible < 2) return 0;

    for (int d = 0; d < 4; d++) {
      if (!(unknown & DIRS[d].bit)) continue;
      int value;
      if (connected == 2) {
        value = 0;
      } else if (possible == 2) {
        value = 1;
      } else if (closes_loop(solver, s, i, d)) {
        value = 0;
      } else {
        continue;
      }
      if (!set_edge(solver, s, i, d, value)) return 0;
    }
  }
  return 1;
}

static int setup(Solver *solver, State *s) {
  const Board *b = solver->board;
  for (size_t i = 0; i < b->cells; i++) {
    s->on[i] = s->off[i] = 0;
    s->parent[i] = i;
    s->size[i] = 1;
  }
  for (size_t i = 0; i < b->cells; i++) {
    if (b->tiles[i] == '#') continue;
    for (int d = 0; d < 4; d++) {
      size_t j;
      if (!neighbor(b, i, d, &j)) s->off[i] |= (unsigned char)DIRS[d].bit;
    }
    push(&solver->pending, i);
  }
  for (size_t i = 0; i < b->cells; i++) {
    int shape = shape_of(b->tiles[i]);
    if (shape < 0) continue;
    for (int d = 0; d < 4; d++) {
      if (!set_edge(solver, s, i, d, (MASKS[shape] & DIRS[d].bit) != 0)) return 0;
    }
  }
  return 1;
}

static int search(Solver *solver, State *s) {
  if (!propagate(solver, s)) return 0;

  size_t n = solver->board->cells, pick = n;
  for (size_t i = 0; i < n && pick == n; i++) {
    if (solver->board->tiles[i] != '#' && count(s->on[i]) < 2) pick = i;
  }
  if (pick == n) return 1;

  int unknown = ALL & ~(s->on[pick] | s->off[pick]), d = 0;
  while (!(unknown & DIRS[d].bit)) d++;

  for (int connected = 1; connected >= 0; connected--) {
    State trial = state_copy(s, n);
    solver->pending.len = 0;
    if (set_edge(solver, &trial, pick, d, connected) && search(solver, &trial)) {
      state_free(s);
      *s = trial;
      return 1;
    }
    state_free(&trial);
  }
  return 0;
}

static long long print_time(const Board *b, const State *s) {
  long long total = 0;
  for (long r = 0; r < b->rows; r++) {
    for (long c = 0; c < b->cols; c++) {
      size_t i = (size_t)(r * b->cols + c);
      if (b->tiles[i] == '#') continue;
      for (int shape = 0; shape < SHAPE_COUNT; shape++) {
        if (s->on[i] == MASKS[shape]) total += COSTS[shape] * (1 + r + 1000 * c);
      }
    }
  }
  return total;
}

static long long solve(const Lines *lines, int one_loop) {
  Board b = read_board(lines);
  if (b.cells == 0) {
    free(b.tiles);
    return 0;
  }

  Solver solver = {&b, one_loop, {0}};
  State s = state_new(b.cells);
  int ok = setup(&solver, &s) && (one_loop ? search(&solver, &s) : propagate(&solver, &s));
  if (!ok) {
    fprintf(stderr, "the board has no valid repair\n");
    abort();
  }

  long long total = print_time(&b, &s);
  state_free(&s);
  free(solver.pending.data);
  free(b.tiles);
  return total;
}

int main(void) {
  Lines lines = read_lines(stdin);
  printf("part1: %lld\n", solve(&lines, 0));
  printf("part2: %lld\n", solve(&lines, 1));
  free_lines(&lines);
}
