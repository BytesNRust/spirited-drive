/* The Over Drivin' (PlayStation) importer's readers; the first byte picks one */
#include "fuzz/fuzz.h"
#include "formats/od1.h"
#include "formats/od1_bank.h"
#include "formats/od1_mesh.h"

#include <stdlib.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size == 0) return 0;
    const int pick = data[0] % 4;
    data++, size--;
    ExchangeError err;
    memset(&err, 0, sizeof err);
    if (pick == 0) {
        static Od1Member members[OD1_MEMBERS_MOST];
        const int n = od1_members(data, size, members, OD1_MEMBERS_MOST);
        for (int i = 0; i < n && i < OD1_MEMBERS_MOST; i++) {
            const uint8_t *member = NULL;
            size_t length = 0;
            if (od1_member(data, size, members[i].name, &member, &length)) fuzz_touch(member, length);
        }
    } else if (pick == 1) {
        size_t out_size = 0;
        uint8_t *out = od1_mesh_to_orip(data, size, &out_size, NULL);
        fuzz_touch(out, out != NULL ? out_size : 0);
        free(out);
    } else if (pick == 2) {
        uint8_t *out = NULL;
        size_t out_size = 0;
        if (od1_bank(data, size, &out, &out_size, &err)) fuzz_touch(out, out_size), free(out);
    } else {
        Od1Picture picture;
        char name[4] = { 0 };
        if (size >= 4) memcpy(name, data, 4), data += 4, size -= 4;
        if (od1_picture(data, size, name, &picture, &err))
            fuzz_touch(picture.pixels, (size_t)picture.w * (size_t)picture.h * 2), free(picture.pixels);
    }
    return 0;
}
