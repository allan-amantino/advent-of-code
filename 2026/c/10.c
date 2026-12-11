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
#include <stdint.h>

#define INF (LLONG_MAX / 4)
#define EMPTY UINT64_MAX

typedef struct {
  char *tiles;
  long height, width;
} Region;

static Region read_region(char **rows, long height) {
  Region region = {NULL, height, 0};
  for (long r = 0; r < height; r++) {
    long width = (long)strlen(rows[r]);
    if (width > region.width) region.width = width;
  }
  region.tiles = malloc((size_t)(height * region.width));
  if (!region.tiles) abort();
  memset(region.tiles, '#', (size_t)(height * region.width));
  for (long r = 0; r < height; r++) memcpy(region.tiles + r * region.width, rows[r], strlen(rows[r]));
  return region;
}

static size_t area(const Region *region) { return (size_t)(region->height * region->width); }

static int step(const Region *region, size_t cell, int d, size_t *next) {
  static const long DR[4] = {-1, 1, 0, 0}, DC[4] = {0, 0, -1, 1};
  long r = (long)cell / region->width + DR[d], c = (long)cell % region->width + DC[d];
  if (r < 0 || r >= region->height || c < 0 || c >= region->width) return 0;
  *next = (size_t)(r * region->width + c);
  return region->tiles[*next] != '#';
}

typedef struct {
  uint64_t *data;
  size_t len, cap;
} Stack;

static void push(Stack *stack, uint64_t value) {
  if (stack->len == stack->cap) {
    stack->cap = stack->cap ? stack->cap * 2 : 16;
    stack->data = realloc(stack->data, stack->cap * sizeof *stack->data);
    if (!stack->data) abort();
  }
  stack->data[stack->len++] = value;
}

static void bfs(const Region *region, size_t start, long long *dist) {
  size_t total = area(region), tail = 0;
  size_t *queue = malloc(total * sizeof *queue);
  if (!queue) abort();
  for (size_t i = 0; i < total; i++) dist[i] = INF;

  dist[start] = 0;
  queue[tail++] = start;
  for (size_t head = 0; head < tail; head++)
    for (int d = 0; d < 4; d++) {
      size_t next;
      if (step(region, queue[head], d, &next) && dist[next] == INF) {
        dist[next] = dist[queue[head]] + 1;
        queue[tail++] = next;
      }
    }
  free(queue);
}

static long long assign(const long long *cost, size_t n, size_t m) {
  long long *u = calloc(n + 1, sizeof *u), *v = calloc(m + 1, sizeof *v);
  long long *minv = malloc((m + 1) * sizeof *minv);
  size_t *match = calloc(m + 1, sizeof *match), *way = calloc(m + 1, sizeof *way);
  char *used = malloc(m + 1);
  if (!u || !v || !minv || !match || !way || !used) abort();

  for (size_t i = 1; i <= n; i++) {
    match[0] = i;
    size_t j0 = 0;
    for (size_t j = 0; j <= m; j++) minv[j] = INF, used[j] = 0;
    do {
      used[j0] = 1;
      size_t i0 = match[j0], j1 = 0;
      long long delta = INF;
      for (size_t j = 1; j <= m; j++) {
        if (used[j]) continue;
        long long reduced = cost[(i0 - 1) * m + (j - 1)] - u[i0] - v[j];
        if (reduced < minv[j]) minv[j] = reduced, way[j] = j0;
        if (minv[j] < delta) delta = minv[j], j1 = j;
      }
      if (j1 == 0 || delta >= INF / 2) abort();
      for (size_t j = 0; j <= m; j++) {
        if (used[j]) u[match[j]] += delta, v[j] -= delta;
        else minv[j] -= delta;
      }
      j0 = j1;
    } while (match[j0] != 0);
    do {
      size_t j1 = way[j0];
      match[j0] = match[j1];
      j0 = j1;
    } while (j0 != 0);
  }

  long long total = 0;
  for (size_t j = 1; j <= m; j++)
    if (match[j]) total += cost[(match[j] - 1) * m + (j - 1)];

  free(u);
  free(v);
  free(minv);
  free(match);
  free(way);
  free(used);
  return total;
}

static long long fewest_moves(const Region *region) {
  Stack robots = {0}, shelters = {0};
  size_t total = area(region);
  for (size_t cell = 0; cell < total; cell++) {
    if (region->tiles[cell] == '@') push(&robots, cell);
    else if (region->tiles[cell] == 'S') push(&shelters, cell);
  }
  if (robots.len == 0 || robots.len > shelters.len) abort();

  long long *dist = malloc(total * sizeof *dist);
  long long *cost = malloc(robots.len * shelters.len * sizeof *cost);
  if (!dist || !cost) abort();
  for (size_t i = 0; i < robots.len; i++) {
    bfs(region, robots.data[i], dist);
    for (size_t j = 0; j < shelters.len; j++) cost[i * shelters.len + j] = dist[shelters.data[j]];
  }

  long long moves = assign(cost, robots.len, shelters.len);
  free(dist);
  free(cost);
  free(robots.data);
  free(shelters.data);
  return moves;
}

typedef struct {
  size_t count, *move;
  long long *dist;
  unsigned shift, bits;
} Robot;

static Robot automaton(const Region *region, size_t start, size_t *local) {
  Robot robot = {0};
  size_t *cells = malloc(area(region) * sizeof *cells);
  if (!cells) abort();
  local[start] = 0;
  cells[robot.count++] = start;
  for (size_t head = 0; head < robot.count; head++)
    for (int d = 0; d < 4; d++) {
      size_t next;
      if (step(region, cells[head], d, &next) && local[next] == SIZE_MAX) {
        local[next] = robot.count;
        cells[robot.count++] = next;
      }
    }

  robot.move = malloc(robot.count * 4 * sizeof *robot.move);
  robot.dist = malloc(robot.count * sizeof *robot.dist);
  size_t *queue = malloc(robot.count * sizeof *queue), tail = 0;
  if (!robot.move || !robot.dist || !queue) abort();
  for (size_t id = 0; id < robot.count; id++) {
    for (int d = 0; d < 4; d++) {
      size_t next;
      robot.move[id * 4 + (size_t)d] = step(region, cells[id], d, &next) ? local[next] : id;
    }
    robot.dist[id] = INF;
    if (region->tiles[cells[id]] == 'S') robot.dist[id] = 0, queue[tail++] = id;
  }
  for (size_t head = 0; head < tail; head++)
    for (size_t d = 0; d < 4; d++) {
      size_t next = robot.move[queue[head] * 4 + d];
      if (robot.dist[next] == INF) {
        robot.dist[next] = robot.dist[queue[head]] + 1;
        queue[tail++] = next;
      }
    }
  if (robot.dist[0] == INF) abort();

  while (((size_t)1 << robot.bits) < robot.count) robot.bits++;
  for (size_t id = 0; id < robot.count; id++) local[cells[id]] = SIZE_MAX;
  free(cells);
  free(queue);
  return robot;
}

static size_t where(const Robot *robot, uint64_t state) {
  return (size_t)((state >> robot->shift) & ((UINT64_C(1) << robot->bits) - 1));
}

static long long heuristic(const Robot *robots, size_t n, uint64_t state) {
  long long worst = 0;
  for (size_t i = 0; i < n; i++) {
    long long d = robots[i].dist[where(&robots[i], state)];
    if (d > worst) worst = d;
  }
  return worst;
}

static uint64_t broadcast(const Robot *robots, size_t n, uint64_t state, size_t d) {
  uint64_t next = 0;
  for (size_t i = 0; i < n; i++)
    next |= (uint64_t)robots[i].move[where(&robots[i], state) * 4 + d] << robots[i].shift;
  return next;
}

typedef struct {
  uint64_t *keys;
  long long *cost;
  size_t cap, len;
} Map;

static size_t probe(const Map *map, uint64_t key) {
  uint64_t h = key * UINT64_C(0x9E3779B97F4A7C15);
  size_t i = (size_t)(h ^ (h >> 31)) & (map->cap - 1);
  while (map->keys[i] != EMPTY && map->keys[i] != key) i = (i + 1) & (map->cap - 1);
  return i;
}

static long long *slot(Map *map, uint64_t key) {
  if (2 * (map->len + 1) > map->cap) {
    Map bigger = {NULL, NULL, map->cap ? map->cap * 2 : 1024, map->len};
    bigger.keys = malloc(bigger.cap * sizeof *bigger.keys);
    bigger.cost = malloc(bigger.cap * sizeof *bigger.cost);
    if (!bigger.keys || !bigger.cost) abort();
    for (size_t i = 0; i < bigger.cap; i++) bigger.keys[i] = EMPTY;
    for (size_t i = 0; i < map->cap; i++) {
      if (map->keys[i] == EMPTY) continue;
      size_t j = probe(&bigger, map->keys[i]);
      bigger.keys[j] = map->keys[i];
      bigger.cost[j] = map->cost[i];
    }
    free(map->keys);
    free(map->cost);
    *map = bigger;
  }
  size_t i = probe(map, key);
  if (map->keys[i] == EMPTY) {
    map->keys[i] = key;
    map->cost[i] = INF;
    map->len++;
  }
  return &map->cost[i];
}

static long long search(const Robot *robots, size_t n) {
  Map best = {0};
  Stack open[3] = {{0}};
  long long f = heuristic(robots, n, 0), answer = -1;
  *slot(&best, 0) = 0;
  push(&open[f % 3], 0);

  for (; answer < 0 && (open[0].len || open[1].len || open[2].len); f++) {
    Stack *bucket = &open[f % 3];
    while (answer < 0 && bucket->len) {
      uint64_t state = bucket->data[--bucket->len];
      long long h = heuristic(robots, n, state), g = f - h;
      if (*slot(&best, state) < g) continue;
      if (h == 0) {
        answer = g;
        continue;
      }
      for (size_t d = 0; d < 4; d++) {
        uint64_t next = broadcast(robots, n, state, d);
        long long *cost = slot(&best, next);
        if (g + 1 < *cost) {
          *cost = g + 1;
          push(&open[(g + 1 + heuristic(robots, n, next)) % 3], next);
        }
      }
    }
  }

  free(best.keys);
  free(best.cost);
  for (int i = 0; i < 3; i++) free(open[i].data);
  if (answer < 0) abort();
  return answer;
}

static long long fewest_broadcasts(const Region *region) {
  size_t total = area(region), n = 0;
  size_t *local = malloc(total * sizeof *local);
  Robot *robots = malloc(total * sizeof *robots);
  if (!local || !robots) abort();
  for (size_t i = 0; i < total; i++) local[i] = SIZE_MAX;

  unsigned shift = 0;
  for (size_t cell = 0; cell < total; cell++) {
    if (region->tiles[cell] != '@') continue;
    robots[n] = automaton(region, cell, local);
    robots[n].shift = shift;
    shift += robots[n++].bits;
    if (shift > 63) abort();
  }

  long long answer = search(robots, n);
  for (size_t i = 0; i < n; i++) {
    free(robots[i].move);
    free(robots[i].dist);
  }
  free(robots);
  free(local);
  return answer;
}

static long long product(const Lines *lines, long long (*solve)(const Region *)) {
  long long result = 1;
  size_t i = 0;
  while (i < lines->len) {
    while (i < lines->len && lines->data[i][0] == '\0') i++;
    if (i == lines->len) break;
    size_t first = i;
    while (i < lines->len && lines->data[i][0] != '\0') i++;
    Region region = read_region(lines->data + first, (long)(i - first));
    long long value = solve(&region);
    free(region.tiles);
    if (__builtin_mul_overflow(result, value, &result)) abort();
  }
  return result;
}

int main(void) {
  Lines lines = read_lines(stdin);
  printf("part1: %lld\n", product(&lines, fewest_moves));
  printf("part2: %lld\n", product(&lines, fewest_broadcasts));
  free_lines(&lines);
}
