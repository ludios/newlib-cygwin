/* poll.cc. Implements poll(2) via usage of select(2) call.

   This file is part of Cygwin.

   This software is a copyrighted work licensed under the terms of the
   Cygwin license.  Please consult the file "CYGWIN_LICENSE" for
   details. */

#define FD_SETSIZE 16384		// lots of fds
#include "winsup.h"
#include <sys/poll.h>
#include <sys/param.h>
#include <stdlib.h>
#define USE_SYS_TYPES_FD_SET
#include "cygerrno.h"
#include "path.h"
#include "fhandler.h"
#include "dtable.h"
#include "cygheap.h"
#include "pinfo.h"
#include "sigproc.h"
#include "select.h"

/* What poll() reports if the other end is closed, or 0 if it can't tell. */
short
fhandler_pipe::poll_hup ()
{
  switch (get_device ())
    {
    case FH_PIPER:
      return POLLHUP;
    case FH_PIPEW:
      return POLLERR;
    default:
      return 0;
    }
}

short
fhandler_fifo::poll_hup ()
{
  return reader ? POLLHUP : writer ? POLLERR : 0;
}

short
fhandler_pty_common::poll_hup ()
{
  return POLLHUP;
}

/* us is the timeout in microseconds, or -1 if there is none. */
static int
do_poll (struct pollfd *fds, nfds_t nfds, LONGLONG us)
{
  int max_fd = 0;
  int invalid_fds = 0;
  fd_set *read_fds, *write_fds, *except_fds;

  for (unsigned int i = 0; i < nfds; ++i)
    if (fds[i].fd > max_fd)
      max_fd = fds[i].fd;
  /* Larger ones are never open, so don't make space for them. */
  max_fd = MIN (max_fd, OPEN_MAX - 1);

  size_t fds_size = howmany (max_fd + 1, NFDBITS) * sizeof (fd_mask);

  read_fds = (fd_set *) alloca (fds_size);
  write_fds = (fd_set *) alloca (fds_size);
  except_fds = (fd_set *) alloca (fds_size);

  if (!read_fds || !write_fds || !except_fds)
    {
      set_errno (EINVAL);	/* According to SUSv3. */
      return -1;
    }

  memset (read_fds, 0, fds_size);
  memset (write_fds, 0, fds_size);
  memset (except_fds, 0, fds_size);

  for (unsigned int i = 0; i < nfds; ++i)
    {
      fds[i].revents = 0;
      cygheap_fdget cfd (fds[i].fd, false, false);
      if (cfd >= 0)
	{
	  if (fds[i].events & POLLIN)
	    FD_SET(fds[i].fd, read_fds);
	  if (fds[i].events & POLLOUT)
	    FD_SET(fds[i].fd, write_fds);
	  if ((fds[i].events & POLLPRI) || cfd->poll_hup ())
	    FD_SET(fds[i].fd, except_fds);
	}
      else if (fds[i].fd >= 0)
	{
	  ++invalid_fds;
	  fds[i].revents = POLLNVAL;
	}
    }

  /* Invalid fds? */
  if (invalid_fds > 0)
    {
      /* Only invalid fds?  Return. */
      if ((nfds_t) invalid_fds == nfds)
	return invalid_fds;
      /* POSIX doesn't explicitely define this behaviour, but on Linux,
	 the timeout is set to 0 if an error occurs, and POLLNVAL is one
	 of these errors.  So, for Linux-compatibility's sake... */
      us = 0;
    }

  int ret = select_for_poll (max_fd + 1, read_fds, write_fds, except_fds, us);
  /* timeout, signal, whatever?  Return.  If invalid fds exist, return with
     their number. */
  if (ret <= 0)
    return invalid_fds ?: ret;

  /* Set revents fields and count fds with non-zero revents fields for
     return value. */
  ret = 0;
  for (unsigned int i = 0; i < nfds; ++i)
    {
      if (fds[i].fd >= 0 && fds[i].revents != POLLNVAL)
	{
	  fhandler_socket_wsock *sock;

	  /* Check if the descriptor has been closed, or if shutdown for the
	     read side has been called on a socket.  Lock the descriptor table,
	     so that no other thread closes the descriptor meanwhile. */
	  cygheap_fdget cfd (fds[i].fd, true, false);
	  if (cfd < 0)
	    fds[i].revents = POLLNVAL;
	  else if ((sock = cfd->is_wsock_socket ())
		   && sock->saw_shutdown_read ())
	    fds[i].revents = POLLHUP;
	  else
	    {
	      if ((fds[i].events & POLLIN) && FD_ISSET(fds[i].fd, read_fds))
		/* This should be sufficient for sockets, too.  Using
		   MSG_PEEK, as before, can be considered dangerous at
		   best.  Quote from W. Richard Stevens: "The presence
		   of an error can be considered either normal data or
		   an error (POLLERR).  In either case, a subsequent read
		   will return -1 with errno set to the appropriate value."
		   So it looks like there's actually no good reason to
		   return POLLERR. */
		fds[i].revents |= POLLIN;
	      /* Handle failed connect.  A failed connect implicitly sets
	         POLLOUT, if requested, but it doesn't set POLLIN. */
	      if ((fds[i].events & POLLIN)
		  && (sock = cfd->is_wsock_socket ())
		  && sock->connect_state () == connect_failed)
		fds[i].revents |= (POLLIN | POLLERR);
	      else
		{
		  if ((fds[i].events & POLLOUT)
		      && FD_ISSET(fds[i].fd, write_fds))
		    fds[i].revents |= POLLOUT;
		  if (FD_ISSET(fds[i].fd, except_fds))
		    fds[i].revents |= cfd->poll_hup ()
				      ?: (fds[i].events & POLLPRI);
		}
	    }
	  if (fds[i].revents)
	    ++ret;
	}
    }
  /* Number of fds with event includes the invalid fds. */
  return ret + invalid_fds;
}

/* This has its own function, so that ppoll() can restore the signal mask after
   a fault. */
static int __attribute__ ((noinline))
poll_worker (struct pollfd *fds, nfds_t nfds, LONGLONG us)
{
  __try
    {
      LONGLONG start = get_clock (CLOCK_MONOTONIC)->usecs ();
      LONGLONG left = us;

      /* If another thread closes a descriptor meanwhile, select() fails, but
	 poll() shouldn't.  So look again, which sets POLLNVAL for that
	 descriptor, unless it's open again.  Don't do this forever, in case the
	 error has another cause. */
      for (int tries = 1; ; ++tries)
	{
	  int ret = do_poll (fds, nfds, left);
	  if (ret >= 0 || get_errno () != EBADF || tries >= 100)
	    return ret;
	  if (us > 0)
	    {
	      LONGLONG now = get_clock (CLOCK_MONOTONIC)->usecs ();
	      left = MAX (us - (now - start), 0);
	    }
	}
    }
  __except (EFAULT) {}
  __endtry
  return -1;
}

extern "C" int
poll (struct pollfd *fds, nfds_t nfds, int timeout)
{
  return poll_worker (fds, nfds,
		      timeout < 0 ? -1LL : timeout * (USPERSEC/MSPERSEC));
}

/* Copy the arguments, which may be invalid pointers. */
static int __attribute__ ((noinline))
get_ppoll_args (const struct timespec *timeout_ts, LONGLONG &us,
		const sigset_t *sigmask, sigset_t &mask)
{
  __try
    {
      if (sigmask)
	mask = *sigmask;
      if (timeout_to_us (timeout_ts, us))
	return 0;
      set_errno (EINVAL);
    }
  __except (EFAULT) {}
  __endtry
  return -1;
}

extern "C" int
ppoll (struct pollfd *fds, nfds_t nfds, const struct timespec *timeout_ts,
       const sigset_t *sigmask)
{
  sigset_t oldset = _my_tls.sigmask;
  sigset_t mask;
  LONGLONG us;

  if (get_ppoll_args (timeout_ts, us, sigmask, mask))
    return -1;
  if (sigmask)
    set_signal_mask (_my_tls.sigmask, mask);
  int ret = poll_worker (fds, nfds, us);
  if (sigmask)
    set_signal_mask (_my_tls.sigmask, oldset);
  return ret;
}
