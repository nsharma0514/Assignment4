# Assignment 4

Naman Sharma  
A20595474

Video link: https://www.loom.com/share/af4f6b69787d49b9981e64ca94bc2165

This assignment implements a **real B+ tree** with:
- Configurable order via `--order N` (min 3).
- **Insert** (with leaf/internal splits + upward propagation).
- **Search** (exact key).
- **Print** (in-order via leaf-level linked list).

# Build & Run 
make
./bpt_cli --order 4

## Example
```
B+ Tree CLI (order=4). Type 'help' for commands.
> insert 10 hello
OK
> insert 3 cat
OK
> insert 42 world
OK
> search 10
10 => hello
> print
[3:cat] [10:hello] [42:world]
> exit
Bye!
```

## Files
- `bpt.h` — Public API and node definitions
- `bpt.c` — B+ tree implementation (insert/search/print/destroy)
- `main.c` — Simple REPL CLI
- `Makefile` — Build helper
- `test_basic.sh` — Smoke test

## Design (brief)
- **Order (m):** max children per internal node = `m`, max keys = `m-1`.
- **Leaf split:** split around median; link leaves with `next` pointer; **promote right leaf’s first key** to parent.
- **Internal split:** move `middle key` up to parent; left/right children stay below.

