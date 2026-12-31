/* Copyright (C) 2002 by  Red Hat, Incorporated. All rights reserved.
 *
 * Permission to use, copy, modify, and distribute this software
 * is freely granted, provided that this notice is preserved.
 */

#include <errno.h>
#include <sys/types.h>
#include <string.h>
#include <stdlib.h>
#include <argz.h>
#include <envz.h>

void
envz_strip (char **envz,
       size_t *envz_len)
{
  char *entry = *envz;
  char *end = *envz + *envz_len;
  size_t len = 0;

  while(entry < end)
    {
      len = strlen(entry) + 1;
      if(strchr(entry, '='))
        entry += len;
      else
        {
          end -= len;
          memmove(entry, entry + len, end - entry);
        }
    }
  *envz_len = end - *envz;
}
