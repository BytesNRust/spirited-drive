/* The catalogue's index.txt (core/catalogue/catalogue_index.h): it comes from the network */
#include "fuzz/fuzz.h"
#include "catalogue/catalogue_index.h"

#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    Catalogue c;
    char why[160];
    if (!catalogue_parse(data, size, "https://github.com/BytesNRust/spirited-drive-catalogue/releases/download/", &c, why, sizeof why)) return 0;
    for (size_t i = 0; i < c.entries; i++) {
        const CatalogueEntry *e = &c.entry[i];
        fuzz_touch((const uint8_t *)e->name, strlen(e->name));
        fuzz_touch((const uint8_t *)e->description, strlen(e->description));
        fuzz_touch((const uint8_t *)e->url, strlen(e->url));
    }
    for (size_t i = 0; i < c.withdrawals; i++) fuzz_touch((const uint8_t *)c.withdrawn[i].reason, strlen(c.withdrawn[i].reason));
    catalogue_free(&c);
    return 0;
}
