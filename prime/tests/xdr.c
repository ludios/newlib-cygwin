/* xdr.c: tests of the XDR functions, which encode data for remote calls

   Only old programs use those of Cygwin, because the import library no longer
   has them.  glibc doesn't have them, either.

   test.h describes how to run them. */

#include "test.h"

#ifdef __CYGWIN__
#include <arpa/inet.h>
#include <dlfcn.h>

/* From <rpc/xdr.h> */
typedef struct xdr XDR;
enum { XDR_ENCODE, XDR_DECODE };

struct xdr
{
  int x_op;
  const struct
  {
    int (*getlong) (XDR *, long *);
    int (*putlong) (XDR *, const long *);
    int (*getbytes) (XDR *, char *, unsigned);
    int (*putbytes) (XDR *, const char *, unsigned);
    unsigned (*getpos) (XDR *);
    int (*setpos) (XDR *, unsigned);
    int32_t *(*inline_) (XDR *, unsigned);
    void (*destroy) (XDR *);
    int (*getint32) (XDR *, int32_t *);
    int (*putint32) (XDR *, const int32_t *);
  } *ops;
  void *others[4];
};

enum { DIED, MOREREQS, IDLE };

/* Find a function of the DLL. */
#define FIND(type, name, arguments) \
  type (*name) arguments = (type (*) arguments) dlsym (RTLD_DEFAULT, #name); \
  CHECK (name)

static int
read_or_nothing (int *fd, void *data, int size)
{
  int res = read (*fd, data, size);
  return res < 0 && errno == EAGAIN ? 0 : res;
}

static int
write_all (int *fd, void *data, int size)
{
  return write (*fd, data, size);
}

/* Make a stream of records that writes to a pipe, or reads from it without
   waiting. */
static void
make_stream (XDR *xdrs, int op, int *fd)
{
  FIND (void, xdrrec_create,
	(XDR *, unsigned, unsigned, void *, int (*) (int *, void *, int),
	 int (*) (int *, void *, int)));
  FIND (int, __xdrrec_setnonblock, (XDR *, int));
  xdrs->x_op = op;
  xdrrec_create (xdrs, 100, 100, fd, read_or_nothing, write_all);
  if (op == XDR_DECODE)
    {
      set_nonblocking (*fd, true);
      CHECK (__xdrrec_setnonblock (xdrs, 0));
    }
}

/* Write numbers in the order of the network. */
static void
send_numbers (int fd, int count, const uint32_t *numbers)
{
  for (int i = 0; i < count; i++)
    {
      uint32_t n = htonl (numbers[i]);
      CHECK (write (fd, &n, 4) == 4);
    }
}

FIX (negative_long, 5, "xdr_long() also decodes negative numbers")
{
  FIND (int, xdr_long, (XDR *, long *));
  FIND (void, xdrmem_create, (XDR *, char *, unsigned, int));
  FIND (int, xdrrec_endofrecord, (XDR *, int));
  FIND (int, __xdrrec_getrec, (XDR *, int *, int));
  char buffer[8] __attribute__ ((aligned (4)));
  int fds[2], state;
  long n;
  XDR out, in;
  for (int offset = 0; offset < 4; offset++)
    {
      n = -5;
      xdrmem_create (&out, buffer + offset, 4, XDR_ENCODE);
      CHECK (xdr_long (&out, &n));
      n = 0;
      xdrmem_create (&in, buffer + offset, 4, XDR_DECODE);
      CHECK (xdr_long (&in, &n) && n == -5);
    }
  CHECK (pipe (fds) == 0);
  make_stream (&out, XDR_ENCODE, &fds[1]);
  make_stream (&in, XDR_DECODE, &fds[0]);
  CHECK (xdr_long (&out, &n) && xdrrec_endofrecord (&out, 1));
  CHECK (__xdrrec_getrec (&in, &state, 0));
  n = 0;
  CHECK (xdr_long (&in, &n) && n == -5);
}

FIX (records, 5, "__xdrrec_getrec() receives records that come in pieces")
{
  FIND (int, __xdrrec_getrec, (XDR *, int *, int));
  int fds[2], state;
  int32_t n;
  XDR in;
  CHECK (pipe (fds) == 0);
  make_stream (&in, XDR_DECODE, &fds[0]);
  /* One fragment, in two pieces */
  send_numbers (fds[1], 2, (uint32_t[]) { 0x80000008, 11 });
  CHECK (!__xdrrec_getrec (&in, &state, 0) && state != DIED);
  CHECK (!__xdrrec_getrec (&in, &state, 0) && state == IDLE);
  send_numbers (fds[1], 1, (uint32_t[]) { 22 });
  CHECK (__xdrrec_getrec (&in, &state, 0));
  CHECK (in.ops->getint32 (&in, &n) && n == 11);
  CHECK (in.ops->getint32 (&in, &n) && n == 22);
  CHECK (!in.ops->getint32 (&in, &n));
  /* Two fragments, and an empty third one */
  send_numbers (fds[1], 5, (uint32_t[]) { 4, 33, 4, 44, 0x80000000 });
  CHECK (!__xdrrec_getrec (&in, &state, 0) && state == MOREREQS);
  CHECK (!__xdrrec_getrec (&in, &state, 0) && state == MOREREQS);
  CHECK (__xdrrec_getrec (&in, &state, 0));
  CHECK (in.ops->getint32 (&in, &n) && n == 33);
  CHECK (in.ops->getint32 (&in, &n) && n == 44);
  CHECK (!in.ops->getint32 (&in, &n));
  /* An empty fragment that isn't the last */
  send_numbers (fds[1], 1, (uint32_t[]) { 0 });
  CHECK (!__xdrrec_getrec (&in, &state, 0) && state == DIED);
}
#endif
