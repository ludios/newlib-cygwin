# Security bugs in winsup

See [Known bugs in winsup](Known%20bugs%20in%20winsup.md) first. These bugs might let somebody attack other users, a service or a program that reads foreign data. Upstream has all of them, too. `prime/bugs/` contains the programs. The most serious ones come first, except that those from "dn_expand() and gethostbyname2() hang" on were added later.

## Any user can read and write the memory of every process through cygserver

- Where: winsup/cygserver/process.cc:51
- Cause: process::process() opens whatever Windows pid the client writes into its request, and nobody checks that the client is that process. Normally cygserver runs as a service under LocalSystem, and it enables SeDebugPrivilege, so it can open almost every process. msgsnd() then copies from the named process at an address that the client chooses, and msgrcv() writes to it, so an ordinary user can take over the processes of others.
- Example: A program that isn't elevated sends msgsnd() and msgrcv() requests with the pid of an elevated process, and an address in it. Actual: msgsnd() sends the other process's password, and msgrcv() overwrites it, although OpenProcess() of that process fails with error 5. Expected: an error. I also ran it with an attacker that really wasn't elevated, and with an elevated victim and cygserver, with the same result.
- Fix: Before the serve() functions in msg.cc, sem.cc and shm.cc call process_cache::process(), get the real pid with GetNamedPipeClientProcessId() on the connection's pipe, and refuse the request with EACCES if ipcblk.winpid is another one. That is always the sender's own pid, also in the request after fork().
- Program: cygserver-process/spy.c

## shmget() gives a full-access handle to processes without permission for the segment

- Where: winsup/cygwin/shm.cc:362
- Cause: shmget (key, 0, 0) succeeds without any permission, as on Linux. But cygserver's reply already contains a duplicate of the section handle with all access rights (vm_object_duplicate() in shmget_existing(), cygserver/sysv_shm.cc), because shmat() maps it before it asks cygserver for permission. So any local user who can talk to cygserver can read and change segments with mode 0600 of other users, by mapping the handle with MapViewOfFile().
- Example: On a segment with mode 0, a process that isn't elevated gets EACCES from shmat (id, NULL, SHM_RDONLY), but then finds the handle among its own handles, maps it with FILE_MAP_ALL_ACCESS, and reads the content. Shown with one user and mode 0; the code makes no difference between users.
- Fix: Let cygserver duplicate the handle in its shmat(), after ipcperm(), and only with the rights that were asked for (SECTION_MAP_READ for SHM_RDONLY), and let shmat() in the DLL map the view after that.
- Program: shm/secret.c

## shmget(), fork(), then shmat() in the child crashes cygserver

- Where: winsup/cygwin/shm.cc:240
- Cause: cygserver only knows a process after shmget(), or after fork() with something attached (fixup_shms_after_fork() returns early otherwise). A child that only inherited the id sends the shmat request without being known, so ipc_p_vmspace() in cygserver/bsd_helper.cc finds nothing, and leaves p_vmspace as it came from the client's uninitialized stack; kern_shmat() then follows this pointer. So cygserver dies with SIGSEGV, for all processes of all users, and a malicious client can make it write through a pointer of its choice.
- Example: id = shmget (IPC_PRIVATE, 65536, IPC_CREAT | 0600); if (fork () == 0) shmat (id, NULL, 0); -- shmat() fails with EINVAL, and cygserver has crashed; expected: success. The same happens with shmdt() in a process that hasn't used shared memory (only sometimes, it depends on the stack), and with fork() of a process that has something attached after cygserver was restarted (restart.c).
- Fix: In cygserver/shm.cc, call ipcexit_creat_hookthread() before ipc_p_vmspace() for SHMOP_shmat, too. Let ipc_p_vmspace() always set p_vmspace (to NULL if nothing is found), and let shmdt() and shmfork_myhook() in sysv_shm.cc cope with NULL (EINVAL for shmdt).
- Program: shm/forkshmat.c

## cygserver copies IPC data to or from a wrong process after a client was killed

- Where: winsup/cygserver/process.cc:31
- Cause: The serve() functions in msg.cc, sem.cc and shm.cc release the process object at once, but use it until the end of the request (td->client->handle()). If the client ends meanwhile, process_cleanup deletes the object and closes its handle. A process that connects at that moment can get the same memory, and then the rest of the message is written into that process, or read from it.
- Example: Several processes call msgsnd() and msgrcv() with 1000 bytes, and some of them are ended with TerminateProcess() (as by kill -f or the task manager) while new ones start. Actual: after 3 to about 900 killed processes, a buffer of an uninvolved process was overwritten, or a message contained bytes of another process than its sender. Expected: no other process notices. A plain SIGKILL doesn't show it in a single-threaded program, because it waits until the call returns.
- Fix: Count the users of each process object: process_cache::process() increases the count, and the end of serve() decreases it. Delete the object only after the cleanup, when the count is 0.
- Program: cygserver-process/wrong.c

## semctl(GETALL) overflows cygserver's heap if the set is replaced by a larger one

- Where: winsup/cygserver/sysv_sem.cc:753
- Cause: GETALL allocates the array by the sem_nsems that it reads before it locks the set and checks the semid. If the slot gets a new, larger set in between, and the semid is that of the new set, the loop then writes up to 60 values into a block for 1. Identifiers are easy to predict (the next one is the old one + 0x10000), so any local user can destroy the heap of cygserver, which normally runs as SYSTEM, and at least crash it.
- Example: One process keeps creating and removing a set of 1 and then one of 60 semaphores, while 8 others call semctl (id + 0x10000, 0, GETALL). cygserver aborts within 0.1 s, expected: it goes on. If both sets have 60 semaphores, it survives the same test for 15 s.
- Fix: Do it as SETALL does: lock, semvalid(), remember the number, unlock, allocate, lock, semvalid() again and compare the number. semget() must hold the mutex of the set while it fills it in, because it sets the sequence number before sem_nsems.
- Program: cygserver-sysv_sem/getall.c

## A waiting msgsnd() can put its message into a new queue after IPC_RMID

- Where: winsup/cygserver/sysv_msg.cc:747
- Cause: After waiting, msgsnd() only checks msg_qbytes == 0 to see whether its queue was removed. If several senders wait, msgget() can reuse the slot before all of them have woken up. The late ones then send into the new queue, without a check of its permissions, and return 0. After a timeout of the wait (line 729), it doesn't check at all.
- Example: 12 processes wait in msgsnd() on a full queue, one process removes the queue, and another one calls msgget (IPC_PRIVATE) in a loop. Some senders return 0, and their messages are in the new queue, expected EIDRM for all of them. It took between 1 and 13 rounds in most runs.
- Fix: After msleep(), also if it timed out, fail with EIDRM if msg_qbytes is 0 or msg_perm.seq != IPCID_TO_SEQ(uap->msqid), as msgrcv() does in line 1104.
- Program: cygserver-sysv_msg/reuse.c

## SO_PEERCRED and getpeereid() believe whatever pid, uid and gid the client sends

- Where: winsup/cygwin/fhandler/socket_local.cc:513
- Cause: In the handshake, the client sends its own credentials over TCP, and accept() stores them unchecked. A client that does the handshake itself, with the secret from the socket's file, can claim to be any user. Servers that rely on getpeereid() or SO_PEERCRED to find out who the client is, such as PostgreSQL with "peer" authentication, let it in.
- Example: A client with uid 197608 reads port and secret from the socket's file, connects with TCP, and sends the secret and { pid 4242, uid 18, gid 544 }. Actual: the server's getsockopt (SO_PEERCRED) returns these numbers. Expected: the client's real ones.
- Fix: In af_local_accept(), find the process that owns the client's port with GetExtendedTcpTable(), and take uid and gid from its token, or at least refuse the client if they differ from what it has sent. This isn't a tiny change.
- Program: fhandler-socket_local/cred.c

## socketpair() can give one end of the pair to another process

- Where: winsup/cygwin/fhandler/socket_local.cc:368
- Cause: For a moment, socketpair() listens on a TCP port of 127.0.0.1, and takes the first connection that arrives without checking that it comes from its own second socket. Windows hands out ports one after another, so any process, also one of another user, can guess the port and connect first. It then reads what the program writes to sv[0] and can send data to it, while sv[1] is connected to nobody.
- Example: One process calls socketpair (AF_UNIX, SOCK_STREAM, 0, sv) while another keeps calling connect() to the next port. Actual: the other process receives what is written to sv[0], here in the 2nd call of socketpair(). Expected: only sv[1] gets it.
- Fix: After ::accept(), compare the address of the peer with ::getsockname() of outsock. If they differ, close that connection and accept the next one. (Tried with a changed DLL: 40 of 40 calls were right.)
- Program: fhandler-socket_local/stolen.c

## connect() and sendto() need only read permission for the socket's file, not write permission

- Where: winsup/cygwin/fhandler/socket_local.cc:121
- Cause: get_inet_addr_local() opens the socket's file with GENERIC_READ only. Linux requires write permission. With the usual umask of 022, bind() creates the file with mode 0644, so other users can connect to sockets that are closed to them on Linux.
- Example: chmod ("sock", 0444), then connect() to it as a user without administrator's rights. Actual: 0. Expected: -1 with EACCES.
- Fix: Ask for GENERIC_READ | FILE_WRITE_DATA | SYNCHRONIZE in NtOpenFile(). (Tried with a changed DLL: connect() then fails with EACCES.)
- Program: fhandler-socket_local/permission.c

## Any process can send to a datagram socket, whatever the permissions of its file are

- Where: winsup/cygwin/fhandler/socket_local.cc:1329
- Cause: A datagram socket is a UDP socket on 127.0.0.1 that accepts datagrams from everybody. Stream sockets have a secret, but datagram sockets don't check anything. The port isn't secret either, as Windows lists all UDP ports and their processes.
- Example: chmod ("sock", 0), so that sendto() its name fails with EACCES, then send a UDP datagram to the port that GetExtendedUdpTable() reports for the server. Actual: the server receives "forged". Expected: nothing.
- Fix: There is no small one: each datagram would have to begin with the secret from the socket's file, which recv_internal() checks and removes. That doesn't work together with older DLLs.
- Program: fhandler-socket_local/udp.c

## popen(), system(), `spawn*()` and a failed exec() drop the impersonation after seteuid()

- Where: winsup/cygwin/spawn.cc:719
- Cause: worker() calls deimpersonate() before CreateProcess(), but only calls reimpersonate() if CreateProcess() fails and the mode isn't `_P_OVERLAY`. So after every successful popen(), system() or `spawn*()`, and after an exec() that fails in CreateProcess(), the calling thread runs with the original, privileged token again, although geteuid() still returns the other user. Commit 6a375e032538 (2013) moved the call into the error branch by mistake; before, it was done for `mode != _P_OVERLAY || !rc`.
- Example: An elevated process switches to a restricted token (or a service switches to another user) with seteuid(), then calls pclose (popen ("true", "r")). After that, open ("/cygdrive/c/Windows/System32/drivers/etc/hosts", O_WRONLY) works; expected: EACCES, as directly after seteuid().
- Fix: Call `::cygheap->user.reimpersonate ()` after CreateProcess() if `mode != _P_OVERLAY || !rc`, as before 2013. A DLL with this change passed the test.
- Program: spawn/imp.c

## getpwnam() and getgrnam() overflow the stack with long names if cygserver is running

- Where: winsup/cygwin/uinfo.cc:2868
- Cause: The constructor of client_request_pwdgrp copies the name with stpcpy() and no length check into a request object on the stack, where it has 1024 bytes including a short header. Names of more than about 1016 bytes overwrite whatever follows on the stack. Names often come from outside, e.g. the user name that a client sends to a server.
- Example: Start cygserver, then a new process tree, and call getpwnam() with a name of 3000 letters: the process dies of SIGSEGV or SIGABRT. Expected: NULL, as without cygserver.
- Fix: In add_account_from_cygserver (const char `*)`, return NULL if strlen (name) is larger than UNLEN, which is the size of the request's name field.
- Program: uinfo/longname.c

## A crafted .lnk file overflows the stack of every program that looks at it

- Where: winsup/cygwin/path.cc:2424
- Cause: check_shortcut() copies the description of a shortcut that begins with `":\"` with strcpy() into symlink_info::contents, which has 4096 bytes and is on the stack of path_conv::check(). The description comes from the file and may have up to 65535 bytes. So whoever can write a read-only .lnk file, e.g. in an archive or a shared directory, can overwrite the stack, return addresses included, of any program that calls stat() or readdir() there.
- Example: A read-only evil.lnk with a Cygwin shortcut header and a description of 4200 bytes, ":\AAAA...", then lstat ("evil"). Actual: SIGSEGV, or a hang with 30000 bytes; readdir() fails with EFAULT at this file, so that ls can't list the directory. Expected: an ordinary file.
- Fix: Return 0 if the description is longer than SYMLINK_MAX or reaches beyond the end of the file. Also check the lengths of the ID list and of the relative path against the size of the file, before using them.
- Program: path/lnk_overflow.c

## Reparse point with a target of 16372 characters overflows a heap buffer in check_reparse_point_target()

- Where: winsup/cygwin/path.cc:2725
- Cause: The function converts the target of a WSL symlink to UTF-16 behind the original, in the same buffer. It computes the free space as if the buffer had NT_MAX_PATH wide characters, but the callers pass one of NT_MAX_PATH bytes. A target of more than about 10900 ASCII characters writes up to 16 KB behind the buffer.
- Example: FSCTL_SET_REPARSE_POINT with IO_REPARSE_TAG_LX_SYMLINK and a target of 16372 times 'A' (any user can do that), then lstat() in any Cygwin program. Actual: the heap is corrupt, and Windows ends the process at the next check. Expected: ENAMETOOLONG, or a cut target.
- Fix: Compute utf16_bufsize from NT_MAX_PATH / sizeof (WCHAR). Or let both callers, check_reparse_point() and readdir_check_reparse_point() in fhandler/disk_file.cc, pass a buffer from w_get().
- Program: path/lx_overflow.c

## stat() of /proc/self/cwd overflows the stack if the directory's path exceeds 4095 characters

- Where: winsup/cygwin/path.cc:3683, winsup/cygwin/fhandler/process.cc:517
- Cause: symlink_info::contents has SYMLINK_MAX + 1 = 4096 bytes, but set() and posixify() copy longer strings into it without a check: the target of a virtual symlink, the final path of a file below a junction or native symlink, and the target of a native symlink. The overflow destroys the stack frame of path_conv::check().
- Example: chdir() step by step into 18 nested directories with names of 250 characters, then stat ("/proc/self/cwd"). Actual: the process hangs, and even SIGKILL doesn't end it. Expected: 0, as on Linux. With 16 levels (4026 characters) it works. The same hang comes from stat() of a path of 4533 characters through a junction (junc.c), and a native symlink with a target of 1400 CJK characters gives EFAULT (longlink.c, with ADMIN=1).
- Fix: Make contents as large as the paths that it can get (NT_MAX_PATH, from tmp_pathbuf). Or check the length in set(), in posixify() and for cvtbuf, and set ENAMETOOLONG.
- Program: path/deep_cwd.c

## Reading /proc/PID/status of a program with a long name corrupts the DLL's heap

- Where: winsup/cygwin/fhandler/process.cc:1317
- Cause: format_process_status() allocates strlen(cmd) + 320 bytes, but its text needs about 345 plus the name. For names of about 24 to 48 characters, the heap's rounding doesn't hide that, so up to 30 bytes are written over the header of the next block. The reader then can't fork or exec any more, and freeing that block uses a wrong size.
- Example: bash starts a program with a 47-character name, then runs `while read a b; do :; done < /proc/$!/status`. After that, every fork() of this bash fails with "died unexpectedly ... 0xC0000142". Expected: it goes on working, as it does with a short name.
- Fix: Allocate strlen (cmd) + 512 or more, as the longest possible text without the name has about 500 bytes. With a larger buffer, both programs work.
- Program: fhandler-process/status_overflow.c

## stat() of a name longer than 255 characters below `/dev/disk/by-*` overflows the stack

- Where: winsup/cygwin/fhandler/dev_disk.cc:724
- Cause: init_dev_disk() copies the last component of the path with strcpy() into by_id_entry.name, which has 256 bytes and is on the stack. Nothing has checked the length of the component before, so up to about 4000 bytes of the caller's choice overwrite the stack. Every call that resolves such a path does this (stat, open, access, readlink ...).
- Example: stat("/dev/disk/by-id/" + 1000 * 'a') kills the process with SIGSEGV, and with 300 to 600 characters it fails with EFAULT. On Linux it fails with ENAMETOOLONG. `[ -e /dev/disk/by-id/$(printf %01500d 0) ]` kills bash.
- Fix: Before the table is made, set loc to invalid_loc and return if strlen (path + dirlen + 1) > NAME_MAX. With a check like this, the program prints ok.
- Program: fhandler-dev_disk/longname.c

## listxattr() overflows the caller's buffer if an attribute name has 256 to 259 bytes

- Where: winsup/cygwin/ntea.cc:191
- Cause: "fea->EaNameLength += 5" adds the length of "user." to an 8-bit field, which wraps around for stored names of 251 to 254 bytes. The size that listxattr() reports is then 256 too small, the check against the buffer size passes, and stpcpy() writes up to 256 bytes behind the caller's buffer. setxattr() accepts such names (Linux allows at most 255 bytes including "user."), and a file from somebody else can have one.
- Example: Set an attribute whose name has 256 bytes. listxattr(f, NULL, 0) returns 1 instead of 257, and a second call with a buffer of 1 byte writes 257 bytes. "cp -a" of such a file aborts with "stack smashing detected".
- Fix: Compute the length in a size_t variable (fea->EaNameLength + 5) instead of changing the 8-bit field. Optionally also lower XATTR_NAME_MAX to 255, as on Linux.
- Program: ntea/longname.c

## acl_from_text() and aclfromtext() overflow a 32 KB buffer with more than 2730 entries

- Where: winsup/cygwin/sec/acl.cc:1925, winsup/cygwin/sec/posixacl.cc:537
- Cause: `__aclfromtext()` stores each parsed entry in lacl[pos], a temporary buffer for 2730 entries, and never checks pos. A text may have almost 64 KB, i.e. up to 9362 entries of 12 bytes. So a long text, e.g. from an archive, overwrites the heap of the thread's path buffers.
- Example: acl_from_text() with 3000 times "u::rwx", separated by commas, in a thread that has called acl_to_text() before: the next call that needs a path buffer, here realpath(), ends the process. Linux parses 6000 entries without trouble.
- Fix: At the start of the loop, if pos >= MAX_ACL_ENTRIES, set an errno such as EINVAL or ENOMEM and return NULL.
- Program: sec-acl/acltextoverflow.c

## `_sys_mbstowcs()` overflows its buffer with Ctrl-X sequences in charsets other than UTF-8

- Where: winsup/cygwin/strfuncs.cc:1135
- Cause: Ctrl-X followed by a 4-byte UTF-8 sequence becomes two wchar_t, but the code doesn't check that the buffer has room for two. If only one element is left, `len` is decremented twice and wraps around to SIZE_MAX, so the rest of the string is written behind the buffer, often one on the stack.
- Example: setlocale (LC_ALL, "en_US.ISO-8859-1"), then getpwnam() of a long name with \x18\xf0\x9f\x98\x80 at offset 256: the process crashes with SIGSEGV, as the array of 257 elements is on the stack. Expected: NULL. Other callers with a limited buffer get strings of the program, too.
- Fix: Before converting the second half of the surrogate pair, leave the loop if len < 2. A DLL with this change passes the program.
- Program: strfuncs/canoverflow.c

## gethostbyname2() takes DNAME, TXT and other DNS records for addresses, and overflows the heap

- Where: winsup/cygwin/net.cc:1131
- Cause: The first scan of the DNS answer counts only CNAME records and address records, but links every other record into the list, too. The second scan takes everything that is no CNAME for an address, so it returns garbage addresses, and writes more pointers, names and addresses than it has allocated. Whoever controls the DNS answer can thus overwrite the heap.
- Example: Any name below a DNAME, also with the default resolver of Windows: gethostbyname2 ("www.dname.sidnlabs.nl", AF_INET) returned an empty h_name and 96.93.16.0 as the first address, and 94.198.159.35, the right one, only after it. An answer with 1 A and 65 TXT records yields 66 addresses and a damaged heap block. Expected: only the A record.
- Fix: In the first scan of gethostby_helper(), add an "else continue;" after the branches for CNAME and for the requested type, so that other records are not linked.
- Program: net/dname.c

## The ids of DNS queries are predictable, and the first one is always 0

- Where: winsup/cygwin/libc/minires.c:658
- Cause: res_nquery() takes the id from the state before res_nsend() initializes it, so the first query of a program without res_init() always has the id 0. After res_init(), the id is computed from getpid() and getppid() only, and each next one from the previous id and the name. An attacker who wants to forge answers then only has to guess the port. glibc uses random ids. This matters with /etc/resolv.conf; otherwise Windows makes the queries.
- Example: 5 processes each make their first query: the ids are 0 0 0 0 0. After res_init(), the next id is (ppid ^ pid << 8 ^ pid >> 8) & 0xffff. Expected: random numbers.
- Fix: Set statp->id = arc4random () in res_nmkquery() for each query, and remove the computation in res_ninit() and at the end of res_nmkquery().
- Program: libc-minires/ids.c

## An argument of a batch file is run as a command if it contains &, | or >

- Where: winsup/cygwin/spawn.cc:380
- Cause: worker() lets linebuf::fromargv() (winf.cc) build the command line for .bat and .cmd files, too. That only quotes arguments with blanks, tabs, newlines or double quotes. But Windows passes the line to cmd.exe, which also interprets & | < > ^, so part of an argument gets run or becomes a redirection.
- Example: /tmp/show.bat "a&echo>created" creates the file "created", and the batch file only gets "a". Expected: the batch file gets the whole argument. With arguments from others, such as file names, this is a security hole (known as BatBadBut).
- Fix: If the program is a .bat or .cmd file, put every argument with a special character of cmd.exe into double quotes, and write an embedded double quote as two. That is in linebuf::fromargv() in winf.cc.
- Program: spawn/bat.c

## ACL entry user:NAME:--- doesn't keep the user out if one of his groups has access

- Where: winsup/cygwin/sec/acl.cc:425
- Cause: set_posix_access() only makes a deny ACE for a USER entry for what OTHER_OBJ allows or the mask forbids. What the group entries allow isn't denied, and Windows adds up the rights of the user and all his groups. So a user gets what his groups may do, although his own entry, which alone decides on Linux, doesn't allow it. Commit 7edb6b8d3e81 (2015) changed it to this.
- Example: File of Administrators:Users with user::rwx,user:at:---,group::r-x,mask::r-x,other::---. The user at, who is in Users, can read and execute it; with group::rw- he can also write to it. Expected: EACCES. All local users are in the group None, so setfacl -m u:bob:--- on a file of at:None with mode 0640 should have no effect for bob either.
- Fix: Compute deny for USER entries as (a_perm & ~class_obj) | (~a_perm & (class_obj | other_obj)), and correct the comment at the top of the file.
- Program: sec-acl/userdeny.c

## mkfifo() and mknod() ignore the umask, so every user may open the FIFO

- Where: winsup/cygwin/syscalls.cc:3493, winsup/cygwin/path.cc:2332
- Cause: mknod() passes the mode unchanged to mknod_worker(), and neither that nor symlink_worker() applies the umask. So a FIFO that is made with umask 077 gets mode 0666, and Cygwin checks exactly this mode when somebody opens it. The mkfifo utility relies on the system call for the umask, too.
- Example: umask (077); mkfifo ("f", 0666); stat() says 0666, expected 0600. In a shell: umask 077; mkfifo f; ls -l f shows prw-rw-rw-.
- Fix: In mknod(), call mknod_worker() with mode & ~cygheap->umask (tried with a changed DLL). Don't do it in mknod_worker() itself, because chmod_device() uses that, too.
- Program: syscalls/fifoumask.c

## shm_open() and sem_open() follow symlinks in /dev/shm, and sem_open() can loop forever

- Where: winsup/cygwin/posix_ipc.cc:151
- Cause: Everybody can write to /dev/shm, but shm_open() and sem_open() open files there without O_NOFOLLOW. So another user can plant a symlink, and the victim's shm_open() truncates or changes the file it refers to. With a dangling symlink, sem_open (O_CREAT) alternates between EEXIST and ENOENT forever, with full CPU load, and not even SIGKILL ends the process.
- Example: ln -s FILE /dev/shm/x, then shm_open ("/x", O_CREAT|O_TRUNC|O_RDWR, 0600) empties FILE. ln -s /nonexistent /dev/shm/sem.x, then sem_open ("/x", O_CREAT, 0600, 1) never returns. Linux fails with ELOOP in both cases.
- Fix: Add O_NOFOLLOW to the open() in shm_open() and to both open() calls in sem_open(). Then sem_open() fails with ELOOP instead of trying again.
- Program: posix_ipc/symlink.c

## sem_open() ignores the umask, so others can write to the semaphore's file

- Where: winsup/cygwin/posix_ipc.cc:424
- Cause: sem_open() creates the file with open(), which applies the umask, but then calls fchmod() with the unchanged mode to remove the x bit. So the file gets permissions that the umask forbids, and other users can open and change the semaphore.
- Example: umask (077); sem_open ("/x", O_CREAT|O_EXCL, 0666, 1); /dev/shm/sem.x has mode 0666. On Linux it has 0600, and Linux's manual page says that the umask applies. shm_open() and mq_open() get it right.
- Fix: Call fchmod (fd, mode & ~cygheap->umask), or take st_mode from fstat() and only remove S_IXUSR.
- Program: posix_ipc/umask.c

## dn_expand() and gethostbyname2() hang forever if a compressed name points to itself

- Where: winsup/cygwin/libc/minires.c:867
- Cause: dn_expand() follows compression pointers without a limit, and a pointer alone doesn't use up the output buffer, so a pointer to itself is an endless loop. dn_length1(), which gethostbyname2() uses, has no limit at all. A hostile answer thus hangs the program at full CPU load, and not even SIGKILL ends it. (Windows' resolver, the default, never passes on such a name, but answers that come through /etc/resolv.conf or the program's own sockets can contain it.)
- Example: dn_expand() of the 2 bytes c0 0c at offset 12 of a message never returns; expected: -1 at once. gethostbyname2() hangs if the name of the answer record points to itself.
- Fix: Count the pointers in both functions, and fail after e.g. 127 of them. In dn_length1(), also fail if the length exceeds 255.
- Program: libc-minires/expandloop.c

## res_query() loops forever if the DNS server closes the TCP connection without an answer

- Where: winsup/cygwin/libc/minires.c:358
- Cause: get_tcp_buf() only treats a negative result of read() as an error. At the end of the file, read() returns 0, so the loop goes on forever at full CPU load. Not even SIGKILL ends the process then. This needs /etc/resolv.conf, as Windows' resolver is used otherwise.
- Example: A server answers by UDP with the TC bit, accepts the TCP connection, reads the query and closes the connection. res_query() never returns; expected (and on Linux): -1.
- Fix: In get_tcp_buf(), return -1 if read() returns 0, too.
- Program: libc-minires/tcpeof.c

## A DNS server that closes the TCP connection at once kills the program with SIGPIPE

- Where: winsup/cygwin/libc/minires.c:397
- Cause: get_tcp() sends the length and the query with two write() calls. If the server has already closed the connection, e.g. because of a limit, the first write() makes it send a reset, and the second one raises SIGPIPE, which ends the program. glibc sends both with one writev(), so it only gets an error when it reads.
- Example: A server answers by UDP with the TC bit, then accepts each TCP connection and closes it at once. res_query() ends the program with signal 13, in 1 to 10 of 10 tries; expected: it returns -1. Needs /etc/resolv.conf.
- Fix: Send the length and the query with one call, best with sendmsg() and MSG_NOSIGNAL.
- Program: libc-minires/sigpipe.c

## Nonblocking send() spins forever, even after SIGKILL, once the peer has called shutdown(SHUT_WR)

- Where: winsup/cygwin/fhandler/socket_inet.cc:1806
- Cause: If the send buffer is full, send_internal() waits for FD_WRITE or FD_CLOSE. FD_CLOSE stays set from the moment the peer has half-closed the connection, so the wait ends at once without an error, and the loop tries again forever. It ignores O_NONBLOCK, MSG_DONTWAIT and SO_SNDTIMEO, uses a whole CPU, and no signal gets through, not even SIGKILL.
- Example: The client sends its request, calls shutdown(fd, SHUT_WR) and reads slowly. The server's nonblocking send() never returns once the buffers are full, which stops its event loop. Expected: EAGAIN. Unix domain sockets (socketpair()) do the same.
- Fix: If WSASendTo() still fails with WSAEWOULDBLOCK after FD_CLOSE has ended the wait once, wait for FD_WRITE alone from then on (with a changed DLL, that gives EAGAIN). A blocking send() should then also try again from time to time, in case the peer resets the connection.
- Program: fhandler-socket_inet/halfclose.c

## gethostbyname2() doesn't notice malformed DNS answers, and uses an address 4 GB behind them

- Where: winsup/cygwin/net.cc:1097
- Cause: complen is unsigned, so the two checks (complen = dn_skipname ()) < 0 are never true. After a failure, the code adds 4294967295 to the pointer, and reads there, which normally causes a fault. The function then returns NULL with EFAULT, but h_errno is 0 (no error), and the message is leaked.
- Example: A DNS answer whose header promises two records, but that has only one, followed by bytes like 0x50. Actual: NULL with h_errno 0. Expected: TRY_AGAIN, as the code intends, or NO_RECOVERY, as glibc sets.
- Fix: Make complen an int. Also check that the fixed part of each record and its data end before the end of the message.
- Program: net/corrupt.c

## dn_expand() doesn't escape dots and zero bytes in labels, so names look like others

- Where: winsup/cygwin/libc/minires.c:858
- Cause: dn_expand() copies the bytes of a label unchanged. A dot in a label then looks like the end of the label, and a 0 byte ends the string early, so that a foreign name can look like a trusted one. glibc writes `"\."` and "\000" instead. dn_comp() doesn't understand such escapes either, so it encodes `"john\.doe.example.com"` wrongly.
- Example: A PTR record with the labels "www.good.example\0x", "evil", "test": dn_expand() gives "www.good.example". Expected: `"www\.good\.example\000x.evil.test"`.
- Fix: Escape special characters in dn_expand() as ns_name_ntop() of BIND does: a backslash before . ; \ ( ) @ $ " and \DDD for what isn't printable. Decode them in dn_comp(), and let dn_length1() count them.
- Program: libc-minires/escape.c

## dn_skipname() and dn_expand() accept names that the end of the message cuts off

- Where: winsup/cygwin/libc/minires.c:987
- Cause: dn_skipname() doesn't check the end before it reads the length byte, or for the second byte of a pointer. dn_expand() doesn't check it before the next length byte, or for that second byte. They read 1 or 2 bytes behind the message, and if old data there fits, they return a length beyond the end instead of -1. A program that relies on the check then goes on behind the end.
- Example: dn_skipname(p, eom) with p == eom and the byte c0 there returns 2; "\3www\xc0" at the end of the message returns 6 of 5 bytes. Expected, as on Linux: -1.
- Fix: Compare comp_dn with the end before each byte is read, in dn_skipname(), dn_expand() and dn_length1(), and return -1.
- Program: libc-minires/skipname.c

## syslog() overflows the stack with a long message, which ends the program

- Where: winsup/cygwin/syslog.cc:395
- Cause: vsyslog() puts the whole message on the stack with alloca(), and the format too (line 335). If the message is larger than what is left of the stack, Windows raises STATUS_STACK_OVERFLOW (0xC00000FD) and the process ends with status 127. alloca() never returns NULL, so the check after it does nothing.
- Example: syslog (LOG_INFO, "%s", p) with 3000000 bytes in the main thread (2100000 are enough), or with 100000 bytes in a thread whose stack has 64 KB. Actual: the program ends. Expected: it goes on, as on Linux, where glibc uses malloc().
- Fix: Allocate the message with vasprintf(), and free() it at the end. That also replaces class pass_handler.
- Program: syslog/stack.c

## getpwnam("WORKGROUP+User(5)") and getgrnam("AzureAD+Group") use uninitialized stack memory as a SID

- Where: winsup/cygwin/uinfo.cc:2084
- Cause: construct_sid_from_name() says that it has found a SID although there is none, and its caller then goes on with an uninitialized buffer. This happens with the name of the workgroup, because a computer without a domain has no primary SID. It also happens with "AzureAD+Group" and "IIS APPPOOL+Group", because the code checks logon_sid instead of azure_grp_sid and iis_apppool_grp_sid, so that these names aren't found either if logon_sid isn't known yet.
- Example: On a computer in WORKGROUP, getpwnam ("WORKGROUP+User(5)") returns "Unknown+User", uid -1, with a random SID, or crashes, depending on the stack. Expected: NULL.
- Fix: Check azure_grp_sid and iis_apppool_grp_sid in lines 1839 and 1849, and return false if the SID of the domain that matched is NO_SID.
- Program: uinfo/nosid.c

## getgrgid() and getpwuid() crash for the ids 4097 and 4099

- Where: winsup/cygwin/uinfo.cc:2207
- Cause: These ids stand for a special Azure AD group and a special IIS group, whose SID is looked up in the process token. If the token has no such group, which is normal, the SID is a NULL pointer, and the code reads through it. As cygserver answers such requests with the same code, any user can end it this way (killserver.sh in the same directory shows that).
- Example: getgrgid (4097), "getent group 4099", or any loop over all ids: SIGSEGV. Expected: NULL.
- Fix: Return NULL if azure_grp_sid or iis_apppool_grp_sid is NO_SID. Do the same with logon_sid for the ids 0xffe and 0xfff a few lines above.
- Program: uinfo/badid.c

## cygserver exits if a process is killed while it calls shmget()

- Where: winsup/cygserver/process.cc:482, winsup/cygwin/shm.cc:354
- Cause: The cause is in bsd_helper.cc, line 464: vm_object_duplicate() calls panic(), which ends cygserver, if it can't duplicate the handle of the shared memory into the client. That fails with error 5 if the client has ended since it sent the request. thread::dup_signal_arrived() in process.cc meets the same failure just before, but only logs it. All shared memory, semaphores and message queues of all users are gone then.
- Example: Processes call shmget() in a loop, and get ended with TerminateProcess() (as by kill -f or the task manager). Actual: cygserver exits with status 1, without options after about 700 processes (2 of 3 such runs), with -d, which makes it slower, after 7 to 28. Expected: it goes on. A plain SIGKILL doesn't show it in a single-threaded program, because it waits until the call returns.
- Fix: In bsd_helper.cc, let vm_object_duplicate() log the error and return NULL instead of calling panic(), and let shmget() in sysv_shm.cc return an error then.
- Program: cygserver-process/killed.c

## cygserver loops forever if a client ends with the Windows exit code 259

- Where: winsup/cygserver/process.cc:432
- Cause: check_and_remove_process() takes the exit code 259 (STILL_ACTIVE) for a process that still runs. But the handle of the ended process is signalled, so wait_for_processes() returns at once, again and again. cygserver then uses a whole CPU until it is restarted, and the process keeps its place in the cache forever.
- Example: A program calls msgget(), then cygwin_internal (CW_EXIT_PROCESS, 259, 1) or TerminateProcess() with 259. Actual: cygserver uses 5.0 s of CPU time in 5 s, and with -p 1 it refuses the next client. Expected: 0.0 s and no refusal, as with the exit code 258. exit() of Cygwin never produces this code.
- Fix: Decide with WaitForSingleObject (`_hProcess`, 0) == WAIT_OBJECT_0 whether the process has ended, and keep that in a flag of its own, which is_active() returns, instead of comparing the exit code with STILL_ACTIVE.
- Program: cygserver-process/exit259.c

## cygserver deadlocks if a process with SEM_UNDO ends while another calls semop() with SEM_UNDO

- Where: winsup/cygserver/sysv_sem.cc:1327
- Cause: semop(), SETVAL, SETALL and IPC_RMID lock the mutex of the set first and then the global undo mutex sem_mtx. semexit_myhook(), which runs when a process ends, holds sem_mtx while it locks the mutex of the set. If both happen at once, they wait for each other forever, and then all calls for this set hang, as well as everything with undo entries in all other sets, until cygserver is killed.
- Example: Three processes call semop(+1, SEM_UNDO) and semop(-1, SEM_UNDO) in a loop, while others call semop(-1, SEM_UNDO) on the same set and exit. After 19 to 116 exits, every semop() hangs. cygserver -d shows that one thread has semid[0] and wants sem, and the other one has sem and wants semid[0].
- Fix: In semexit_myhook(), take the undo structure out of the list under sem_mtx, release sem_mtx, and only then lock each set, as FreeBSD does. Entries whose set was removed meanwhile must then be skipped instead of causing a panic(), e.g. by storing the sequence number in each entry.
- Program: cygserver-sysv_sem/exitlock.c

## IPC_RMID at the same time as other calls mixes up the semaphores of unrelated sets

- Where: winsup/cygserver/sysv_sem.cc:666
- Cause: IPC_RMID moves the semaphores of all newer sets and changes their sem_base, semtot and semtots, but only holds the mutex of the set that it removes. semget() changes the same variables under another mutex (Giant), and semop() and semctl() on other sets only hold the mutex of their own set. So sets end up sharing memory, and values get lost or overwritten.
- Example: Six processes each create a private set of 5 semaphores, use SETALL, 5 semop() calls and GETALL on it, and remove it, in a loop. After some 40 to 1000 rounds, they read values of other processes' sets, expected: always their own.
- Fix: Let IPC_RMID hold Giant, as semget() does, and also the mutexes of all sets that it moves while it moves them (FreeBSD does that in sem_remove()). Let semget() hold the mutex of the new set while it fills it in.
- Program: cygserver-sysv_sem/rmrace.c

## semop() decrements the winner's wait count in the wrong semaphore after another set was removed

- Where: winsup/cygserver/sysv_sem.cc:1171
- Cause: IPC_RMID moves the semaphores of all newer sets down in the array, but semop() still uses the semptr from before msleep() when it does semncnt-- or semzcnt--. So another semaphore loses a waiter in its count, and the right one keeps one too many. As semop() only wakes waiters if the count isn't 0, a process that waits for the other semaphore then sleeps forever although the semaphore is free.
- Example: Create sets A, B, C; one process waits in semop(-1) for B, one for C; remove A; semop(+1) on B, then on C. The process that waits for C never wakes up, and GETVAL of C is 1. Expected: it goes on.
- Fix: After msleep() and the check that the set still exists, compute it again: semptr = &semaptr->sem_base[sopptr->sem_num]. FreeBSD did the same later.
- Program: cygserver-sysv_sem/moved.c

## msgctl (IPC_STAT) can return the data of a removed queue or of another one

- Where: winsup/cygserver/sysv_msg.cc:499
- Cause: msgctl() releases msq_mtx, and then copies directly from the shared msqid_ds to the program. In between, others can remove the queue, and msgget() can reuse the slot. Then the call succeeds with msg_qbytes 0, or with the data of a queue that the caller may have no permission to read.
- Example: 4 processes call IPC_STAT while another one keeps removing and creating the queue. 77 of 154399 successful calls returned a removed queue, and 1 another queue, expected EINVAL or the data from before. FreeBSD copies the structure under the lock.
- Fix: In case IPC_STAT, copy `*msqptr` to the local msqbuf while the lock is held, and give msqbuf to copyout().
- Program: cygserver-sysv_msg/stat.c

## shmat() of an unreadable segment loops forever if another segment is attached

- Where: winsup/cygwin/shm.cc:388
- Cause: shmget() asks cygserver for the size with IPC_STAT. If the process may not read the segment, that fails, and the entry gets the size argument, which is 0 when shmat() calls shmget() itself. mmap_alloc.alloc() with size 0 then looks at the same address again and again if the last address that it returned is in use, and never returns; this happens before cygserver could refuse with EACCES.
- Example: A process has one segment attached, and calls shmat (id2, NULL, 0) with the id of a segment that it may not read, e.g. one with mode 0600 of another user. It uses 100 % of a CPU forever, and even SIGKILL doesn't end it, only kill -f; expected: -1 with EACCES.
- Fix: Get the size from the handle with NtQuerySection() instead of IPC_STAT, or let cygserver send it with the reply to shmget.
- Program: shm/denied.c

## exec() passes the handles of all segments on to the new program

- Where: winsup/cygwin/shm.cc:382
- Cause: cygserver creates the handles as inheritable, because the child of fork() needs them. Nothing closes them or makes them non-inheritable before exec(), so each program that the process starts gets them, doesn't know them, and passes them on, too. A removed segment stays in memory as long as any of these programs runs, e.g. a daemon.
- Example: Attach 3 segments, fork(), and execl() in the child: the new program has 3 section handles that it doesn't know; expected 0, because on Linux exec() detaches everything.
- Fix: Before exec() creates the process, clear HANDLE_FLAG_INHERIT of all handles in ssh_list, and set it again if exec() fails.
- Program: shm/execleak.c

## bindresvport() hangs in all processes after one was killed while using it

- Where: winsup/cygwin/net.cc:2278
- Cause: The function takes the last used port out of the memory that all Cygwin processes share, and leaves -1 there until next_free_port() has found another one. If the process ends in between, nobody restores the value. Then every later bindresvport(), and rresvport(), waits in an endless loop with yield(), until all Cygwin processes have ended.
- Example: A process with 8 threads that call bindresvport() is ended by SIGTERM or SIGKILL. Actual: bindresvport() in any other process never returns. Expected: a port. With one thread, this is rare: 60 kills didn't show it.
- Fix: Don't use the value as a lock: read it, find a port, and store the new one. Two processes that choose the same port are no problem, as bind() then fails with EADDRINUSE, and the loop goes on.
- Program: net/bindresvport.c

## bind() follows a dangling symbolic link and creates the socket at its target

- Where: winsup/cygwin/fhandler/socket_local.cc:858
- Cause: bind() resolves the name with PC_SYM_FOLLOW. If the name is a symbolic link whose target doesn't exist, it creates the socket's file there. POSIX says that bind() must fail with EADDRINUSE if the name is a symbolic link, which also protects from links that others put into /tmp.
- Example: symlink ("target", "link"), then bind() to "link". Actual: 0, and "target" is a socket. Expected: -1 with EADDRINUSE.
- Fix: Use PC_SYM_NOFOLLOW there. (Tried.)
- Program: fhandler-socket_local/symlink.c

## spawnlp() and spawnlpe() run a program in the current directory although it isn't in PATH

- Where: winsup/cygwin/spawn.cc:1034
- Cause: spawnlp() and spawnlpe() call find_exec() without FE_NNF. If the program isn't in PATH, find_exec() then returns the absolute path of that name in the current directory, and spawnve() runs it. spawnvp(), spawnvpe() and execlp() use FE_NNF and fail with ENOENT; commit b61dc22adaf8 forgot these two.
- Example: PATH=/usr/bin:/bin, and the current directory contains an executable "myprog". spawnlp (`_P_WAIT`, "myprog", "myprog", NULL) runs it; expected: -1 with ENOENT, as from spawnvp(). In a directory that others can write to, this is a security hole.
- Fix: Use `find_exec (file, buf, "PATH", FE_NNF) ?: ""` in both functions, as spawnvp() does. A DLL with this change passed the test.
- Program: spawn/cwdexec.c

## mkdir() as SYSTEM ignores the mode, and chmod() of the directory always fails

- Where: winsup/cygwin/sec/base.cc:523
- Cause: If the owner of a directory is SYSTEM or Administrators and has a second entry in the ACL, get_posix_access() returns that entry as type USER. set_posix_access() refuses such accounts as USER since commit 98112b9f6f90, so add_access_denied_ace() or add_access_allowed_ace() gets a NULL SID and fails. set_created_file_access() then leaves the inherited permissions in place, which nobody notices, and each later chmod() or chown() fails with EACCES (the cause is in sec/acl.cc, lines 927, 996 and 263-272).
- Example: A service that runs as SYSTEM calls mkdir ("dir", 0700) where SYSTEM, CREATOR OWNER and Users have inheritable entries, as in C:\ProgramData. Actual: mode 0750, Users can read it, and chmod 700 says "Permission denied". Expected: mode 0700. Also, as administrator in a directory that inherits `C:\'s` entries: chown SYSTEM:SYSTEM x; chmod 640 x fails.
- Fix: In get_posix_access() in sec/acl.cc, replace both "type = USER;" for the owner's second entry with "id = ace_sid.get_id (TRUE, &type, &cldap);", so that these accounts become GROUP entries, as they are everywhere else. With a changed DLL, mkdir() and chmod() then worked.
- Program: sec-base/systemdir.sh

## For a file with an empty DACL, acl() reports rwx for all, and chown() grants it

- Where: winsup/cygwin/sec/acl.cc:780
- Cause: get_posix_access() treats a DACL without entries like a missing one. But with an empty DACL, Windows denies everything. So acl() reports rwx for everybody, and chown(), which writes these entries back, makes the file accessible to everybody.
- Example: A Windows program creates a file, then icacls f /inheritance:r removes all its ACEs: getfacl f shows user::rwx,group::rwx,other::rwx, but cat f fails with EACCES. An administrator's chgrp Users f then makes the mode 0777. Expected: no permissions before and after.
- Fix: Give full permissions only if !acl_exists || !acl, and none if acl->AceCount is 0.
- Program: sec-acl/emptydacl.c

## setfacl -x with -m gives rwx to the user it should remove

- Where: winsup/utils/setfacl.c:281
- Cause: With -x and -m together, modacl() marks an entry to delete with the permission ILLEGAL_MODE (0xffffffff). If the file's ACL has no such entry, the else branch adds the marked entry instead of ignoring it. So the user or group gets rwx, and the recomputed mask becomes rwx, too.
- Example: On a file with mode 640 and no entry for Guest: setfacl -x u:Guest -m u:Administrator:r-- a. Actual: exit status 0, and the ACL has user:Guest:rwx and mask::rwx. Expected, as on Linux: no entry for Guest, and mask::r--.
- Fix: In modacl(), if a_perm is ILLEGAL_MODE, call delace() if t < tcnt, and do nothing otherwise.
- Program: utils-setfacl/absent-grant.sh

## setfacl -b gives the group permissions that the mask had withheld

- Where: winsup/utils/setfacl.c:459
- Cause: delallacl() removes the mask entry, but leaves the entry of the owning group as it is. Permissions of the group that the mask had turned off become effective. Linux's setfacl first removes from the group's entry what the mask doesn't allow. Cygwin's FAQ recommends setfacl -b to protect SSH keys.
- Example: A directory has the default entries g::rwx, u:Guest:rwx and m::rwx, and mktemp creates a file in it with mode 0600 (group::rwx, mask::---). Then setfacl -b FILE changes the mode from -rw------- to -rw-rwx---. On Linux, it stays -rw-------.
- Fix: In delallacl(), if action has DeleteExt, AND a_perm of GROUP_OBJ with that of CLASS_OBJ before deleting entries. Do the same for DEF_GROUP_OBJ and DEF_CLASS_OBJ.
- Program: utils-setfacl/remove-all-mask.sh

## mq_send() works on O_RDONLY queues, mq_receive() on O_WRONLY queues

- Where: winsup/cygwin/fhandler/mqueue.cc:835
- Cause: mq_timedsend() and mq_timedrecv() never look at the access mode with which the descriptor was opened. A reader can add messages, and a writer can take messages away from the real reader.
- Example: mq_send(mq_open("/q", O_RDONLY), "x", 1, 0). Actual: 0, the message is sent. Expected (POSIX, Linux): -1, EBADF.
- Fix: Fail with EBADF in mq_timedsend() if (get_flags () & O_ACCMODE) == O_RDONLY, and in mq_timedrecv() if it is O_WRONLY.
- Program: fhandler-mqueue/access.c

## Commented-out lines of /etc/passwd and /etc/group are still used

- Where: winsup/cygwin/uinfo.cc:1735
- Cause: fetch_account_from_line() searches the raw line for the SID or the id, and never checks whether it begins with "#". So an entry that somebody has commented out still applies, with a name that begins with "#". For the same reason, getpwnam (`"one:*"`) finds the user "one", as the text is compared, not the fields.
- Example: /etc/passwd has `"#old:*:5001:..."` with the SID of the current user: the user is called "#old", with uid 5001 and the old home directory. Expected: the line is ignored, as by glibc.
- Fix: Return NULL in fetch_account_from_line() if the line begins with "#", and skip such lines in pg_ent::enumerate_file() in passwd.cc, too.
- Program: uinfo/comment.c

## A group without a SID in /etc/group gets the SID of another group

- Where: winsup/cygwin/uinfo.cc:582
- Cause: When /etc/passwd or /etc/group changes, the cached entries are dropped, but their memory is used again without clearing it. If a new line has no SID, parse_group() and parse_passwd() leave the old SID of that place in the entry. From then on, files of the other group or user show the wrong gid or uid, and chgrp to the new group sets the other one.
- Example: /etc/group has "guests:S-1-5-32-546:7000:" and a process looks it up. Then a line "posix::5000:" is added above, and looked up: files of S-1-5-32-546 now have the gid 5000. Expected: 7000.
- Fix: In add_line(), clear the element of pwdgrp_buf with memset() before calling the parse function.
- Program: uinfo/stalesid.c

## "db_home: /%H/cygwin" makes //cygwin, a network server, the home of some users

- Where: winsup/cygwin/uinfo.cc:909
- Cause: If a user has no home directory in Windows, e.g. because he has never logged on, %H is replaced with nothing. The example of the manual then gives "//cygwin", which Cygwin takes for a server in the network, and "/%H" gives "/". The manual says that the next schema or the default is used if one gives nothing.
- Example: "db_home: /%H/cygwin", then "getent passwd Guest": the home is //cygwin. Expected: /home/Guest.
- Fix: Return NULL from fetch_from_path() if fetch_windows_home() returns NULL for %H, so that get_home() tries the next schema.
- Program: uinfo/nohome.sh

## getpwnam("W+User(5)") matches any domain that begins with the given letters

- Where: winsup/cygwin/uinfo.cc:1911
- Cause: For names of the form DOMAIN+User(RID), wcsncasecmp() only compares as many characters as the name has before the "+", so a prefix or an empty domain matches. The result is an "Unknown+User" with uid -1 for a user who doesn't exist. On a computer ACME-PC1 in the domain ACME, "ACME+User(1234)" gets the SID of the computer instead of the domain's, because the computer is checked first.
- Example: On the computer WINVM, getpwnam ("W+User(5)") or getpwnam ("+User(5)") returns "Unknown+User", uid 4294967295. Expected: NULL.
- Fix: In the three comparisons of construct_sid_from_name(), also require that the domain's name has exactly sep - name characters.
- Program: uinfo/domprefix.c

## Quotes in the Windows PATH: a lone quote becomes the current directory, others cut paths

- Where: winsup/cygwin/path.cc:1682
- Cause: If an element of %PATH% begins with a quote, conv_path_list() removes its last character without checking that it is a quote, too. An element that is only a quote makes the length underflow, and an empty element results, which means the working directory. A quoted path with a semicolon, which Windows allows, is split at the semicolon.
- Example: Start a Cygwin program from Windows with PATH=C:\Windows;";C:\b. Actual: PATH=/cygdrive/c/Windows::/cygdrive/c/b. Expected: no empty element. "C:\Program Files without the closing quote gives /cygdrive/c/Program File, and "C:\a;b" gives /cygdrive/c and b".
- Fix: Only remove the last character if the element has at least 2 and the last one is a quote, and treat a lone quote as an empty element. With ENV_CVT, don't split at semicolons between quotes.
- Program: path/env_quote.c

## Reading /proc/PID/environ can hang the other program for good, and SIGKILL doesn't end it

- Where: winsup/cygwin/pinfo.cc:785
- Cause: For PICOM_ENVIRON, a thread in the target process walks through environ and its strings twice, without protection, while the program may change them. If the memory is gone, the thread faults again and again while it holds lock_process, which is also the lock of the descriptor table, so the process can't even exit. If only the lengths change between the two passes, the reader waits for 1 s and gets nothing.
- Example: A program with one thread sets environ to a new large array and frees the old one, in a loop, and another program reads its /proc/PID/environ. After about 10 reads it hangs, and kill -9 has no effect. With setenv() in a loop instead, 10 of 23 reads returned nothing. On Linux, over a million reads all work.
- Fix: Copy the environment into one buffer within `__try/__except` (which also bounds the length), then send the size of the copy and the copy. Send 0 after a fault.
- Program: pinfo/environrace.c

## Reading /proc/PID/environ of a Windows program applies its CYGWIN options to the reader

- Where: winsup/cygwin/pinfo.cc:1207
- Cause: `_pinfo::environ()` converts the environment of a native program with win32env_to_cygenv() from environ.cc, which is meant for the process's own environment. That function calls parse_options() for a CYGWIN variable, which changes the global options of the reading process. It also adds a TERM variable to the output if the other program has none.
- Example: A native program runs with CYGWIN=winsymlinks:lnk. Another program reads its /proc/PID/environ, and from then on its own symlink() calls make .lnk files. Expected: no side effect. For a program without TERM, the file shows TERM=xterm-256color.
- Fix: Don't use win32env_to_cygenv() here: convert the block directly with sys_wcstombs_no_path() into the result buffer. Or make that function skip parse_options() and TERM if posify is false.
- Program: pinfo/environopt.c

## getusershell() returns every word of the comments in /etc/shells

- Where: winsup/cygwin/syscalls.cc:4397
- Cause: getusershell() splits /etc/shells into words and doesn't know that # begins a comment. So a shell that the administrator has commented out with "# /bin/zsh" is still returned as valid, and so are words like "Shells". glibc and the BSDs skip comments.
- Example: /etc/shells contains "# Shells that users may have:", "/bin/sh" and "# /bin/zsh". getusershell() returns "#", "Shells", ..., "/bin/sh", "#", "/bin/zsh", expected only "/bin/sh".
- Fix: As glibc does, skip everything in a line before the first '/', end a name at whitespace or '#', and skip the rest of the line after a '#'.
- Program: syscalls/usershell.c

## recvfrom() on an unconnected UDP socket fails with ENETRESET after an ICMP "TTL exceeded" message

- Where: winsup/cygwin/fhandler/socket_inet.cc:966
- Cause: set_socket_handle() switches off WSAECONNRESET for UDP sockets, but not its sibling WSAENETRESET (SIO_UDP_NETRESET). So if a router reports that one sent datagram ran out of hops, a later recvfrom() fails, although this has nothing to do with the other peers. On Linux, an unconnected socket doesn't get such errors, and a server may end because of it.
- Example: A UDP server sends to some address, and a router on the way answers with ICMP type 11. Actual: the next recvfrom() = -1 with ENETRESET. Expected: it goes on waiting. The program makes the ICMP message itself, with a raw socket, so it needs ADMIN=1.
- Fix: Also call WSAIoctl() with SIO_UDP_NETRESET, i.e. `_WSAIOW` (IOC_VENDOR, 15), and FALSE. (Tried.)
- Program: fhandler-socket_inet/netreset.c

## semctl() can release the mutex that another thread of the same process holds

- Where: winsup/cygserver/sysv_sem.cc:849
- Cause: After GETALL, IPC_STAT or a failed copyin(), semctl() has already unlocked the set, or never locked it. At done2 it unlocks again if mtx_owned() says so, but that only compares process IDs, so it is also true while a semop() of another thread of the process holds the mutex. Then two calls change the set at once, so semop() isn't atomic anymore and changes can get lost.
- Example: One thread loops in semctl (GETALL), another one in a semop() that tries to take semaphores 0 and 1 and always fails, as 1 is never free. Another process takes semaphore 0, which is always free, with IPC_NOWAIT, and sometimes gets EAGAIN, expected: success. It takes some hundred to some thousand tries with cygserver -d, whose output makes it slower; without -d, it did not happen in a minute.
- Fix: Remember in a local variable of semctl() whether this call holds the mutex, and use that at done2 instead of mtx_owned().
- Program: cygserver-sysv_sem/threads.c
