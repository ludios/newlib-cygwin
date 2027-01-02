# Bugs found in winsup/cygwin/quotactl.cc

[README.md](../README.md) explains this.

## quotactl(Q_GETQUOTA) returns dqb_curspace in units of 1024 bytes, not in bytes as on Linux

- Line 241, high, ran on Windows.
- Problem: Only the limits in struct dqblk count blocks of 1024 bytes. dqb_curspace counts bytes: Linux's kernel copies d_space unchanged, and quotactl(2) says "Current occupied space (in bytes)". quotactl.cc divides QuotaUsed by BLOCK_SIZE as well, so every program sees 1/1024 of the real usage.
- Example: As administrator, on an NTFS disk with quotas on, write a file of 10485760 bytes, then call quotactl (QCMD (Q_GETQUOTA, USRQUOTA), "/dev/sdc1", getuid (), &q). q.dqb_curspace is 10241; expected is 10486784, which Windows reports as QuotaUsed.
- Fix: Delete lines 240 and 241, so that dqb_curspace is QuotaUsed in bytes.
- Run: `T=90 ADMIN=1 ./run quotactl/curspace.c`
- Printed:

		BUG: wrote a file of 10485760 bytes, dqb_curspace is 10241, expected at least 10485760

## quotactl(Q_SETQUOTA) with limits of 0 blocks all writes, instead of removing the limits

- Line 308, medium, ran on Windows.
- Problem: On Linux, a block limit of 0 means "no limit", both when setting and when reading it. quotactl.cc passes 0 to Windows unchanged, where it means that the user may not use any space, and the call returns success. In the other direction, "no limit" is returned as UINT64_MAX instead of 0. Neither the documentation nor a comment mentions this difference.
- Example: As administrator, with quotas on, call quotactl (QCMD (Q_SETQUOTA, USRQUOTA), dev, getuid (), &q) with dqb_bhardlimit = dqb_bsoftlimit = 0 and dqb_valid = QIF_LIMITS, as "setquota -u USER 0 0 0 0 DEVICE" does on Linux to remove the limits. It returns 0, but then the user can't create a file anymore (Windows error 112, disk full). Expected: no limit.
- Fix: Convert in both directions, for users (lines 233-238, 308-313) and for the default limits (lines 192-198, 271-276): 0 from the program becomes -1 for Windows, and -1 from Windows becomes 0. Go on accepting UINT64_MAX as "no limit", because existing Cygwin programs may use it.
- Run: `T=90 ADMIN=1 ./run quotactl/zero.c`
- Printed:

		BUG: wrote 1048576 bytes before, and -1 after setting both block limits to 0, expected 1048576 both times

## quotactl() always fails with EACCES for ordinary users, even for their own quota

- Line 115, medium, ran on Windows.
- Problem: quotactl() opens the hidden file `$Extend\$Quota` for every command, and Windows only lets elevated administrators do that, with any access rights. So even Q_GETQUOTA for the own uid, Q_GETFMT, Q_GETINFO and Q_SYNC fail, which need no privilege on Linux. The comment above the line says that this file is necessary, but NtQueryQuotaInformationFile and FileFsControlInformation also work with a handle of the volume's root directory, which ordinary users can open.
- Example: Without elevation, quotactl (QCMD (Q_GETQUOTA, USRQUOTA), "/dev/sda3", getuid (), &q) returns -1 with EACCES. Expected is 0 and the user's quota. NtQueryQuotaInformationFile with a handle of C:\ returns status 0 in the same process, and on a disk with quotas it told an ordinary user the right usage and limits.
- Fix: For Q_GETQUOTA, Q_GETFMT, Q_GETINFO and Q_SYNC, append only `L"\\"` to the device path and open that root directory with FILE_READ_DATA. Keep the path of $Quota for the commands that change something, and don't ask for FILE_WRITE_DATA for Q_SYNC, which does nothing anyway.
- Run: `CC_ARGS="-lntdll -ladvapi32" ./run quotactl/user.c`
- Printed:

		BUG: 4 of 4 calls of quotactl() for /dev/sda3 that need no privilege on Linux failed, expected 0

## quotactl(Q_GETQUOTA) reports limits of 0 for a user who owns nothing on the disk yet

- Line 233, medium, ran on Windows.
- Problem: If the volume has no quota entry for the user, Windows still returns success, with an entry full of zeros (also ChangeTime). quotactl.cc returns these zeros as valid limits (QIF_BLIMITS). But the default limits apply to this user, and a limit of 0 means "may not write anything" in this function. A program that reads the quota, changes only the soft limit and writes it back thus sets a hard limit of 0.
- Example: As administrator, turn quotas on, set the default limits (id -1) to 20480/10240, and call Q_GETQUOTA for a user without files on the disk: the limits are 0/0. After the user's first file, they are 20480/10240. Expected is 20480/10240 both times.
- Fix: After NtQueryQuotaInformationFile in Q_GETQUOTA, if ChangeTime, QuotaUsed, QuotaThreshold and QuotaLimit are all 0, there is no entry: take both limits from the default ones, which FileFsControlInformation returns.
- Run: `T=90 ADMIN=1 ./run quotactl/noentry.c`
- Printed:

		BUG: default limits 20480/10240; the user's are 0/0 before the first file, and 20480/10240 after writing 1048576 bytes, expected 20480/10240 both times

## quotactl() never closes its handle, which also keeps the volume from being locked

- Line 325, medium, ran on Windows.
- Problem: The handle fh from NtOpenFile (line 119) is never closed, neither after success nor after an error. So each call that gets as far as opening the volume leaks a handle until the process ends. As the handle belongs to a file on the volume, FSCTL_LOCK_VOLUME, which programs use before they dismount, check or format a volume, fails from the first call on.
- Example: As administrator, call quotactl (QCMD (Q_GETFMT, USRQUOTA), dev, 0, &fmt) 1000 times: GetProcessHandleCount() grows by 1000, expected 0. After the first call, FSCTL_LOCK_VOLUME fails with Windows error 5; before, it worked.
- Fix: Put the switch after NtOpenFile into braces and call NtClose (fh) behind it, still inside the "if (NT_SUCCESS (status))". All branches leave the switch with break, so one call is enough.
- Run: `T=90 ADMIN=1 ./run quotactl/leak.c`
- Printed:

		BUG: 1000 calls of quotactl (Q_GETFMT) left 1000 handles open, expected 0; the disk could be locked before: yes, after the first call: no

## What else was checked

I checked every command and error path, on C: and on temporary NTFS disks of 100 MB without a drive letter; the programs that need such a disk create and remove it themselves. These suspicions were wrong: FILE_VC_QUOTA_ENFORCE alone is enough to turn quotas on, setting limits for a user without an entry works, a NULL or invalid special gives EFAULT, and the asynchronous handle does no harm. A fault in a later `__try` block takes the first `__except`, which restores `_my_tls.andreas` from an uninitialized variable; I only read that in the compiled code, found no way for a program to notice it, and left it out because the notes already list it as harmless. Not reported either: unprivileged changes fail with EACCES where Linux says EPERM, and the SID pointer could go stale if another thread makes the account cache grow, whose cause is in uinfo.cc.
