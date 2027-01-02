/* cygserver.conf says that kern.ipc.msgseg may be up to 65535. */
#include "server.h"
int
main (void)
{
  char buf[4096];
  setvbuf (stdout, NULL, _IONBF, 0);
  server_config = "kern.ipc.msgseg 40000\n";
  int ok = try_server (buf, sizeof buf);
  printf ("%s: cygserver with \"kern.ipc.msgseg 40000\" %s, expected to start, as cygserver.conf says \"Max: 65535\". Its output: %s\n",
	  ok ? "ok" : "BUG", ok ? "started" : "ended", buf);
  stop_server ();
}
