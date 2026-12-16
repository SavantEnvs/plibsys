/* Fuzz socket address parsing: text addresses (p_socket_address_new, numeric
 * IPv4/IPv6 only — getaddrinfo is called with AI_NUMERICHOST, so no DNS) and
 * native sockaddr decoding (p_socket_address_new_from_native), followed by a
 * to_native/from_native round trip and every getter. Byte 0 picks the mode. */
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

static void exercise (PSocketAddress *addr)
{
	unsigned char   native[256];
	psize           nsize;
	pchar          *str;
	PSocketAddress *again;

	(void) p_socket_address_get_family (addr);
	(void) p_socket_address_get_port (addr);
	(void) p_socket_address_get_flow_info (addr);
	(void) p_socket_address_get_scope_id (addr);
	(void) p_socket_address_is_any (addr);
	(void) p_socket_address_is_loopback (addr);

	str = p_socket_address_get_address (addr);
	if (str != NULL) {
		/* Parsing the printed form back must work. */
		again = p_socket_address_new (str, p_socket_address_get_port (addr));
		if (again != NULL)
			p_socket_address_free (again);
		p_free (str);
	}

	nsize = p_socket_address_get_native_size (addr);
	if (nsize > 0 && nsize <= sizeof (native) &&
	    p_socket_address_to_native (addr, native, nsize)) {
		again = p_socket_address_new_from_native (native, nsize);
		if (again != NULL)
			p_socket_address_free (again);
	}
}

int LLVMFuzzerTestOneInput (const uint8_t *data, size_t size)
{
	PSocketAddress *addr = NULL;

	if (size < 1)
		return -1;

	if (data[0] & 1) {
		/* Native sockaddr: the API takes a struct sockaddr buffer and its
		 * length, so hand it a suitably aligned (malloc'd) copy. */
		void *native = malloc (size);
		if (native == NULL)
			return 0;
		memcpy (native, data + 1, size - 1);
		addr = p_socket_address_new_from_native (native, size - 1);
		free (native);
	} else {
		/* Text address: the API takes a NUL-terminated string and a port. */
		puint16 port = 0;
		char   *str;

		data++; size--;
		if (size >= 2) {
			port = (puint16) ((data[0] << 8) | data[1]);
			data += 2; size -= 2;
		}
		str = (char *) malloc (size + 1);
		if (str == NULL)
			return 0;
		memcpy (str, data, size);
		str[size] = '\0';
		addr = p_socket_address_new (str, port);
		free (str);
	}

	if (addr != NULL) {
		exercise (addr);
		p_socket_address_free (addr);
	}
	return 0;
}
