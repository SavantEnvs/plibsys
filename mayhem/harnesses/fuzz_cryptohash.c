/* Fuzz the hash implementations (MD5, SHA-1, SHA-2, SHA-3, GOST 34.11-94):
 * block buffering, padding and finalisation. Byte 0 picks the hash type,
 * byte 1 seeds the chunk sizes the rest of the input is fed in. */
#include <plibsys.h>

#include <stdint.h>
#include <string.h>

#define HASH_TYPES 11

int LLVMFuzzerInitialize (int *argc, char ***argv)
{
	(void) argc; (void) argv;
	p_libsys_init ();
	return 0;
}

static void feed (PCryptoHash *hash, const uint8_t *data, size_t size, unsigned chunk_seed)
{
	size_t off = 0;
	unsigned step = 0;

	while (off < size) {
		size_t chunk = ((chunk_seed * (step + 1) * 37u) % 199u) + 1u;
		if (chunk > size - off)
			chunk = size - off;
		p_crypto_hash_update (hash, data + off, chunk);
		off += chunk;
		step++;
	}
}

int LLVMFuzzerTestOneInput (const uint8_t *data, size_t size)
{
	PCryptoHash *hash;
	puchar       digest[128];
	psize        dlen;
	pchar       *str;
	unsigned     seed;

	if (size < 2)
		return -1;

	hash = p_crypto_hash_new ((PCryptoHashType) (data[0] % HASH_TYPES));
	seed = data[1];
	data += 2; size -= 2;
	if (hash == NULL)
		return 0;

	feed (hash, data, size, seed);
	(void) p_crypto_hash_get_type (hash);
	(void) p_crypto_hash_get_length (hash);
	dlen = sizeof (digest);
	p_crypto_hash_get_digest (hash, digest, &dlen);
	str = p_crypto_hash_get_string (hash);
	p_free (str);

	/* Reset and hash again in one call: must not depend on the old state. */
	p_crypto_hash_reset (hash);
	p_crypto_hash_update (hash, data, size);
	str = p_crypto_hash_get_string (hash);
	p_free (str);

	p_crypto_hash_free (hash);
	return 0;
}
