# Advent of Code

Advent of Code solutions, organized by year and language.

- `2026/c/`: plain C (C17), standard library only

## Starting a day

```sh
cd 2026/c
cp 0.c 1.c             # 0.c is the template
mkdir -p inputs/day1   # put the puzzle in inputs/day1/input and inputs/day1/example
./run 1 example
./run 1
```

`./run` builds with `make`. AddressSanitizer and UBSan are on by default; to build
without them, run `make -B CFLAGS="-std=c17 -O3"`.

Inputs are gitignored: the author of Advent of Code asks that they not be shared.
