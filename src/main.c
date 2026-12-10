
#ifndef CLANGD
#include "base/base.h"
#include "platform/platform.h"

#include "base/base.c"
#include "platform/platform.c"
#endif

int main(void) {
    log_frame_begin();

    mem_arena* perm_arena = arena_create(MiB(64), MiB(1), ARENA_FLAG_GROWABLE);

    string8_list font_paths = plat_list_dir(
        perm_arena, STR8_LIT("fonts"), false
    );

    for (
        string8_node* node = font_paths.first;
        node != NULL; node = node->next
    ) {
        printf("%.*s\n", STR8_FMT(node->str));
    }

    printf("%llu\n", font_paths.count);

    {
        mem_arena_temp scratch = arena_scratch_get(NULL, 0);

        string8 logs = log_frame_end(
            scratch.arena, LOG_ALL, LOG_RES_CONCAT, true
        );

        if (logs.size) {
            printf("%.*s\n", STR8_FMT(logs));
        }

        arena_scratch_release(scratch);
    }

    arena_destroy(perm_arena);

    return 0;
}
