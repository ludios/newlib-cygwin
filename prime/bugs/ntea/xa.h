#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <pthread.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#ifdef __CYGWIN__
#include <attr/xattr.h>
#else
#include <sys/xattr.h>
#endif
static const char *err (long r, int e) { return r < 0 ? strerror (e) : "success"; }
static void start (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char d[] = "xaXXXXXX"; if (!mkdtemp (d) || chdir (d)) perror (d);
  close (open ("f", O_CREAT|O_RDWR, 0644));
}
