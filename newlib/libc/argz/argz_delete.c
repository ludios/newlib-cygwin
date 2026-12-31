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
argz_delete (char **argz,
       size_t *argz_len,
       char *entry)
{
  size_t len = 0;

  if (entry)
    {
      len = strlen(entry) + 1;
      *argz_len -= len;
      memmove(entry, entry + len, *argz + *argz_len - entry);

      if (*argz_len == 0)
        {
          free(*argz);
          *argz = NULL;
        }
    }
  return 0;
}
