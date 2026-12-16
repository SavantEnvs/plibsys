/* Fuzz the INI file parser (p_ini_file_new + p_ini_file_parse) and every
 * value getter, through plibsys' public API only. The parser reads a path,
 * so the input is written to a private temp file first. */
#include <plibsys.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void free_item (ppointer data, ppointer user_data)
{
	(void) user_data;
	p_free (data);
}

static void free_string_list (PList *list)
{
	p_list_foreach (list, free_item, NULL);
	p_list_free (list);
}

int LLVMFuzzerInitialize (int *argc, char ***argv)
{
	(void) argc; (void) argv;
	p_libsys_init ();
	return 0;
}

int LLVMFuzzerTestOneInput (const uint8_t *data, size_t size)
{
	const char *tmpdir = getenv ("TMPDIR");
	char        path[4096];
	int         fd;
	PIniFile   *ini;
	PError     *error = NULL;

	if (tmpdir == NULL || *tmpdir == '\0')
		tmpdir = "/tmp";
	snprintf (path, sizeof (path), "%s/plibsys_ini_XXXXXX", tmpdir);
	if ((fd = mkstemp (path)) < 0)
		return 0;
	if (size > 0 && write (fd, data, size) != (ssize_t) size) {
		close (fd);
		unlink (path);
		return 0;
	}
	close (fd);

	ini = p_ini_file_new (path);
	if (ini != NULL) {
		if (p_ini_file_parse (ini, &error)) {
			PList *sections = p_ini_file_sections (ini);
			PList *s;

			for (s = sections; s != NULL; s = s->next) {
				const pchar *section = (const pchar *) s->data;
				PList       *keys    = p_ini_file_keys (ini, section);
				PList       *k;

				for (k = keys; k != NULL; k = k->next) {
					const pchar *key = (const pchar *) k->data;
					pchar       *str;
					PList       *lst;

					(void) p_ini_file_is_key_exists (ini, section, key);
					str = p_ini_file_parameter_string (ini, section, key, "def");
					p_free (str);
					(void) p_ini_file_parameter_int (ini, section, key, -1);
					(void) p_ini_file_parameter_double (ini, section, key, -1.0);
					(void) p_ini_file_parameter_boolean (ini, section, key, FALSE);
					lst = p_ini_file_parameter_list (ini, section, key);
					if (lst != NULL)
						free_string_list (lst);
				}
				if (keys != NULL)
					free_string_list (keys);
			}
			if (sections != NULL)
				free_string_list (sections);
		}
		if (error != NULL)
			p_error_free (error);
		p_ini_file_free (ini);
	}

	unlink (path);
	return 0;
}
