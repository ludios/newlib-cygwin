# Bugs found in winsup/cygwin/libc/inet_network.c

[README.md](../README.md) explains this.

## inet_network() accepts a last part above 255, and stores a fifth part behind its array

- Line 93, medium, ran on Windows.
- Problem: The check `pp >= parts + 4 || val > 0xffU` is only made if a dot follows the part, so the last part is never checked: its high bits get dropped and a wrong network number is returned instead of INADDR_NONE. With five parts, `*pp++ = val` in line 100 stores the fifth, a 32-bit value that the caller's string chooses, into parts[4], behind the array of four; only then does `n > 4U` reject it (this is CVE-2008-0122, which FreeBSD fixed in 2008). In the DLL as built now, those 4 bytes hit unused padding in the stack frame, so nothing crashes, but that is luck of the compiler's layout.
- Example: inet_network("192.168.300") returns 0x00c0a82c (192.168.44), and inet_network("256") returns 0; both must return INADDR_NONE (0xffffffff), as on Linux. A part that overflows 32 bits is accepted, too, even before a dot: "4294967297.1" gives 0x00000101. inet_network("161.162.163.164.305419896") returns INADDR_NONE, but writes 0x12345678 behind parts[3].
- Fix: Move `if (pp >= parts + 4 || val > 0xffU) return (INADDR_NONE);` from inside `if (*cp == '.')` to just before it, as FreeBSD did. Also return INADDR_NONE at the top of the digit loop if val > 0xffU, as glibc does, so that val can't wrap around.
- Run: `./run libc-inet_network/range.c`
- Printed:

		BUG: inet_network("192.168.300") returned 0x00c0a82c, expected 0xffffffff; and: BUG: with five parts, it returned 0xffffffff and stored the fifth behind the array of four (stack: 161 162 163 164 | 0x12345678)

## inet_network() ignores any text after the first white space

- Line 98, low, ran on Windows.
- Problem: After the last part, the function only checks that the next character is white space or the end of the string, and never looks at what comes after the white space. So strings with trailing garbage count as valid. glibc skips the white space and then requires the end of the string; the BSDs still behave like Cygwin.
- Example: inet_network("1.2.3.4 garbage") returns 0x01020304, and inet_network("10 .1") returns 0x0000000a; on Linux, both return INADDR_NONE (0xffffffff).
- Fix: Replace the check with `while (isspace(*cp&0xff)) cp++; if (*cp) return (INADDR_NONE);`, as glibc does.
- Run: `./run libc-inet_network/trailing.c`
- Printed:

		BUG: inet_network("1.2.3.4 garbage") returned 0x01020304, expected 0xffffffff

## inet_network() accepts "0x" without any hex digit as 0

- Line 71, low, ran on Windows.
- Problem: The leading "0" sets `digit = 1`, and the "x" after it doesn't reset that, so the check for a missing digit passes although no digit follows the "0x". glibc and NetBSD reset `digit` to 0 there, and Cygwin's own inet_aton() rejects a bare "0x", too.
- Example: inet_network("0x") returns 0, and inet_network("1.0X") returns 0x00000100; on Linux, both return INADDR_NONE (0xffffffff).
- Fix: In line 71, write `digit = 0, base = 16, cp++;`, as glibc does.
- Run: `./run libc-inet_network/hex0x.c`
- Printed:

		BUG: inet_network("0x") returned 0x00000000, expected 0xffffffff

## What else was checked

I checked the file's only function, cygwin_inet_network(), against the current glibc, FreeBSD, NetBSD and OpenBSD versions, and ran about 70 inputs on Windows and Linux. A copy with the three fixes agreed with glibc on 20 million random strings, so for strings of up to 13 digits, dots, x/X, a few hex letters and white space, no other difference is left. The write behind the array is real (shown in the stack on Windows and by AddressSanitizer with a copy on Linux), but the disassembly shows that it lands in unused padding in the DLL as built now. Not bugs: `\"x10\"` without the leading 0 is accepted by glibc, too, and inet_addr.c has neither the missing range check nor the `\"0x\"` bug.
