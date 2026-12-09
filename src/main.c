#include "base/base.h"
#include "platform/platform.h"

#include "base/base.c"
#include "platform/platform.c"

int main(void) {
    log_frame_begin();

    mem_arena* perm_arena = arena_create(MiB(64), MiB(1), ARENA_FLAG_GROWABLE);

    u8* test0 = PUSH_ARRAY(perm_arena, u8, 64);
    test0[63] = 123;
    u8* test1 = PUSH_ARRAY(perm_arena, u8, 64);
    test1[63] = 123;

    info_emitf("Hello there %u", 123);
    error_emitf("Hello there %u", 321);

    {
        mem_arena_temp scratch = arena_scratch_get(NULL, 0);

        string8 logs = log_frame_end(
            scratch.arena, LOG_ALL, LOG_RES_CONCAT, true
        );

        printf("%.*s\n", STR8_FMT(logs));

        arena_scratch_release(scratch);
    }

    arena_destroy(perm_arena);

    return 0;
}
