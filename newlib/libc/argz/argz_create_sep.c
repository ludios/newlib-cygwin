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
argz_create_sep (const char *string,
       int sep,
       char **argz,
       size_t *argz_len)
{
  char *iter;

  *argz = NULL;
  *argz_len = 0;

  if (!string || string[0] == '\0')
    return 0;

  if(!(*argz = (char *)malloc(strlen(string) + 1)))
    return ENOMEM;

  iter = *argz;
  for (; *string; string++)
    {
      if (*string != (char) sep)
        *iter++ = *string;
      /* As in glibc, leading and adjacent separators don't add empty
         strings. */
      else if (iter != *argz && iter[-1] != '\0')
        *iter++ = '\0';
    }
  *iter++ = '\0';

  *argz_len = iter - *argz;
  return 0;
}
