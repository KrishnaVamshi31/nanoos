// The table of built-in user programs, and lookup by name.
//
// This stands in for a filesystem: spawn("hello") finds the bytes here instead
// of reading them off a disk.

#include "types.h"
#include "defs.h"

extern uint8 _img_init_start[],  _img_init_end[];
extern uint8 _img_hello_start[], _img_hello_end[];
extern uint8 _img_count_start[], _img_count_end[];
extern uint8 _img_crash_start[], _img_crash_end[];

struct userimg {
    const char *name;
    const uint8 *start;
    const uint8 *end;
};

static const struct userimg images[] = {
    { "init",  _img_init_start,  _img_init_end  },
    { "hello", _img_hello_start, _img_hello_end },
    { "count", _img_count_start, _img_count_end },
    { "crash", _img_crash_start, _img_crash_end },
};

#define NIMAGES (sizeof(images) / sizeof(images[0]))

int userimg_lookup(const char *name, const uint8 **image, uint64 *size)
{
    for (uint64 i = 0; i < NIMAGES; i++) {
        if (strncmp(name, images[i].name, 16) == 0) {
            *image = images[i].start;
            *size  = images[i].end - images[i].start;
            return 0;
        }
    }
    return -1;
}

void userimg_list(void)
{
    printf("[img]  %d built-in programs:", (int)NIMAGES);
    for (uint64 i = 0; i < NIMAGES; i++)
        printf(" %s (%d B)", images[i].name,
               (int)(images[i].end - images[i].start));
    printf("\n");
}
