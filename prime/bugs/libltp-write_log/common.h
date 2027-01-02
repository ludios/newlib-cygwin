#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>
#include "write_log.h"

static struct wlog_file wf;

static void
setup (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  snprintf (wf.w_file, sizeof wf.w_file, "/tmp/wlog.%d", (int) getpid ());
  if (wlog_open (&wf, 1, 0600))
    printf ("wlog_open: %s", Wlog_Error_String), exit (2);
}

static int
append (int id, int pathlen, int patternlen)
{
  struct wlog_rec r = { .w_pid = id, .w_offset = id };
  r.w_pathlen = pathlen;
  memset (r.w_path, 'f', pathlen);
  strcpy (r.w_host, "host");
  r.w_hostlen = 4;
  r.w_patternlen = patternlen;
  memset (r.w_pattern, 'p', patternlen);
  return wlog_record_write (&wf, &r, -1);
}
