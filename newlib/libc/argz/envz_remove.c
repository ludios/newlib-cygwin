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
envz_remove (char **envz,
       size_t *envz_len,
       const char *name)
{
  char *entry = envz_entry (*envz, *envz_len, name);

  if (entry)
    argz_delete(envz, envz_len, entry);
}
