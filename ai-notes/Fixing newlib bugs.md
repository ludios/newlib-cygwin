# Fixing newlib bugs

Work in progress since 2026-12-31. The user's request: "please fix ~everything that doesn't conflict with glibc. please work off a todo/handoff file and re-read after every compaction. if something is way too tricky to get right, skip". This is that file. Read it again after every compaction, and keep it up to date.

An earlier search in 41 suspicious newlib files found 184 bugs, 180 of which affect Cygwin. `~/.cache/newlib-fix/bugs/all-bugs.md` describes them, with a number for each (a copy of `/tmp/newlib-bugs`).

## How

- `~/.cache/newlib-fix/BRIEF.md` tells the agents how to work. Each group of bugs has a copy of the repository, `copies/NAME`, on a branch NAME that starts at 1b838fa2e1b8, its notes in `notes/NAME.md`, and its own new test programs in `prime/tests/`. `newcopy`, `xtest` and `ltest` in the same directory explain themselves.
- When a group is finished: read its whole diff critically, fix what is wrong, then apply its commits here one by one, with `git format-patch` and `git apply --cached` as AGENTS.md says, because other sessions commit here, too.
- At the end, with everything together: `./build-dll`, `./test-dll`, `./test-dll -o` for the new programs, then `review-commits 1b838fa2e1b8..LAST` (once), and fix what is worth it.
- Then update `README.md` (it says that all changes are in `winsup/cygwin/`; so does AGENTS.md), "What the tests cover.md" (the number of tests), and turn this file into a list of the newlib bugs that are left, and why.

- Put the finished groups together in `copies/all` first (`git cherry-pick 1b838fa2e1b8..GROUP` there, after `git fetch ../GROUP GROUP`), and run `./build-dll` and `./test-dll` there. Only then apply everything here. Done: ./test-dll passed there with everything, and 169 commits are applied here (53520324e..07b4d9d9a). review-commits runs since 12:40 UTC in four ranges (53520324e587..e195738c2945, 646eb7440564..21231c7ffda2, e195738c2945..646eb7440564, 21231c7ffda2..07b4d9d9acdb; results in ~/.ai-code-reviews). The documentation is committed (README.md, AGENTS.md, "Known bugs in newlib.md", "What the tests cover.md"). The reviews are done, and what is worth fixing is fixed in ~/.cache/newlib-fix/copies/all, branch review (31 commits, 8e2d4cd67..20edb2304). Next: ./test-dll there (started 14:40 UTC), apply-all 8e2d4cd67, update the documentation, delete this file, clean up (see the end).

## Groups

| Group | Bugs | Tests | State |
|---|---|---|---|
| wscanf | 1-21 | scanf.c, wscanf.c | reviewed, in copies/all; skipped 18 (strtof itself rounds twice) |
| printf | 22-35 | printf.c | reviewed, in copies/all; skipped 30 (not on Cygwin) |
| strtod | 36-56 | strtod.c | reviewed, in copies/all; none skipped, but strtof still rounds twice (18) |
| complex | 57-74 | complex.c | reviewed, in copies/all |
| dbm | 83-106 | dbm.c | reviewed, in copies/all; none skipped, but errors in the middle of a split can still lose records |
| streams | 119-139 | streams.c | reviewed, in copies/all; skipped 131, 135 (glibc does the same) |
| strftime | 140-160 | strftime.c, ecvt.c | reviewed, in copies/all; skipped 151, 152 (glibc does the same) |
| wordexp | 161-173 | wordexp.c, popen.c | reviewed, in copies/all; none skipped. Also popen()'s deadlock with fork(), and in the main session: errno = 0 in cwdstuff::get(), pthread_timedjoin_np() |
| small | 75-82, 107-118, 174-184 | libm.c, argz.c, xdr.c, libc.c | done and tested, not applied here yet |

## Decisions

- Skipped, because they don't affect Cygwin: 30, 56, 76, 124.
- Skipped, because glibc does the same: 177, 180-182 (its xdr_rec.c, up to 2.31).
- The main session started the agents of the table at 11:05 UTC on 2026-12-31, with the Agent tool. `SendMessage` reaches them as long as that session lives.

## Clean up at the end

- In the VM: `C:\Temp\newlib-fix` and `C:\Temp\newlib-bugs`.
- Here: `~/.cache/newlib-fix/copies` and the build directories in `~/.cache/newlib-cygwin-build/*newlib-fix*`. Keep `~/.cache/newlib-fix/{bugs,notes}`.
