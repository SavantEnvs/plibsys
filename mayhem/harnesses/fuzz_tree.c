/* Fuzz the binary search, red-black and AVL tree implementations with a
 * stream of insert/remove/lookup/foreach operations. Byte 0 picks the tree
 * type; every following pair of bytes is (operation, key). */
#include <plibsys.h>

#include <stdint.h>

int LLVMFuzzerInitialize (int *argc, char ***argv)
{
	(void) argc; (void) argv;
	p_libsys_init ();
	return 0;
}

static pint compare_keys (pconstpointer a, pconstpointer b, ppointer data)
{
	(void) data;
	pintptr ia = (pintptr) a, ib = (pintptr) b;
	return ia < ib ? -1 : (ia > ib ? 1 : 0);
}

static pboolean count_node (ppointer key, ppointer value, ppointer user_data)
{
	(void) key; (void) value;
	(*(pint *) user_data)++;
	return FALSE;
}

int LLVMFuzzerTestOneInput (const uint8_t *data, size_t size)
{
	PTree *tree;
	size_t i;

	if (size < 1)
		return -1;

	tree = p_tree_new_with_data ((PTreeType) (data[0] % 3), compare_keys, NULL);
	if (tree == NULL)
		return 0;

	for (i = 1; i + 1 < size; i += 2) {
		pintptr key = (pintptr) data[i + 1] + 1;
		pint    count = 0;

		switch (data[i] % 6) {
		case 0:
		case 1:
			p_tree_insert (tree, (ppointer) key, (ppointer) (key * 2));
			break;
		case 2:
			(void) p_tree_remove (tree, (pconstpointer) key);
			break;
		case 3:
			(void) p_tree_lookup (tree, (pconstpointer) key);
			break;
		case 4:
			p_tree_foreach (tree, count_node, &count);
			if (count != p_tree_get_nnodes (tree))
				__builtin_trap ();
			break;
		case 5:
			if (data[i + 1] == 0xff)
				p_tree_clear (tree);
			break;
		}
	}

	p_tree_free (tree);
	return 0;
}
