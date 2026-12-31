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

char *
envz_entry (const char *envz,
       size_t envz_len,
       const char *name)
{
  char *entry = NULL;
  /* As in glibc, name can also be a whole entry. */
  const size_t name_len = strcspn(name, "=");

  while((entry = argz_next((char *)envz, envz_len, entry)))
    {
      if(!strncmp(entry, name, name_len)
         && (entry[name_len] == '=' || entry[name_len] == '\0'))
        return entry;
    }
  return NULL;
}
