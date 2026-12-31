/* Copyright (C) 2002 by  Red Hat, Incorporated. All rights reserved.
 *
 * Permission to use, copy, modify, and distribute this software
 * is freely granted, provided that this notice is preserved.
 */

#include <errno.h>
#include <sys/types.h>
#include <string.h>
#include <stdlib.h>
#include <envz.h>

char *
envz_get (const char *envz,
       size_t envz_len,
       const char *name)
{
  char *value = envz_entry(envz, envz_len, name);

  if(value)
    value = strchr(value, '=');

  /* Return NULL for a null entry. */
  return value ? value + 1 : NULL;
}
