# Bugs found in winsup/utils/mingw/bloda.cc

[README.md](../README.md) explains this.

## cygcheck -s never ends with low integrity: get_module_list() loops as long as EnumDeviceDrivers() fails

- Line 142, low, ran on Windows.
- Problem: The loop in get_module_list() takes every failure of EnumDeviceDrivers() to mean that the buffer is too small, and tries again. In a process with low integrity (a sandbox), the call always fails and never sets the needed size. So the loop runs forever with 100% CPU, and the rest of the report (services, packages) never comes.
- Example: Run cygcheck -s in a process with low integrity, e.g. after icacls cygcheck.exe /setintegritylevel Low. Actual: it was still running after 60 s, with 61 s of CPU time. Expected: it ends, as the same copy with medium integrity did after 2 s. cygcheck is a plain Windows program, so it does start there, but the one Cygwin program tried with low integrity failed to start, which makes this case rare.
- Fix: Remove get_module_list() and find_module_in_list(), and check HOOKDLLNAME with GetModuleHandleA (det->param) != NULL, which also fixes the next bug. If the list stays, leave the loop when EnumDeviceDrivers() returns FALSE.
- Run: `T=150 ./run utils-bloda/lowil.sh`
- Printed:

		BUG: with low integrity, cygcheck -s still runs after 60 s, with 61 s of CPU time, and never ends; expected: it ends, as with medium integrity

## cygcheck -s never detects the hook DLL wxvault.dll (Embassy Trust Suite), even if it is loaded

- Line 142, low, ran on Windows.
- Problem: EnumDeviceDrivers() returns TRUE even if the buffer is too small, so with a size of 0 the loop ends before its first round, and the module list is always empty. The list would also be the wrong one: it has kernel drivers, but wxvault.dll is a DLL that AppInit_DLLs loads into programs. HOOKDLLNAME is the only check for this suite, so it is never reported.
- Example: Run cygcheck -s -v while wxvault.dll is loaded into it. The script imitates that without changing the registry: it renames one imported DLL in a copy of cygcheck, and checks in /proc/PID/maps that wxvault.dll is loaded. Actual: nothing about it is printed. Expected: "Embassy Trust Suite fingerprint reader software containing wxvault.dll" and "Detected: Loaded hook DLL."
- Fix: Replace the driver list by GetModuleHandleA (det->param) != NULL: cygcheck uses user32.dll, so Windows loads the DLLs of AppInit_DLLs into it, too. Don't only repair the loop: line 152 allocates name[0] instead of name[i], so GetDeviceDriverBaseNameA() would then get a NULL buffer, which crashed in a test, and without elevation Windows 11 gave address 0 and the name ntoskrnl.exe for all 171 drivers.
- Run: `T=100 ./run utils-bloda/hookdll.sh`
- Printed:

		BUG: wxvault.dll is loaded, but cygcheck -s prints no "Loaded hook DLL" and no "Embassy Trust Suite"; expected: both

## What else was checked

I read all of bloda.cc and its caller in cygcheck.cc, and ran the unchanged cygcheck -s with fake processes and files; a copy with one string changed tested the registry check. The process, file and HKLM registry checks and both output formats work; only the module list is broken, in two ways, and one small change fixes both. I dropped these suspicions: "return -1" in the bool function expand_path() and its limit that is one byte too strict can't be reached with the fixed names in the table, the unfreed modlist is a few bytes just before the program ends, and apps without any check (Norton, Kerio, Windows Defender ...) are a missing feature. That AppInit_DLLs loads wxvault.dll comes from public forum logs and a file database, not from the vendor, and I haven't built or tested the proposed fix.
