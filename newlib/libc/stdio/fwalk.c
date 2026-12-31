/*
 * Copyright (c) 1990 The Regents of the University of California.
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms are permitted
 * provided that the above copyright notice and this paragraph are
 * duplicated in all such forms and that any documentation,
 * and/or other materials related to such
 * distribution and use acknowledge that the software was developed
 * by the University of California, Berkeley.  The name of the
 * University may not be used to endorse or promote products derived
 * from this software without specific prior written permission.
 * THIS SOFTWARE IS PROVIDED ``AS IS'' AND WITHOUT ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, WITHOUT LIMITATION, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE.
 */
/* No user fns here.  Pesch 15apr92. */

#if defined(LIBC_SCCS) && !defined(lint)
static char sccsid[] = "%W% (Berkeley) %G%";
#endif /* LIBC_SCCS and not lint */

#include <_ansi.h>
#include <reent.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include "local.h"

/* True for a stream that writes with a function of the program, if there is
   something in its buffer.  */
#define HAS_OUTPUT(fp) \
  (((fp)->_flags & __SWR) && (fp)->_file == -1 \
   && !((fp)->_flags2 & __SMEM) && (fp)->_p > (fp)->_bf._base)

int
_fwalk_sglue (struct _reent *ptr, int (*func) (struct _reent *, FILE *),
    struct _glue *g)
{
  FILE *fp;
  int n, ret = 0;

  /*
   * It should be safe to walk the list without locking it;
   * new nodes are only added to the end and none are ever
   * removed.
   *
   * Avoid locking this list while walking it or else you will
   * introduce a potential deadlock in [at least] refill.c.
   */
  do {
    for (fp = g->_iobs, n = g->_niobs; --n >= 0; fp++)
      if (fp->_flags != 0 && fp->_flags != 1 && fp->_file != -1)
	ret |= (*func) (ptr, fp);
    g = g->_next;
  } while (g != NULL);

  return ret;
}

#ifdef _ftrylockfile
/* Lock a stream that has output, unless another thread is using it: that
   thread may wait in a function of the program.  Also not if the stream
   belongs to a thread that the child of a fork doesn't have, because the data
   of the function may be on the stack of that thread.  */
static int
lock_output (FILE *fp)
{
  /* While we have the sfp lock, nobody can finish closing the stream.  But
     don't wait for that lock, or exit could hang: fclose has it while it
     waits until it can write to a file.  */
  int sfp_locked = __sfp_lock_try_acquire () == 0;
  int locked = fp->_data != NULL && _ftrylockfile (fp) == 0;

  if (locked && !HAS_OUTPUT (fp))
    {
      _funlockfile (fp);
      locked = 0;
    }
  if (sfp_locked)
    __sfp_lock_release ();
  return locked;
}
#else
#define lock_output(fp) 1
#undef _funlockfile
#define _funlockfile(fp)
#endif

/*
 * Flush the streams that write with a function of the program, i.e. those of
 * fopencookie, funopen and fmemopen, then call func for all that have a
 * descriptor.  The former come first, because their functions may write to
 * the latter.  They may also write to each other, so go on until nothing is
 * left, but not forever.
 */
int
_fwalk_all (struct _reent *ptr, int (*func) (struct _reent *, FILE *))
{
  struct _glue *g;
  FILE *fp;
  int n, flushed, passes = 0, ret = 0;

  do
    {
      flushed = 0;
      for (g = &__sglue; g != NULL; g = g->_next)
	for (fp = g->_iobs, n = g->_niobs; --n >= 0; fp++)
	  if (HAS_OUTPUT (fp) && lock_output (fp))
	    {
	      ret |= _fflush_r (ptr, fp);
	      _funlockfile (fp);
	      flushed = 1;
	    }
    }
  while (flushed && ++passes < 100);

  return ret | _fwalk_sglue (ptr, func, &__sglue);
}
