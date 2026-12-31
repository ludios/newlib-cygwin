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

/*
 * Flush the streams that write with a function of the program, i.e. those of
 * fopencookie, funopen and fmemopen, then call func for all that have a
 * descriptor.  The former come first, because their functions may write to
 * the latter.
 */
int
_fwalk_all (struct _reent *ptr, int (*func) (struct _reent *, FILE *))
{
  struct _glue *g;
  FILE *fp;
  int n, ret = 0;

  for (g = &__sglue; g != NULL; g = g->_next)
    for (fp = g->_iobs, n = g->_niobs; --n >= 0; fp++)
      if (HAS_OUTPUT (fp))
	{
#ifdef _ftrylockfile
	  /*
	   * Leave it alone if another thread is using it, because that may
	   * wait in a function of the program, or close the stream.  Nobody
	   * else can do that while we have the sfp lock.  Also if another
	   * thread opened it: the child of a fork doesn't have the stack of
	   * that thread, where the data of the function may be.
	   */
	  int locked;

	  _newlib_sfp_lock_start ();
	  locked = HAS_OUTPUT (fp) && fp->_data == _REENT
		   && _ftrylockfile (fp) == 0;
	  _newlib_sfp_lock_end ();
	  if (locked)
	    {
	      ret |= _fflush_r (ptr, fp);
	      _funlockfile (fp);
	    }
#else
	  ret |= _fflush_r (ptr, fp);
#endif
	}

  return ret | _fwalk_sglue (ptr, func, &__sglue);
}
