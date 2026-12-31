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

error_t
envz_merge (char **envz,
       size_t *envz_len,
       const char *envz2,
       size_t envz2_len,
       int override)
{
  char *entry = NULL;
  int retval = 0;

  while(!retval && (entry = argz_next((char *)envz2, envz2_len, entry)))
    {
      char *old = envz_entry(*envz, *envz_len, entry);

      if(old && !override)
        continue;
      argz_delete(envz, envz_len, old);
      retval = argz_add(envz, envz_len, entry);
    }
  return retval;
}
