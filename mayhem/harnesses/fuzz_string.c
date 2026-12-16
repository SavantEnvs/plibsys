/* Fuzz plibsys' string helpers: the locale-independent p_strtod, p_strchomp
 * and the p_strtok tokenizer. Byte 0 gives the delimiter-set length (taken
 * from the following bytes); the rest is the NUL-terminated string. */
#include <plibsys.h>

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int LLVMFuzzerInitialize (int *argc, char ***argv)
{
	(void) argc; (void) argv;
	p_libsys_init ();
	return 0;
}

int LLVMFuzzerTestOneInput (const uint8_t *data, size_t size)
{
	size_t  dlen;
	char   *delim, *str, *tok, *state = NULL;
	pchar  *res;

	if (size < 1)
		return -1;
	dlen = data[0] % 8;
	data++; size--;
	if (dlen > size)
		dlen = size;

	delim = (char *) malloc (dlen + 1);
	str   = (char *) malloc (size - dlen + 1);
	if (delim == NULL || str == NULL) {
		free (delim);
		free (str);
		return 0;
	}
	memcpy (delim, data, dlen);
	delim[dlen] = '\0';
	memcpy (str, data + dlen, size - dlen);
	str[size - dlen] = '\0';

	(void) p_strtod (str);

	res = p_strchomp (str);
	if (res != NULL) {
		(void) p_strtod (res);
		p_free (res);
	}

	res = p_strdup (str);
	p_free (res);

	if (delim[0] != '\0') {
		for (tok = p_strtok (str, delim, &state); tok != NULL;
		     tok = p_strtok (NULL, delim, &state))
			(void) p_strtod (tok);
	}

	free (delim);
	free (str);
	return 0;
}
