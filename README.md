# Cygwin with faster terminals

The branch `prime` is Cygwin's development version (`main`) plus the fixes listed below. Only `cygwin1.dll` differs, so that is the only file that you build and install.

## 1. Build it, on Linux

	./build-dll

This needs Docker, and nothing else. It takes a few minutes the first time, and seconds after a small change. The result is the directory `dist/`.

## 2. Install it, on Windows

1. Copy the directory `dist/` to the Windows machine.
2. Close all Cygwin programs, also mintty.
3. Double-click `install.cmd` in `dist/`. It asks for administrator rights.

The script finds your Cygwin by itself, whether it is in `C:\cygwin64`, `C:\cygwin`, or elsewhere. If it doesn't, give it the directory: `install.cmd D:\cygwin64`. It shows which programs still use Cygwin, if any, and can end them. It keeps the DLL that it replaces, and puts it back by itself if Cygwin programs don't start with the new one.

To check that the fixes work, run `test/test-pty.exe` from `dist/` in a Cygwin terminal. It takes about 10 seconds; without the fixes, all five of its checks fail.

To check which DLL you have, run `uname -r`. For this one, it prints something like `3.7.0-dev-704-g83e10cb734f4.x86_64`: the last part is the commit that it was built from.

## Undo it

Close all Cygwin programs, then double-click `undo.cmd` in `dist/`. It puts back the DLL that the last installation replaced, `bin\cygwin1-previous.dll`. If Cygwin's setup has installed a newer DLL since then, it asks first. To get an official DLL instead, reinstall the package `cygwin` with Cygwin's setup.

## Later

- **Cygwin's setup** installs an official DLL again whenever it updates the package `cygwin`. Double-click `install.cmd` again after that.
- **To get the newest changes from Cygwin:** `git fetch && git rebase origin/main`, then build and install again. If the installer says that the installed Cygwin is newer than this DLL, do this first.

## What is different

- Programs that wait for keys with `select()` or `poll()`, such as bash and vim, notice a key after 0.1 ms on average instead of 14. While they wait, they don't use any CPU time; before, each idle bash woke up 64 times per second.
- After a program had waited for input on one descriptor of a terminal and for output on another, Windows programs in that terminal got no keyboard input until the first program ended. Now they do.
- Output goes through a pty at 55 MB/s instead of 5, if the terminal keeps up.
- Programs that run others in a pty, such as tmux, screen and sshd, notice output within 1 ms instead of up to 15, if it comes within 24 ms after they started to wait, as the echo of a key does. After that, it is up to 15 ms as before.
- A terminal that is closed or killed during a flood of output, or after Ctrl+S, doesn't hang anymore.

`git log origin/main..prime` has the details.
