# Shell

A small Unix shell written in C99 for POSIX/Linux (part of OSN-MP1).

## Build and run

```sh
make           # builds shell.out
./shell.out    # the directory you start in becomes "~"
make clean     # removes objects and binary
```

Requires `gcc` and `make`. To run the tests you also need `expect`.

## Features

| Command / syntax | What it does |
|---|---|
| `hop [dir ...]` | Change directory. Accepts `~`, `.`, `..`, `-` and paths; no argument goes to `~` |
| `reveal [-a] [-l] [dir]` | List a directory, sorted. `-a` includes hidden files; `-l` prints one name per line |
| `log` / `log purge` / `log execute N` | Show, clear or re-run (1 = newest) the last 15 commands, saved in `~/.shell_history` |
| `activities` | List background jobs with their state (Running/Stopped) |
| `ping <pid> <signal>` | Send `signal % 32` to a process |
| `fg [job]` / `bg [job]` | Bring a job to the foreground, or resume it in the background |
| `cmd < in`, `> out`, `>> out` | Input, output and append redirection |
| `a \| b \| c` | Pipelines (up to 10 commands) |
| `a ; b` | Run commands one after another |
| `cmd &` | Run a single command in the background |
| Ctrl-C / Ctrl-Z / Ctrl-D | Interrupt / stop the foreground job / log out |

Anything else runs as an external program through `execvp`.

## Limitations

- `&&` is not supported (it gives `Invalid Syntax!`).
- No quoting, globbing or variable expansion.
- Operators must be surrounded by spaces (`ls | wc`, not `ls|wc`).
- Pipelines can't run in the background. Only `reveal` can be used as a built-in in a pipeline, and only as its first command.

## Layout

```
src/main.c        main loop and command dispatcher (activities, ping, fg, bg)
src/parser.c      tokenizer and syntax checker
src/intrinsics.c  hop, reveal, log
src/executor.c    fork/exec, redirection, pipelines
src/bg_jobs.c     background job table
src/signals.c     SIGINT/SIGTSTP/SIGCHLD handlers
src/prompt.c      <user@host:path> prompt
include/          headers
shell.tcl         Expect test suite
info.txt          full technical documentation
```

## Tests

```sh
expect shell.tcl            # VERBOSE=1 shows the shell's output
```

Current result: 78/80 pass. The 2 failing tests are "job completion" and "log execute with pipes"; `info.txt` explains why. The tests write to your real `~/.shell_history`.
