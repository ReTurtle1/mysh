# mysh

A small Unix shell written from scratch in C. Built as a course project for CS 3502 (Operating Systems) at Kennesaw State University.

It prints a prompt, reads a line, and runs it the way a real shell does: `fork` a child, `exec` the program, `waitpid` for it to finish. On top of that it supports redirection, pipelines, and background jobs.

```
mysh> ls | grep mysh
mysh
mysh.c
mysh> sort < fruits.txt > sorted.txt
mysh> sleep 5 &
mysh> echo still responsive
still responsive
```

## Features

| Feature | Example |
|---|---|
| Run any program on `PATH` | `ls -l /home` |
| Built-in `cd` (defaults to `$HOME`) | `cd /tmp`, `cd` |
| Built-in `exit` (Ctrl-D also works) | `exit` |
| Output redirection (truncate) | `ls > out.txt` |
| Input redirection | `sort < fruits.txt` |
| Input and output redirection together | `sort < in.txt > out.txt` |
| Pipelines of any length | `cat file \| grep foo \| sort \| uniq -c` |
| Background jobs | `sleep 5 &` |

## Build and run

```
make
./mysh
```

Or without `make`:

```
gcc -Wall -Wextra -o mysh mysh.c
```

Tested on Linux (x86_64).

## How it works

**Main loop.** Print `mysh> `, flush stdout (needed when output is a pipe, since the prompt has no newline), read a line with `fgets`, strip the newline, and split it into tokens with `strtok`. An empty line just re-prompts.

**Built-ins.** `cd` and `exit` run in the shell process itself. `cd` has to, because a child's `chdir` would only change the child's working directory and vanish when it exits.

**Running a command.** The shell calls `fork`. The child calls `execvp` to replace itself with the requested program, and the parent calls `waitpid` to block until it finishes. If `execvp` fails, the child prints an error and exits so it never falls back into the shell loop.

**Redirection.** Before forking, the shell scans for `<` and `>`, records the filenames, and cuts them out of the argument list. In the child, it `open`s the file and uses `dup2` to copy it onto file descriptor 0 or 1 before `exec`. The program just reads or writes its usual descriptors and never knows they were rewired. The parent is never redirected.

**Pipelines.** For N commands the shell creates N-1 pipes and forks N children. Child *i* reads from pipe *i-1* (unless it is first) and writes to pipe *i* (unless it is last), then closes every pipe end it holds and execs. The parent also closes every pipe end, which matters: if the parent kept a write end open, the last reader would never see end-of-file and would hang. Then the parent waits on every child.

**Background jobs.** If the last token is `&`, it is removed and the parent skips `waitpid`. A `SIGCHLD` handler calls `waitpid(-1, NULL, WNOHANG)` in a loop to reap finished children so they don't linger as zombies.

## Known limitations

- Tokens are split on spaces only, so operators need spaces around them: `ls | wc`, not `ls|wc`.
- No quoting or escaping, so `echo "hello world"` passes the quotes through and splits on the space.
- Pipes cannot be combined with `<` or `>` in the same command.
- No job control (`fg`, `bg`, `jobs`), no Ctrl-C handling, no environment variable expansion, wildcards, or command history.
- Input lines are limited to 1023 characters and 63 arguments.

## What I'd do next

- Replace `strtok` with a tokenizer that understands quotes and operators without spaces
- Allow redirection on the first and last stages of a pipeline
- Handle `SIGINT` so Ctrl-C stops the foreground job instead of the shell
- Add `jobs` and `fg`

## Files

- `mysh.c`: the whole shell
- `Makefile`: build rules
- `.gitignore`: keeps the compiled binary out of the repo
