/* A fake DNS server on 127.0.0.1, in a child process, and a resolver that asks it. */
#include <arpa/inet.h>
#include <arpa/nameser.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <resolv.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

struct ns { int udp, tcp; struct sockaddr_in a; pid_t pid; };

static void die (const char *s) { printf ("FAILED: %s: %s\n", s, strerror (errno)); exit (2); }

/* UDP and TCP sockets with the same port */
static struct ns ns_open (void)
{
  struct ns n; socklen_t l = sizeof n.a;
  for (int i = 0; i < 20; i++)
    {
      memset (&n, 0, sizeof n);
      n.a.sin_family = AF_INET; n.a.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
      n.udp = socket (AF_INET, SOCK_DGRAM, 0);
      n.tcp = socket (AF_INET, SOCK_STREAM, 0);
      if (bind (n.udp, (void *) &n.a, sizeof n.a) || getsockname (n.udp, (void *) &n.a, &l)) die ("bind");
      if (!bind (n.tcp, (void *) &n.a, sizeof n.a) && !listen (n.tcp, 5)) return n;
      close (n.udp); close (n.tcp);
    }
  die ("no port"); return n;
}

/* Make m, a query of len bytes, an answer with this rcode and, if ip isn't NULL, an A record for it. */
static int ns_answer (unsigned char *m, int len, int rcode, const char *ip)
{
  int i = 12; while (m[i]) i += m[i] + 1;	/* Drop what comes after the question */
  len = i + 5; m[10] = m[11] = 0;
  m[2] |= 0x80; m[3] = 0x80 | rcode; m[7] = ip != NULL;
  if (ip)
    {
      static const unsigned char rr[12] = {0xc0, 12, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4};
      memcpy (m + len, rr, 12); inet_pton (AF_INET, ip, m + len + 12); len += 16;
    }
  return len;
}

/* The name in the question, as text */
static const char *ns_name (const unsigned char *m, int len)
{
  static char s[1100]; char *p = s;
  for (m += 12; *m; m += *m + 1) { memcpy (p, m + 1, *m); p += *m; *p++ = '.'; }
  *p = 0;
  return s;
}

/* Start serve (ns) in a child, which ends by itself after 40 s */
static void ns_start (struct ns *n, void serve (struct ns *))
{
  n->pid = fork ();
  if (!n->pid) { alarm (40); serve (n); _exit (0); }
  close (n->udp); close (n->tcp);
}

/* The simplest server: answer (m, len, number of query) returns the length of the answer or 0 */
static int (*ns_cb) (unsigned char *, int, int);
static void ns_loop (struct ns *n)
{
  unsigned char m[4096]; struct sockaddr_in c; 
  for (int i = 0;; i++)
    {
      socklen_t l = sizeof c; int r = recvfrom (n->udp, m, sizeof m, 0, (void *) &c, &l);
      if (r > 0 && (r = ns_cb (m, r, i)) > 0) sendto (n->udp, m, r, 0, (void *) &c, l);
    }
}

static void rm_conf (void) { unlink ("/etc/resolv.conf"); }
/* Without /etc/resolv.conf, Cygwin asks Windows' resolver */
static void write_conf (const char *s)
{
#ifdef __CYGWIN__
  FILE *f = fopen ("/etc/resolv.conf", "w"); if (!f) die ("/etc/resolv.conf");
  fputs (s, f); fclose (f);
#endif
}
static void use_ns (struct ns *n, int count)
{
  write_conf ("nameserver 127.0.0.1\nsearch corp.example\n");
  if (res_init ()) die ("res_init");
  _res.nscount = count;
  for (int i = 0; i < count; i++) _res.nsaddr_list[i] = n[i].a;
  _res.retrans = 2; _res.retry = 2;
}
static double now (void)
{
  struct timespec t; clock_gettime (CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9;
}

#ifdef __CYGWIN__
#include <sys/cygwin.h>
#include <windows.h>
#undef DELETE
#endif
/* Run f in a child for at most t seconds. Returns its wait status, or -1 if it hung. */
static int run (void f (void), double t)
{
  int st = 0; double t0 = now ();
  pid_t pid = fork ();
  if (!pid) { f (); _exit (0); }
  while (!waitpid (pid, &st, WNOHANG)) { usleep (50000); if (now () - t0 > t) goto hung; }
  return st;
hung:
  kill (pid, 9);
  for (t0 = now (); now () - t0 < 5; usleep (50000)) if (waitpid (pid, &st, WNOHANG)) return -1;
#ifdef __CYGWIN__
  printf ("(SIGKILL doesn't end the process, either)\n");
  TerminateProcess (OpenProcess (PROCESS_TERMINATE, 0, cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid)), 1);
#endif
  waitpid (pid, &st, 0);
  return -1;
}
