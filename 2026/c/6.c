#define _POSIX_C_SOURCE 200809L
#include <limits.h>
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
  long long a, b;
} Wire;

typedef struct {
  Wire *data;
  size_t len, cap;
} Wires;

static void push_wire(Wires *wires, long long a, long long b) {
  if (wires->len == wires->cap) {
    wires->cap = wires->cap ? wires->cap * 2 : 64;
    wires->data = realloc(wires->data, wires->cap * sizeof *wires->data);
    if (!wires->data) abort();
  }
  wires->data[wires->len++] = (Wire){a, b};
}

static Wires parse_wires(const Lines *lines) {
  Wires wires = {0};
  for (size_t i = 0; i < lines->len; i++) {
    char *end;
    long long from = strtoll(lines->data[i], &end, 10);
    if (end == lines->data[i] || *end != '-') continue;
    for (char *p = end + 1;; p = end + 1) {
      long long to = strtoll(p, &end, 10);
      if (end == p) break;
      push_wire(&wires, from, to);
      if (*end != ',') break;
    }
  }
  return wires;
}

static int compare_ids(const void *x, const void *y) {
  long long a = *(const long long *)x, b = *(const long long *)y;
  return (a > b) - (a < b);
}

typedef struct {
  long long *ids;
  size_t (*neighbors)[4];
  int *degree;
  size_t len;
} Grid;

static size_t index_of(const Grid *grid, long long id) {
  const long long *found = bsearch(&id, grid->ids, grid->len, sizeof *grid->ids, compare_ids);
  return found ? (size_t)(found - grid->ids) : grid->len;
}

static void connect(Grid *grid, size_t from, size_t to) {
  for (int k = 0; k < grid->degree[from]; k++) {
    if (grid->neighbors[from][k] == to) return;
  }
  if (grid->degree[from] == 4) abort();
  grid->neighbors[from][grid->degree[from]++] = to;
}

static Grid build_grid(const Lines *lines) {
  Wires wires = parse_wires(lines);
  Grid grid = {0};
  size_t ends = wires.len * 2;
  grid.ids = malloc((ends ? ends : 1) * sizeof *grid.ids);
  if (!grid.ids) abort();
  for (size_t i = 0; i < wires.len; i++) {
    grid.ids[2 * i] = wires.data[i].a;
    grid.ids[2 * i + 1] = wires.data[i].b;
  }
  if (ends) qsort(grid.ids, ends, sizeof *grid.ids, compare_ids);
  for (size_t i = 0; i < ends; i++) {
    if (grid.len == 0 || grid.ids[grid.len - 1] != grid.ids[i]) grid.ids[grid.len++] = grid.ids[i];
  }

  grid.neighbors = malloc((grid.len ? grid.len : 1) * sizeof *grid.neighbors);
  grid.degree = calloc(grid.len ? grid.len : 1, sizeof *grid.degree);
  if (!grid.neighbors || !grid.degree) abort();
  for (size_t i = 0; i < wires.len; i++) {
    size_t a = index_of(&grid, wires.data[i].a), b = index_of(&grid, wires.data[i].b);
    connect(&grid, a, b);
    connect(&grid, b, a);
  }
  free(wires.data);
  return grid;
}

static void free_grid(Grid *grid) {
  free(grid->ids);
  free(grid->neighbors);
  free(grid->degree);
}

static size_t bfs(const Grid *grid, long *dist) {
  size_t *queue = malloc(grid->len * sizeof *queue);
  if (!queue) abort();
  size_t head = 0, tail = 0, last = 0;
  for (size_t i = 0; i < grid->len; i++) {
    if (dist[i] == 0) queue[tail++] = i;
  }
  while (head < tail) {
    last = queue[head++];
    for (int k = 0; k < grid->degree[last]; k++) {
      size_t next = grid->neighbors[last][k];
      if (dist[next] >= 0) continue;
      dist[next] = dist[last] + 1;
      queue[tail++] = next;
    }
  }
  free(queue);
  return last;
}

static long *distances_from(const Grid *grid, size_t source) {
  long *dist = malloc(grid->len * sizeof *dist);
  if (!dist) abort();
  for (size_t i = 0; i < grid->len; i++) dist[i] = i == source ? 0 : -1;
  bfs(grid, dist);
  return dist;
}

static size_t find_center(const Grid *grid) {
  long *dist = malloc(grid->len * sizeof *dist);
  if (!dist) abort();
  for (size_t i = 0; i < grid->len; i++) dist[i] = grid->degree[i] < 4 ? 0 : -1;
  size_t center = bfs(grid, dist);
  free(dist);
  return center;
}

static long long part1(const Lines *lines) {
  Grid grid = build_grid(lines);
  long long id = grid.len ? grid.ids[find_center(&grid)] : 0;
  free_grid(&grid);
  return id;
}

typedef struct {
  long x, y;
} Point;

static Point *unfold(const Grid *grid) {
  size_t corner = 0;
  while (corner < grid->len && grid->degree[corner] != 2) corner++;
  if (corner == grid->len) abort();
  long *from_corner = distances_from(grid, corner);

  size_t other = corner;
  long side = LONG_MAX;
  for (size_t i = 0; i < grid->len; i++) {
    if (i != corner && grid->degree[i] == 2 && from_corner[i] < side) {
      other = i;
      side = from_corner[i];
    }
  }
  long *from_other = distances_from(grid, other);

  Point *points = malloc(grid->len * sizeof *points);
  if (!points) abort();
  for (size_t i = 0; i < grid->len; i++) {
    points[i] = (Point){(from_corner[i] - from_other[i] + side) / 2,
                        (from_corner[i] + from_other[i] - side) / 2};
  }
  free(from_corner);
  free(from_other);
  return points;
}

static Point orient(Point p, int k) {
  if (k & 4) p = (Point){p.y, p.x};
  if (k & 1) p.x = -p.x;
  if (k & 2) p.y = -p.y;
  return p;
}

typedef struct {
  long long id;
  Point at;
} Anchor;

typedef struct {
  Anchor anchors[3];
  long long query;
} Setup;

static const Setup SETUPS[] = {
    {{{1, {47, 30}}, {2, {29, 59}}, {3, {56, 35}}}, 2026},
    {{{1, {11, 20}}, {2, {10, 22}}, {3, {12, 20}}}, 7},
};

static Point place(const Grid *grid, const Setup *setup) {
  Point *points = unfold(grid);
  Point answer = {0, 0};
  for (int k = 0; k < 8; k++) {
    Point first = orient(points[index_of(grid, setup->anchors[0].id)], k);
    Point shift = {setup->anchors[0].at.x - first.x, setup->anchors[0].at.y - first.y};
    int fits = 1;
    for (int a = 1; a < 3; a++) {
      Point p = orient(points[index_of(grid, setup->anchors[a].id)], k);
      if (p.x + shift.x != setup->anchors[a].at.x || p.y + shift.y != setup->anchors[a].at.y) fits = 0;
    }
    if (fits) {
      Point q = orient(points[index_of(grid, setup->query)], k);
      answer = (Point){q.x + shift.x, q.y + shift.y};
      break;
    }
  }
  free(points);
  return answer;
}

static Point part2(const Lines *lines) {
  Grid grid = build_grid(lines);
  Point answer = {0, 0};
  for (size_t s = 0; s < sizeof SETUPS / sizeof *SETUPS; s++) {
    const Setup *setup = &SETUPS[s];
    int known = index_of(&grid, setup->query) < grid.len;
    for (int a = 0; a < 3; a++) known = known && index_of(&grid, setup->anchors[a].id) < grid.len;
    if (known) {
      answer = place(&grid, setup);
      break;
    }
  }
  free_grid(&grid);
  return answer;
}

int main(void) {
  Lines lines = read_lines(stdin);
  printf("part1: %lld\n", part1(&lines));
  Point p = part2(&lines);
  printf("part2: %ld,%ld\n", p.x, p.y);
  free_lines(&lines);
}
