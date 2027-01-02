/* If the function returns WLOG_STOP_SCAN, wlog_scan_backward() goes on with the
   next block if the log is longer than its buffer (32 KB, on Linux 16 KB). */
#include "common.h"

#define N 2000
static int *calls, garbage;
static int
stop (struct wlog_rec *r, long data)
{
  ++*calls;
  if (*calls <= 3)
    printf ("  call %d: w_offset %d, w_pathlen %d, w_path %.10s\n", *calls, r->w_offset, r->w_pathlen, r->w_path);
  return WLOG_STOP_SCAN;
}

static int
bad (int pathlen, int n)
{
  int st;
  setup ();
  for (int i = 1; i <= n; i++)
    append (i, pathlen, 20);
  long size = lseek (wf.w_rfd, 0, SEEK_END);
  printf ("path of %d bytes, log of %ld bytes:\n", pathlen, size);
  *calls = 0;
  pid_t pid = fork ();
  if (!pid)
    {
      wlog_scan_backward (&wf, 0, stop, 0);
      _exit (0);
    }
  waitpid (pid, &st, 0);
  wlog_close (&wf);
  unlink (wf.w_file);
  if (*calls == 1 && !st)
    return 0;
  printf ("BUG: the function returned WLOG_STOP_SCAN, but was called %d times%s, expected: once\n",
	  *calls, WIFSIGNALED (st) ? ", and the process crashed" : "");
  return 1;
}

#include <sys/mman.h>
int
main (void)
{
  calls = mmap (NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  int b = bad (20, 100);	/* short log */
  b |= bad (10, N);		/* 64 bytes per record */
  b |= bad (20, N);
  b |= bad (31, N);
  if (!b)
    puts ("ok");
  return b;
}
