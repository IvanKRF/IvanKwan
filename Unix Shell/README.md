# s3: a Unix shell in C

A working Unix shell written from scratch in C on top of POSIX system calls (`fork`, `execvp`, `pipe`, `dup2`, `wait`, `termios`). It runs programs, redirects input and output, chains commands into pipelines and batches, and runs nested subshells. A bash-style line editor gives it history, cursor movement and tab completion.

```text
[/home/ivan/demo s3]$ cat < notes.txt | sort | head -3 > top.txt
[/home/ivan/demo s3]$ (cd src ; ls *.c) | wc -l
3
[/home/ivan/demo s3]$ echo "a ; b" ; sleep 10
a ; b
^C
[/home/ivan/demo s3]$
```

> Built with Gregory Tan for the second-year Software Systems module (Electronic & Information Engineering). See [Contributions](#contributions) for who built what.

## Highlights

- **Process control:** runs any program on `PATH`, waits for it, and reports failures without the shell exiting.
- **Pipelines of any length**, with per-stage redirection: `cat < in.txt | sort | uniq -c > out.txt`.
- **Redirection:** `<`, `>` and `>>`, including input and output on the same command in either order.
- **Batches and subshells:** `cmd1 ; cmd2`, plus nested `( … )` subshells that run in their own process and can be pipeline stages.
- **Line editor:** raw-mode terminal input with cursor movement, 100-entry command history and draft saving.
- **Tab completion** of file and directory names, bash-style.
- **Globbing:** `*`, `?` and `[...]` wildcards.
- **Double-quote handling:** quoted text stays together as one argument, and operators inside quotes are plain text.
- **Ctrl+C** stops the running program (including whole pipelines and subshells), not the shell.

## Build and run

Needs Linux (or WSL on Windows) and `gcc`.

```bash
gcc -Wall -Wextra -g s3main.c s3.c line_edit.c -o s3
./s3
```

Type `exit` to quit.

## File layout

| File | Responsibility |
|---|---|
| `s3main.c` | `main`: the interactive loop, or subshell mode when started with a command as `argv[1]` |
| `s3.c` | Prompt, parsing, `cd`, launching programs, redirection, pipelines, batches and subshells |
| `s3.h` | Shared constants, key codes and prototypes |
| `line_edit.c` | Raw-mode line editor: cursor movement, history and tab completion |

Only `read_line_edited` is exported from `line_edit.c`. Its helpers and state are `static`.

## Design

### Command flow

```
main → read_command_line → run_line
         run_line: check quotes and brackets, split on ';' (outside brackets and quotes)
           → run_single_command (for each segment):
               pipeline?     → launch_program_with_pipes
               subshell?     → launch_program on "s3 <inner commands>"
               redirection?  → launch_program_with_redirection
               cd?           → run_cd (in the shell process)
               otherwise     → launch_program
```

`parse_command_with_delimiter` splits on `;` or `|` while tracking bracket depth, so a `;` or `|` inside `( )` stays part of the subshell. Each command is then split into arguments at unquoted spaces by `parse_command` (see [Quotation handling](#quotation-handling)).

Every program the shell runs is started through one function, `child()`. Globbing and Ctrl+C handling are both implemented there, so they automatically work in plain commands, pipelines, redirections and subshells.

### Core features

**Running programs**
- Runs any program on `PATH` with arguments (`fork` + `execvp`), and waits for it to finish before showing the next prompt.
- An unknown command prints `execvp failed: No such file or directory`, and the shell carries on.

**Redirection**
- `cmd < file`, `cmd > file` (truncate) and `cmd >> file` (append). Output files are created with permissions `0644`.
- Redirection is set up in the child with `open` + `dup2`, so the shell's own input and output never change.

**`cd` built-in**
- `cd <dir>`, `cd` (goes to `$HOME`) and `cd -` (back to the previous directory).
- `cd` runs in the shell process itself, since a child's directory change would be lost when it exits.
- The prompt shows the current directory, built with `getcwd`.

**Pipelines**
- Any number of stages: `cat < t.txt | sort | head -3 | wc -l`.
- A stage can also redirect, e.g. `cat < in.txt | sort > out.txt`. A file redirection overrides that stage's pipe, as in bash.

**Batches**
- `cmd1 ; cmd2 ; cmd3` runs each command in order, and any command can be a pipeline. Empty segments (`ls ; ; pwd`) are skipped.

**Subshells**
- `(cd txt ; ls)` runs the inner commands in a separate process, so changes such as `cd` don't affect the parent shell: `(cd txt ; pwd) ; pwd` prints `txt` and then the original directory.
- Subshells nest (`echo a ; (echo b ; (echo c ; echo d))`) and can be pipeline stages (`(cd txt ; ls) | wc -l`).
- Unbalanced brackets are rejected before anything runs: `s3: syntax error: unmatched bracket`.

### Line editor

The terminal is switched to **raw mode** with `termios` (`ICANON` and `ECHO` off), so the shell reads one key at a time and draws the line itself, instead of receiving a finished line from `fgets`. The original settings are restored before each command runs, so programs such as `cat` behave normally.

The editor is only used when `isatty(STDIN_FILENO)` says input comes from a terminal. Piped or redirected input falls back to `fgets`, since there are no key presses to edit.

| Key | Action |
|---|---|
| Printable characters | Insert at the cursor |
| ← / → | Move the cursor |
| Backspace | Delete the character before the cursor |
| Delete | Delete the character under the cursor |
| ↑ / ↓ | Step through command history |
| Tab | Complete a file or directory name |
| Enter | Run the line |

- **Editing anywhere in the line.** Inserting and deleting shift the rest of the line with `memmove`, and the buffer always stays `'\0'`-terminated.
- **Redrawing.** After every key the line is redrawn with ANSI escape codes: `\r` (start of line), `\033[K` (clear) and `\033[nD` (move the cursor back).
- **History.** The last 100 commands are kept in a fixed 2D array. When it's full, the rows shift up with one `memmove` and the oldest entry is dropped. Empty lines and repeats of the previous command are not stored. A half-typed line is saved as a draft when you press ↑ and restored when you come back down past the newest entry. Recalled entries are copied into the line, so editing them never changes the stored history.
- **Escape sequences.** Arrow keys arrive as three bytes (`ESC [ A`). Delete arrives as four (`ESC [ 3 ~`), and the whole sequence is read so no stray `~` is inserted.

### Tab completion

Completes file and directory names, similar to bash:

| Situation | Result |
|---|---|
| One match | Completed, followed by `/` for a directory or a space for a file |
| Several matches sharing a longer prefix | Completed up to the common prefix: `cat txt/phr` → `cat txt/phrases` |
| Several matches, nothing to add | First Tab does nothing; a second Tab in a row lists the matches |
| No matches | Nothing happens |

- Works with paths: `cat txt/cal` searches `txt/` for names starting with `cal`. The word is split at its last `/` into a directory (opened with `opendir` / `readdir`) and a prefix to match (`strncmp`).
- Directories are detected with `stat` + `S_ISDIR`.
- At most 50 matches are stored. When there are more, the list shows `50 out of N matches shown` and nothing is filled in, since the common prefix of the stored subset might not be shared by the rest.
- Only the text before the cursor is used, so it also works mid-line.

### Combined redirection

A command can redirect its input and its output at the same time, in either order:

```bash
sort < in.txt > out.txt
sort > out.txt < in.txt
wc -l < in.txt >> counts.txt
cat < in.txt | sort > out.txt
```

`launch_program_with_redirection` scans the arguments once and records the input file (after `<`) and the output file (after `>` or `>>`, with an append flag) separately, removing each operator from the argument list. In the child, pipes are connected first, then `redirect_input` and `redirect_output` point stdin and stdout at the files, and only then does `child` call `execvp`. Because the two helpers only redirect and don't run the program themselves, both can apply to the same command, and a file redirection still overrides a pipe.

- An operator with no file after it (`sort <`) prints `error: no file given`, and nothing runs.
- A missing input file (`sort < nosuch > out.txt`) is reported by the child, and the shell carries on.

### Globbing

Wildcards are expanded into matching file names before the program runs:

| Pattern | Matches | Example |
|---|---|---|
| `*` | any characters | `ls *.c` → `ls line_edit.c s3.c s3main.c` |
| `?` | exactly one character | `echo s3.?` → `echo s3.c s3.h` |
| `[...]` | one of the listed characters | `echo s3[m.]*` → `echo s3.c s3.h s3main.c` |

A pattern that matches nothing is passed on unchanged (`echo nomatch*` prints `nomatch*`), like bash.

Expansion happens in `child()`, just before `execvp`, using the C library's `glob()`. The first word uses `GLOB_NOCHECK` (keep the word if nothing matches), and later words add `GLOB_APPEND`, so all the words build one combined argument list for `execvp`. No memory needs freeing, because `execvp` replaces the child process, and the child exits if it fails. The loop stops at the first `NULL` rather than at `argsc`, since redirection leaves `NULL`s in place of its operators.

### Quotation handling

Text inside double quotes is kept together as one argument, with the quote marks removed:

| Command | Result |
|---|---|
| `echo "Processing complete."` | `Processing complete.` |
| `echo "a   b" c` | two arguments, `a   b` and `c` (spaces inside quotes are kept) |
| `cd "my folder"` | changes into a folder whose name contains a space |
| `echo "a ; b" \| cat` | `a ; b`: `;`, `\|`, `<`, `>` and brackets inside quotes are plain text |
| `echo he"ll"o` | `hello` |

Every function that looks for a special character keeps an `in_quotes` flag that flips at each `"`, and ignores special characters while it is set. `has_unquoted` replaces `strchr` in the checks for redirection, pipes and batches, `parse_command_with_delimiter` doesn't split at a `;` or `|` inside quotes, and `brackets_balanced` ignores quoted brackets. `parse_command` doesn't use `strtok`, which splits at every space. Instead it walks the line with a read position and a write position in the same buffer, splitting only at unquoted spaces and skipping the quote marks, so each word is rebuilt in place without any allocation. A line with an odd number of quotes is rejected before anything runs: `s3: syntax error: unmatched quote`.

### Ctrl+C handling

Ctrl+C stops the program that is running, not the shell:

| Command, then Ctrl+C | Result |
|---|---|
| `sleep 10` | `sleep` stops and the prompt returns |
| `sleep 10 \| cat` | every stage of the pipeline stops |
| `(sleep 10 ; echo after)` | the whole subshell stops, so `after` is not printed |
| Ctrl+C at the prompt | ignored; the shell keeps running |

Ctrl+C makes the terminal send `SIGINT` to every process in the foreground: the shell and the program it is running. The interactive shell ignores it with `signal(SIGINT, SIG_IGN)` in `main`. A child inherits that setting through `fork` and keeps it across `execvp`, so `child()` restores the default (`SIG_DFL`) before running the program. A subshell's `s3` is started with a command argument and never reaches the `SIG_IGN` line in `main`, so Ctrl+C stops the whole subshell. `reap()` reads each child's exit status with `wait(&status)`, and when a child was stopped by `SIGINT` (`WIFSIGNALED` / `WTERMSIG`) it prints a newline, so the next prompt starts on its own line after `^C`.

## Error handling

- **Malformed pipelines don't hang.** Every early return from a launch function (an empty stage, or a redirection with no file name, e.g. `ls > | wc -l`) still closes the parent's pipe ends. Otherwise the next stage would never see end-of-file, and the shell would wait forever.
- **Unbalanced brackets and unmatched quotes** are rejected with a syntax error before any command runs.
- **Failed `exec`** prints the reason with `perror` and exits the child with status 1, so a failed child can never carry on as a second shell.
- **`cd` errors** (`No such file or directory`, `HOME not set`, `cd -` with no previous directory) are reported, and the directory is left unchanged.
- **Redirection errors** (e.g. a missing input file) are reported by the child, and the shell continues.
- **End of input** (the end of a piped or redirected command list) exits the shell with status 0.

## Testing

Every core feature was checked against expected output for a set of reference commands. The extensions were tested with commands such as:

- `sort < s3.h > out.txt` and `sort > out.txt < s3.h`
- `echo *.c` and `echo s3[m.]*`
- `echo "a ; b"` and `cd "my folder"`
- `sleep 10` + Ctrl+C, `sleep 10 | cat` + Ctrl+C, `(sleep 10 ; echo after)` + Ctrl+C

## Limitations

- **Fixed limits:** lines up to 1023 characters, 127 arguments per command, 100 history entries.
- **Operators need spaces around them** (`ls > out`, not `ls>out`).
- **Quoting:** only double quotes are supported, not single quotes (`'a b'`) or backslash escapes. Quoted wildcards still expand (`echo "*.h"` prints `s3.h`), because the quote marks are removed before `glob()` runs. A quoted operator on its own (`echo ">"`) is still treated as a redirection.
- **Globbing** doesn't apply to `cd` (it runs in the shell process, not through `child()`) or to redirection file names. `*` doesn't match hidden files, the same as bash.
- **Tab completion** covers file names only, not command names. Matches are listed in directory order (unsorted), and hidden files are offered for an empty prefix.
- **Ctrl+C** at the prompt doesn't clear the half-typed line, unlike bash. A pipeline stopped with Ctrl+C prints one blank line per stage.

## Contributions

Built as a pair. We first split each feature into sub-tasks and worked on them together, then moved to owning whole features each.

| Feature | Gregory | Ivan |
|---|:---:|:---:|
| Running programs | ✓ | ✓ |
| Redirection | ✓ | ✓ |
| `cd` built-in | | ✓ |
| Pipelines | ✓ | |
| Batches | ✓ | |
| Subshells | | ✓ |
| Line editor | ✓ | |
| Tab completion | ✓ | |
| Combined redirection | | ✓ |
| Globbing | | ✓ |
| Quotation handling | | ✓ |
| Ctrl+C handling | | ✓ |
