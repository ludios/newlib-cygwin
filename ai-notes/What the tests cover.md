# What the tests cover

`./test-dll` runs four kinds of tests. Each finds things that the others don't:

- The programs in `prime/tests/`: 1076 tests, one topic each. Most of them also run on Linux, which shows that they expect the right thing. About 70 % are of the kind `FIX` or `RARE`: they fail with the official DLL, a `RARE` one only sometimes.
- `random`: does random things with pipes, FIFOs, sockets, ptys and locks in several processes, and prints what happened. It has no threads within a process, because the order of what they do isn't the same each time. The output must be the same as on Linux. Run more of it after a big change, e.g. `./test-dll random 1000 10000`. If a number shows a difference, it does so again when repeated, unless it is a race.
- `programs`: tmux, ssh, vim, bash, git, httpd etc., in terminals, with several Windows programs. Two of the 59 are skipped on Cygwin, because it no longer offers Python 2.7, and its `pinentry` opens a window.
- `winsup`: Cygwin's own test suite, which knows little about what this fork changes, but much about the rest.

To run `programs.py` on Linux, use `nix-shell -p vim gnupg apacheHttpd ruby expect screen autossh dash netcat-openbsd pinentry-curs xz less nano --run "python3 prime/tests/programs.py"`, with `HTTPD_MODULES` set to the directory `modules` of the package apacheHttpd.

## How much one can rely on them

Measured with dd5cc6b97191, on 2026-12-31, before the fixes in newlib with their 306 tests:

- **Coverage:** of the 1179 lines with code that the fork had changed in the DLL, 1134 (96 %) run in the tests. With `test-pty`, which they replace, it was 64 %. What doesn't run is mostly the handling of errors that Windows hardly ever reports, such as a lack of memory.
- **Breaking it on purpose:** of 198 DLLs that each lack one fix, or a part of one, the tests notice 165. The others are listed below.

So if all tests pass, a change has probably broken nothing that a program would notice each time. They tell much less about races of a few microseconds, and little about the speed. After a change to locking, or to the order in which things are closed, also run the test in question a few hundred times, with several at once, e.g. in a shell of the test Cygwin: `for i in {1..12}; do ./pty -n 60 reopen_used_slave & done; wait`. That is how the last bug was found: with 12 at once, 2 % of the runs failed, and with one at a time, none did.

What they don't notice:

- Races that need an unlucky moment of a few microseconds: 05b85c7db1ba (the first hunk in `open()`), 15c5fb08d1f9, 2e10ad452930, 43b586329d35 (the order of closing), 4d16b26e885d, 4f277761eed4 (looking again after `DuplicateHandle()`), 58f0b12827a3 (freeing `fc_handler`), 5ba93c3a6afa (freeing `rabuf`), 650e0b4ab0fa, 77c1e86e77a6, 7c9cd23f6a4a, 83e10cb734f4 (waiting for `master_fwd_thread`), 8e8b9a28a59c (`lock_console_of_pty()`), 9077ff397637 (when `drop_events()` is called), 9ddc8cf71642 (`LOCK_EVENTS` in `try_connect()`, and `FIONBIO` in `af_local_connect()`), a2ec66037eb3, b5b72f230164, cf22b0335152 (looking once per second), d91a7a09f1a5, ea2baffb16b3, f44defdc06a3.
- What needs a failure that is hard to cause: ec3458c065fe (`dup()` of a socket), 68218a01b169 (closing a pty in gdb), 9d84c223fe17 (using freed memory which still has the right contents).
- c8dfdef6320e: it only avoids waking up other processes.
- What makes no difference by itself, because other commits also do it, or because it only changes comments, debugging information, or code that never mattered: 09fffbe8dfac, 484491be1aa1, 50f6d71a4c00, 544526663ba8, d6a405cec599, ed37907040d0.

Not tested at all: the installer, and terminals of programs with different DLLs (for both, see [Replacing the DLL while programs use it](Replacing%20the%20DLL%20while%20programs%20use%20it.md)), other versions of Windows, a pty master in a Windows service, and gdb with a program that uses a pty. Most tests of `/dev/dsp` need a sound card, which the VM usually lacks (see [Testing a DLL and known bugs](Testing%20a%20DLL%20and%20known%20bugs.md)), so they are skipped.

Also skipped: `cygserver false_server`, `acl two_entries_of_owner` and `inet udp_hops` only work elevated. After `./test-dll cygserver`, run the first one with `cd prime/bugs; ADMIN=1 ./run -c './cygserver false_server'`, and the others likewise. They must say "ok", not "skipped".

## How this was measured

Coverage: compile the files that the fork changes with `-fsanitize-coverage=trace-pc -fno-optimize-sibling-calls`, i.e. add lines such as `pty_CFLAGS=...` to `winsup/cygwin/Makefile.am`. Write `__sanitizer_cov_trace_pc()` in `init.cc`, which is not one of these files. It sets a byte, at the offset of `__builtin_return_address (0)` in the DLL, in a file that all processes map. The offsets of the calls and their lines are in `objdump -d -l` of the unstripped DLL, and `git diff -U0 81b36b7f0f3a` tells which lines the fork has changed.

Breaking it: for each commit, undo it with `git diff COMMIT COMMIT~ | git apply -3` in a clone, or remove one hunk if that conflicts, build, and run the programs of that area. To do that for several DLLs at once, give each clone a Cygwin of its own with `TEST_ROOT` (`./test-dll -h`). Six at once in a VM with 8 CPUs work well. With more, the tests of timing fail for no reason.
