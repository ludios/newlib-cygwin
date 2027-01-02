# Programs that show bugs of Cygwin

These show the bugs that [Known bugs in winsup](../../ai-notes/Known%20bugs%20in%20winsup.md) lists. Each directory is about one source file. Its `bugs.md` has the cause of each bug, an example, an idea for a fix, the command, and what the program printed with the DLL of 235c9b06c8e2. Line numbers are of that commit, too.

A program prints a line that begins with `BUG` if the bug is there, and `ok` if not. To run one, on Linux, with the DLL that you have built:

	./build-dll && ./test-dll libc     # puts the DLL into the Cygwin of the tests
	cd prime/bugs
	./run signal/sigaltstack.c

The comment at the top of `run` explains it. Agents wrote these programs in a day, so they are less careful than those in `prime/tests`:

- Some races need several runs, or a busy machine.
- Some need more packages than `./test-dll` installs, e.g. attr or gdb, or an empty FAT32 disk as `F:`, a sound card, or COM1 connected to COM2.
- Some scripts change files in `/etc` of the Cygwin that they run in, or make a second Cygwin in its `/tmp`.
- Those in `utils-*` run the programs of the official packages, except `setfacl` and `cygpath`. To try a fix in one, build it in the container of `./build-dll`, and copy it there with `./run -p`.
- What they printed contains the path of the Cygwin that they ran in, e.g. `C:\b\mount`.
- Programs that don't use Windows functions also run on Linux, and print `ok` there: `gcc -D_GNU_SOURCE`.

If you fix a bug, make a test in `prime/tests` from its program, then delete the program, its part of `bugs.md` and its entry in the list. Don't rely on an `ok` of the program alone: a race can be there and not show, so the bug that aio/uaf.c shows was once taken for fixed.
