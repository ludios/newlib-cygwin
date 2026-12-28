A personal fork of [newlib-cygwin](https://sourceware.org/git/?p=newlib-cygwin.git), the source code of [Cygwin](https://cygwin.com/). It makes terminals faster, and fixes some hangs in them.

The changes were written by an LLM, Claude Opus 5.6. Use at your own risk.

The branch `prime` is upstream's development version (`main`) plus these changes. They are all in `cygwin1.dll`, so that is the only file that you build and install. It is for 64-bit Cygwin, not for MSYS2.

Speed:

- Programs that wait for keys with `select()` or `poll()`, such as bash and vim, notice a key after 0.1 ms on average instead of 14 ms.
    - While they wait, they wake up once per second instead of 64 times, so idle shells use less CPU time.
- Programs that run others in a pty, such as tmux, screen and sshd, notice output after ~1 ms instead of up to 15 ms.
    - This only applies to output that comes within 24 ms after they started to wait, as the echo of a key does. After that, it is up to 15 ms, as in upstream.
- Output goes through a pty at ~55 MB/s (if the terminal keeps up) instead of 5 MB/s.

Bug fixes:

- A terminal that is closed or killed during a flood of output, or after Ctrl+S, no longer hangs. In upstream, not even SIGKILL ends it.
- Windows programs no longer lose their keyboard input. In upstream, they get none after another program in the same terminal has done one of these things, until that program ends:
    - It left `read()` with `longjmp()` after a signal. For example, dash does that after Ctrl+C at its prompt.
    - It cancelled a thread that was in `read()`.
    - It waited for input on one descriptor and for output on another.
- `select()`, `poll()`, `read()`, `write()`, `recv()` and other functions no longer use freed memory after another thread closes the descriptor that they work with. In upstream, that can crash the program or damage its memory. With a FIFO, a console, a timerfd or `/dev/dsp`, it is still possible if the other thread closes it at the very moment when one of them looks at it.
- `poll()` reports POLLNVAL for a descriptor that isn't open, or that another thread closes in the meantime. In upstream, it waits forever, fails or crashes in some of these cases.
- If a thread waits in `recv()`, `accept()`, `poll()` etc. while another one closes the socket, it notices at once. In upstream, it often keeps waiting, because it uses handles that Windows has given to something else by then. That can also make other sockets hang.
- `close()` on a Unix domain socket no longer hangs if another thread is in `connect()` and the server doesn't accept the connection.
- `dup3()` with invalid flags no longer makes other threads hang when they open or close something.

The [commit messages](https://github.com/ludios/newlib-cygwin/commits/prime) have the details, and the [notes](ai-notes/Testing%20a%20DLL%20and%20known%20bugs.md) list the bugs that are left. None of this has been sent upstream.

## 1. Build it, on Linux

	./build-dll

This needs Docker, and nothing else. It takes a few minutes the first time, and seconds after a small change. The result is the directory `dist/`.

## 2. Install it, on Windows

1. Copy the directory `dist/` to the Windows machine.
2. Close all Cygwin programs, also mintty.
3. Double-click `install.cmd` in `dist/`. It asks for administrator rights.

The script finds your Cygwin by itself, whether it is in `C:\cygwin64`, `C:\cygwin`, or elsewhere. If it doesn't, give it the directory: `install.cmd D:\cygwin64`. It shows which programs still use Cygwin, if any, and can end them. It keeps the DLL that it replaces, and puts it back by itself if Cygwin programs don't start with the new one.

To check that the fixes work, run `test/test-pty.exe` from `dist/` in a Cygwin terminal. It takes about 14 seconds; without the fixes, all thirteen of its checks fail.

To check which DLL you have, run `uname -r`. For this one, it prints something like `3.7.0-dev-704-g83e10cb734f4.x86_64`: the last part is the commit that it was built from.

## Undo it

Close all Cygwin programs, then double-click `undo.cmd` in `dist/`. It puts back the DLL that the last installation replaced, `bin\cygwin1-previous.dll`. If Cygwin's setup has installed a newer DLL since then, it asks first. To get an official DLL instead, reinstall the package `cygwin` with Cygwin's setup.

## Later

- **Cygwin's setup** installs an official DLL again whenever it updates the package `cygwin`. Double-click `install.cmd` again after that.
- **To get the newest changes from Cygwin:** `git pull --rebase https://sourceware.org/git/newlib-cygwin.git main`, then build and install again. If the installer says that the installed Cygwin is newer than this DLL, do this first.
