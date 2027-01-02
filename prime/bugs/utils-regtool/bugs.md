# Bugs found in winsup/utils/regtool.cc

[README.md](../README.md) explains this.

## regtool -v list crashes on values whose type is above REG_QWORD

- Line 520, high, ran on Windows.
- Problem: cmd_list() prints types[t] without checking t, but types[] has only 12 entries. A value can have any 32-bit number as its type, and Windows uses such types itself, so printf() gets a wild pointer.
- Example: regtool -v list '/HKLM/SYSTEM/ControlSet001/Control/Class/{4d36e96c-e325-11ce-bfc1-08002be10318}/Configuration/Reset/Driver' gets SIGSEGV. It should list the values, such as "DevLoader", which has type 0x200000. A scan of HKLM\SYSTEM in the VM found 324 values with such types.
- Fix: Print the number of the type, e.g. "0x200000", if t is not below the number of entries in types[].
- Run: `CC_ARGS=-ladvapi32 ./run utils-regtool/list-type.c`
- Printed:

		BUG: regtool -v list /HKCU/Software/winsup-bugs/utils-regtool/type: killed by signal 11, expected exit status 0

## regtool with /proc/registry32/... silently uses the 64-bit view

- Line 355, high, ran on Windows.
- Problem: find_key() skips the prefix /proc/registry32 or /proc/registry64, but doesn't set wow64. So every action on a /proc/registry32 path reads, writes or deletes in the 64-bit view, although --help and the manual offer these prefixes for path completion.
- Example: regtool get /proc/registry32/HKEY_LOCAL_MACHINE/SOFTWARE/Microsoft/Windows/CurrentVersion/ProgramFilesDir prints "C:\Program Files". cat of the same path, and regtool -W get, print "C:\Program Files (x86)".
- Fix: Set wow64 = KEY_WOW64_32KEY or KEY_WOW64_64KEY when the prefix ends in 32 or 64.
- Run: `./run utils-regtool/registry32.sh`
- Printed:

		BUG: regtool get /proc/registry32/HKEY_LOCAL_MACHINE/SOFTWARE/Microsoft/Windows/CurrentVersion/ProgramFilesDir: 'C:\Program Files', expected 'C:\Program Files (x86)'

## regtool remove KEY/NAME deletes KEY itself if NAME has invalid characters

- Line 403, medium, ran on Windows.
- Problem: find_key() and cmd_set() don't check whether mbstowcs() returns -1, which it does for bytes that are invalid in the locale's charset. Then the name has 0 characters of allocated memory and is usually read as an empty string. So remove deletes the parent key, set and unset change its default value, and a string value is stored with 0 bytes, each with exit status 0.
- Example: With LC_ALL=en_US.UTF-8, regtool remove /HKCU/.../inv/$'K\344se' (a Latin-1 name) deletes the key "inv" with all its values and exits with 0. It should fail and change nothing. regtool set KEY/str $'K\344se' stores an empty value and exits with 0, too.
- Fix: Convert all arguments with one helper function that prints an error and exits with 1 if mbstowcs() returns (size_t) -1. Lines 393, 403, 422, 704, 713 and 716 need it.
- Run: `./run utils-regtool/invalid-name.sh`
- Printed:

		BUG: remove .../inv/K\344se: exit status 0, and .../inv is gone; expected an error, and .../inv still there

## regtool runs into the next argument if KEY ends in a backslash or octal escape

- Line 306, medium, ran on Windows.
- Problem: If the backslash is the last character, translate() copies the final NUL as an escaped character and steps over it. After an octal escape of 1 or 2 digits at the end, isodigit() takes the NUL for a digit, because strchr() also finds the NUL. Both go on reading and writing behind the string, which changes the next argument if cmd.exe or a .bat file started regtool, as the arguments are then adjacent in memory.
- Example: In cmd.exe, regtool set /HKCU/Software/x/val\ hello stores "ello" instead of "hello". In bash, regtool set '/HKCU/Software/x/val\1' hello sets another value (with LANG=en_US.UTF-8, one with a garbage name) instead of "val\001".
- Fix: In translate(), treat a backslash before the final NUL as a literal backslash and stop there. Define isodigit(c) as ((c) >= '0' && (c) <= '7').
- Run: `./run utils-regtool/backslash-end.sh`
- Printed:

		BUG: from cmd.exe, 'regtool set KEY/val\ hello' stores 'ello', expected 'hello'

## regtool get prints garbage or nothing for strings stored without a NUL

- Line 761, medium, ran on Windows.
- Problem: The registry doesn't require a final NUL in REG_SZ, REG_EXPAND_SZ and REG_MULTI_SZ data, and Windows itself stores such values. cmd_get() allocates dsize + 1 bytes, writes no NUL behind the data, and prints with %ls, so it prints what was in the heap. If that can't be converted, it prints nothing and still exits with 0. cmd_list() only adds one zero byte (line 515), which is too little if the longest value has no NUL.
- Example: With LANG=en_US.UTF-8, regtool get of the existing value .../Speech_OneCore/.../MSTTS_V110_enUS_DavidM/Attributes/SharedPronunciation in HKCU, which has 0 bytes, prints 3 random characters instead of an empty line. Without LANG the heap is still clean at that point, and the output is right.
- Fix: In cmd_get() and cmd_list(), allocate at least 5 more bytes than the data has, and set the bytes behind the data to 0 after each call. That ends strings and multi-strings, also those of odd size.
- Run: `CC_ARGS=-ladvapi32 ./run utils-regtool/unterminated.c`
- Printed:

		BUG: REG_SZ of 8 bytes without NUL: got 8 bytes: 61 62 63 64 e0 ad 80 0a, expected 5 bytes

## regtool -e get overflows the heap and prints a truncated string

- Line 803, medium, ran on Windows.
- Problem: ExpandEnvironmentStringsW() returns a number of characters, but cmd_get() allocates that many bytes, and then claims that the buffer has bufsize + 1 characters. So half of the string is written behind the block. The next malloc(), in printf(), then overwrites the string, so the output was wrong for every string that I tried. (--help and the manual only mention -e for set.)
- Example: regtool -e set KEY/exp '%SystemRoot%\system32\drivers\etc\hosts'; regtool -e get KEY/exp prints "C:\WINDOWS\system32\S" instead of the whole path. For a value of 2000 characters it prints nothing. The exit status is 0 each time.
- Fix: Allocate bufsize * sizeof (wchar_t) bytes, and pass bufsize to the second call.
- Run: `./run utils-regtool/get-expand.sh`
- Printed:

		BUG: regtool -e get: exit status 0, 21 characters, 'C:\WINDOWS\system32\S', expected 37 characters, 'C:\WINDOWS\system32\drivers\etc\hosts'

## regtool set silently stores other numbers than those it was given

- Line 683, medium, ran on Windows.
- Problem: For -d, -i, -D and -Q, cmd_set() ignores whether strtoul() has read the whole argument and whether the result fits. For -b, it stores the 64-bit result in a DWORD before checking v > 0xff, so larger numbers pass. Without an option, it ignores ERANGE, and drops all further arguments if the first one looks like a number, although the manual says that multiple values make a multi-string.
- Example: All of these exit with 0: regtool -d set KEY hello stores 0; regtool -d set KEY 4294967301 stores 5; regtool -b set KEY 0a00000000000000 stores the one byte 00; regtool set KEY 12345678901234567890123 stores 18446744073709551615; regtool set KEY 10 20 30 stores the DWORD 10. Expected are errors, a string for the long number, and a multi-string for the last one.
- Fix: Parse all numbers with one helper function that checks the end pointer, errno and a maximum, and fails otherwise. When guessing the type, only choose a number if there is no second value and no ERANGE.
- Run: `./run utils-regtool/set-number.sh`
- Printed:

		BUG: regtool -d set KEY 4294967301: exit status 0, stores '5', expected an error

## regtool //HOST/HKLM/NAME ignores the host and changes the local registry

- Line 390, medium, ran on Windows.
- Problem: For get, set, unset, add and remove, find_key() returns early if NAME is directly below the prefix. It then uses the local predefined key, and never calls RegConnectRegistry(). So e.g. regtool remove //server/HKLM/FOO deletes the key of the local machine.
- Example: regtool get //nosuchhost/HKU/foo prints "Error (2): The system cannot find the file specified.", so it has looked in the local registry. It should print error 53 (network path not found), as regtool get //nosuchhost/HKU/foo/bar does.
- Fix: Instead of returning early, set value and make n the empty string, so that the code below connects to the host and then sets key = base.
- Run: `./run utils-regtool/remote.sh`
- Printed:

		BUG: regtool get //nosuchhost/HKU/foo: 'Error (2): The system cannot find the file specified.', expected 'Error (53): The network path was not found.', as for //nosuchhost/HKU/foo/bar

## regtool set, add, unset and remove fail although the user has write access

- Line 624, medium, ran on Windows.
- Problem: These actions open the key with KEY_ALL_ACCESS, which includes the rights to delete it and to change its owner and permissions. If the user may only read and write the key, they fail with "Access is denied", although KEY_SET_VALUE or KEY_CREATE_SUB_KEY would be enough. Windows 11 has many such keys: a partial scan found over 1500, e.g. below HKLM\SOFTWARE\Microsoft\Input\Locales.
- Example: On a key whose ACL gives the user KEY_READ | KEY_WRITE | DELETE, regtool set fails with error 5, while reg.exe add succeeds.
- Fix: Ask only for what is needed: KEY_SET_VALUE in cmd_set() and cmd_unset(), KEY_CREATE_SUB_KEY for the parent and KEY_READ for the new key in cmd_add(), and KEY_READ in cmd_remove(), because Windows checks DELETE on the subkey itself.
- Run: `CC_ARGS=-ladvapi32 ./run utils-regtool/write-access.c`
- Printed:

		BUG: regtool set: exit status 1, expected 0; reg.exe add: 0

## regtool get and list silently drop text that the locale can't represent

- Line 795, medium, ran on Windows.
- Problem: printf() with %ls fails and prints nothing at all, not even the newline, if one character doesn't exist in the locale's charset. regtool ignores that and exits with 0. Scripts often set LC_ALL=C, where that happens for every character above U+00FF.
- Example: regtool set KEY/price 'costs 5 €'; LC_ALL=C regtool get KEY/price prints nothing and exits with 0. LC_ALL=C regtool list KEY leaves out a value with the name "€". Expected is a replacement character, or at least an error and an exit status other than 0.
- Fix: Print wide strings with a helper function that converts character by character with wcrtomb() and prints '?' for what fails. The smallest fix is to check printf(), print an error and exit with 1.
- Run: `./run utils-regtool/locale-output.sh`
- Printed:

		BUG: LC_ALL=C regtool get: exit status 0, prints '', expected 'costs 5 ?' or an error

## regtool -e get doesn't expand most variables when a Cygwin program starts it

- Line 802, low, ran on Windows.
- Problem: Cygwin gives a Cygwin child only a few variables in its Windows environment; the others are only in environ. ExpandEnvironmentStringsW() uses the Windows environment, and regtool doesn't call cygwin_internal (CW_SYNC_WINENV) before. So from a Cygwin shell, variables such as %ProgramFiles% stay unexpanded, while from cmd.exe they are expanded.
- Example: In bash: export FOOBAR='C:\some\directory'; regtool -e set KEY/exp '%FOOBAR%\x'; regtool -e get KEY/exp prints "%FOOBAR%\x" instead of "C:\some\directory\x".
- Fix: Call cygwin_internal (CW_SYNC_WINENV) before ExpandEnvironmentStringsW().
- Run: `./run utils-regtool/get-expand-env.sh`
- Printed:

		BUG: regtool -e get: '%FOOBAR%\x', expected 'C:\some\directory\x'

## regtool searches the memory behind KEY for a backslash if KEY has none

- Line 362, low, ran on Windows.
- Problem: For a KEY like HKCU\Software (no leading backslash), //host or /proc/registry, find_key() steps over the final NUL or stands on it, and `"while (*n != '\\') n++"` then runs through foreign memory. It writes NULs there, and takes what it finds as the key. The block for the host's name (line 334) is also 2 bytes too small if KEY has no colon.
- Example: In cmd.exe, regtool check foo x\HKCU\Software takes \HKCU\Software from the second argument as the key, and "foo" as a host. Usually it finds garbage and prints a misleading "Unknown key prefix", which then lists HKCU as valid. Expected is an error about the format of KEY.
- Fix: Fail with an error if the host's name isn't followed by ':', and end the loop at the NUL with the same error. Allocate strlen (n) + 3 bytes for host.
- Run: `./run utils-regtool/no-prefix.sh`
- Printed:

		BUG: from cmd.exe, 'regtool check foo x\HKCU\Software': 'Error (53): The network path was not found.', because it has taken \HKCU\Software from the next argument; expected an error about the key 'foo'

## regtool get prints nothing and exits with 0 for other value types

- Line 774, low, ran on Windows.
- Problem: The switch in cmd_get() has no default. For REG_RESOURCE_LIST, REG_FULL_RESOURCE_DESCRIPTOR, REG_RESOURCE_REQUIREMENTS_LIST and all unknown types, regtool prints nothing and reports success. A script can't tell that from an empty value.
- Example: regtool get '/HKLM/HARDWARE/DESCRIPTION/System/Configuration Data' prints 0 bytes, and the exit status is 0. regtool -n get prints the 80 bytes that it has.
- Fix: Add a default label to the case of REG_NONE and REG_BINARY, which writes the data as it is.
- Run: `./run utils-regtool/get-other-type.sh`
- Printed:

		BUG: regtool get '/HKLM/HARDWARE/DESCRIPTION/System/Configuration Data': exit status 0, prints 0 bytes, expected 80 bytes or an error

## regtool doesn't understand encoded names that path completion of /proc/registry produces

- Line 355, low, ran on Windows.
- Problem: /proc/registry shows '/', `'\'`, ':' and '%' in names as %2F etc., and the default value as @. regtool accepts paths with this prefix "to use path completion", but doesn't decode them, so it looks for a key with a literal %2F in its name.
- Example: regtool check '/proc/registry/HKEY_CLASSES_ROOT/MIME/Database/Content Type/audio%2Fwav' fails with error 2, although the directory exists. Expected is exit status 0.
- Fix: If the path has the prefix /proc/registry, decode %XX in each component after splitting it, and take @ as the default value.
- Run: `./run utils-regtool/encoded-name.sh`
- Printed:

		BUG: regtool check '/proc/registry/HKEY_CLASSES_ROOT/MIME/Database/Content Type/audio%2Fwav': exit status 1, expected 0, because the directory exists

## regtool load and unload do nothing and exit with 0 without a SUBKEY

- Line 418, low, ran on Windows.
- Problem: If KEY consists only of a prefix, find_key() just sets key = base and returns. But for load and unload, find_key() itself does the work in the other branch. So nothing happens, and regtool reports success.
- Example: regtool load /HKLM /nonexistent and regtool unload /HKLM both exit with 0 and print nothing. They should print an error and exit with 1.
- Fix: Call usage() or print an error if n is empty and access is 0.
- Run: `./run utils-regtool/load-root.sh`
- Printed:

		BUG: regtool load /HKLM /nonexistent: exit status 0, expected an error

## regtool -v check prints "key exists" without the name of the key

- Line 613, low, ran on Windows.
- Problem: cmd_check() prints argv[0] after find_key() has replaced its first backslash by a NUL. So the name is always empty, or just the host's name.
- Example: regtool -v check /HKCU/Software prints "key exists" instead of "key \HKCU\Software exists".
- Fix: Copy argv[0] with strdup() before find_key(), and print the copy.
- Run: `./run utils-regtool/check-verbose.sh`
- Printed:

		BUG: regtool -v check /HKCU/Software/winsup-bugs/utils-regtool: 'key  exists', expected 'key /HKCU/Software/winsup-bugs/utils-regtool exists'

## regtool -v restore says "key saved to" after overwriting the key

- Line 872, low, ran on Windows.
- Problem: cmd_restore() has the message of cmd_save(). After a restore, the user is told that the key was saved to the file, which is the opposite of what happened.
- Example: Elevated, regtool -v restore KEY hive prints `"key saved to C:\...\hive"`. It should say that the key was restored from that file.
- Fix: Change the text to "key restored from %ls\n".
- Run: `ADMIN=1 ./run utils-regtool/restore-message.sh`
- Printed:

		BUG: regtool -v restore KEY hive: 'key saved to C:\b\utils-regtool\test\hive', expected 'key restored from ...'

## What else was checked

I read all of regtool.cc, which is identical to upstream's main of today, and showed every reported bug with the unchanged utility on Windows 11. Suspicions that turned out wrong: save with an empty path doesn't crash, non-ASCII arguments work with LC_ALL=C because it maps bytes to U+0080-U+00FF, and the sizes from RegQueryInfoKeyW() were never too small in a scan of about 158,000 keys. cmd_list() passes sizes in bytes where RegEnumKeyExW() and RegEnumValueW() expect characters, but that only overflows if another program adds a longer name at the same moment, so I left it out. I couldn't test successful access to a remote registry, because the service is stopped in the VM, and I ran neither load nor unload with a real hive.
