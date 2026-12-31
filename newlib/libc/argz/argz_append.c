/* Copyright (C) 2002 by  Red Hat, Incorporated. All rights reserved.
 *
 * Permission to use, copy, modify, and distribute this software
 * is freely granted, provided that this notice is preserved.
 */

#include <argz.h>
#include <errno.h>
#include <sys/types.h>
#include <string.h>
#include <stdlib.h>

error_t
argz_append (char **argz,
       size_t *argz_len,
       const char *buf,
       size_t buf_len)
{
  char *new_argz;

  if (buf_len)
    {
      if(!(new_argz = (char *)realloc(*argz, *argz_len + buf_len)))
	return ENOMEM;

      memcpy(new_argz + *argz_len, buf, buf_len);
      *argz = new_argz;
      *argz_len += buf_len;
    }
  return 0;
}
