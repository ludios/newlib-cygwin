/* FS_IOC_SETFLAGS with FS_ENCRYPT_FL loses the file position, and child
   processes don't get the descriptor anymore. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <cygwin/fs.h>
int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    return lseek (atoi (argv[1]), 0, SEEK_CUR) == -1;
  unlink ("enc");
  int fd = open ("enc", O_CREAT | O_RDWR | O_TRUNC, 0600), status;
  write (fd, "abc", 3);
  __uint64_t flags = 0;
  ioctl (fd, FS_IOC_GETFLAGS, &flags);
  flags |= FS_ENCRYPT_FL;
  int res = ioctl (fd, FS_IOC_SETFLAGS, &flags);
  write (fd, "def", 3);
  char buf[10] = { 0 }, num[10];
  pread (fd, buf, 9, 0);
  sprintf (num, "%d", fd);
  if (!fork ())
    {
      execl (argv[0], argv[0], num, NULL);
      _exit (2);
    }
  wait (&status);
  unlink ("enc");
  printf ("%s: ioctl() = %d, after writing 'def' the file contains '%s', and a program started by exec() %s use the descriptor; expected 'abcdef' and that it can\n",
	  strcmp (buf, "abcdef") || status ? "BUG" : "ok", res, buf,
	  status ? "can't" : "can");
  return 0;
}
