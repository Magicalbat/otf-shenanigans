
// Don't ask
#ifndef CLANGD
#include "base/base.h"
#include "platform/platform.h"
#include "truetype/truetype.h"

#include "base/base.c"
#include "platform/platform.c"
#include "truetype/truetype.c"
#endif

u32 read_be32(u8* p) {
    return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | (u32)p[3];
}

u16 read_be16(u8* p) {
    return (u16)(((u16)p[0] << 8) | (u16)p[1]);
}

u32 calc_checksum(string8 file, u32 offset, u32 len) {
    u32 sum = 0;

    for (u32 i = 0; i < len / 4; i++) {
        sum += read_be32(file.str + offset + i * 4);
    }

    u32 left_over = 0;
    for (u32 i = 0; i < len % 4; i++) {
        left_over += (u32)file.str[offset + (len / 4) * 4 + i] << (3 - i) * 8;
    }

    sum += left_over;

    return sum;
}

typedef union {
    u8 c[4];
    u32 num;
} ttf_tag;

static ttf_tag tag_dict[256] = { 0 };

static void insert_tag(u32 t) {
    u32 start_hash = (u32)(siphash((u8*)(&t), sizeof(t)) % 256);

    u32 pos = start_hash;
    while (tag_dict[pos].num != 0 && tag_dict[pos].num != t) {
        pos = (pos + 1) % 256;

        if (pos == start_hash) {
            fprintf(stderr, "Ran out of space in tag_dict\n");
            exit(1);
        }
    }

    tag_dict[pos].num = t;
}

static void print_tags(void) {
    for (u32 i = 0; i < 256; i++) {
        if (tag_dict[i].num != 0) {
            u8* s = tag_dict[i].c;
            printf("%u - %c%c%c%c\n", tag_dict[i].num, s[3], s[2], s[1], s[0]);
        }
    }
}

int main(void) {
    plat_init();

    mem_arena* perm_arena = arena_create(MiB(64), MiB(1), ARENA_FLAG_GROWABLE);

    string8_list font_paths = plat_list_dir(
        perm_arena, STR8_LIT("fonts"), false
    );

    u32 head = read_be32((u8*)"head");

    for (
        string8_node* node = font_paths.first;
        node != NULL; node = node->next
    ) {
        mem_arena_temp scratch = arena_scratch_get(NULL, 0);
        string8 font_file = plat_file_read(scratch.arena, node->str);

        u32 full_checksum = calc_checksum(font_file, 0, (u32)font_file.size);
        if (full_checksum != 0xB1B0AFBA) {
            printf("File checksum failed on font %.*s\n", STR8_FMT(node->str));
        }

        u32 num_tables = read_be16(font_file.str + 4);
        u8* records = font_file.str + 12;
        for (u32 i = 0; i < num_tables; i++) {
            u8* table_data = records + 16 * i;

            u32 tag = read_be32(table_data);
            insert_tag(tag);

            u32 prior_checksum = read_be32(table_data + 4);
            u32 offset = read_be32(table_data + 8);
            u32 len = read_be32(table_data + 12);

            u32 real_checksum = calc_checksum(font_file, offset, len);

            if (tag != head && prior_checksum != real_checksum) {
                printf(
                    "Table %.4s failed checksum on font %.*s\n",
                    table_data, STR8_FMT(node->str)
                );
            }
        }

        arena_scratch_release(scratch);
    }

    print_tags();

    arena_destroy(perm_arena);

    return 0;
}
