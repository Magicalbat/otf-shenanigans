
#define _DWORD_MAX (~(DWORD)0)

void plat_init(void) {
    LARGE_INTEGER perf_freq = { 0 };

    if (QueryPerformanceFrequency(&perf_freq)) {
        w32_perf_freq = (u64)perf_freq.QuadPart;
    } else {
        error_emit("Failed to query performance frequency");
    }
}

string8 plat_get_name(void) {
    return STR8_LIT("win32");
}

void plat_fatal_error(const char* msg, i32 code) {
    MessageBoxA(NULL, msg, "Error", MB_OK | MB_ICONERROR);
    ExitProcess((u32)code);
}

u64 plat_time_usec(void) {
    LARGE_INTEGER ticks = { 0 };

    if (!QueryPerformanceCounter(&ticks)) {
        error_emit("Failed to query performance counter");
        return 0;
    }

    return (u64)ticks.QuadPart * 1000000 / w32_perf_freq;
}

void plat_sleep_ms(u32 ms) {
    Sleep(ms);
}

u64 plat_file_size(string8 file_name) {
    mem_arena_temp scratch = arena_scratch_get(NULL, 0);

    string16 file_name16 = str16_from_str8(scratch.arena, file_name, true);
    WIN32_FILE_ATTRIBUTE_DATA attribs = { 0 };
    b32 ret = GetFileAttributesExW(file_name16.str, GetFileExInfoStandard, &attribs);

    arena_scratch_release(scratch);

    if (ret == false) {
        error_emitf("Failed to get size of file \"%.*s\"", (int)file_name.size, (char*)file_name.str);
        return 0;
    }

    return ((u64)attribs.nFileSizeHigh << 32) | (u64)attribs.nFileSizeLow;
}

string8 plat_file_read(mem_arena* arena, string8 file_name) {
    mem_arena_temp scratch = arena_scratch_get(NULL, 0);

    string16 file_name16 = str16_from_str8(scratch.arena, file_name, true);

    HANDLE file_handle = CreateFileW(
        (LPCWSTR)file_name16.str, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL
    );

    arena_scratch_release(scratch);

    if (file_handle == INVALID_HANDLE_VALUE) {
        error_emitf("Failed to open file \"%.*s\"", (int)file_name.size, (char*)file_name.str);
        return (string8){ 0 };
    }

    LARGE_INTEGER file_size = { 0 };
    if (!GetFileSizeEx(file_handle, &file_size)) {
        error_emitf("Failed to get size of file \"%.*s\"", (int)file_name.size, (char*)file_name.str);
        return (string8){ 0 };
    }

    mem_arena_temp maybe_temp = arena_temp_begin(arena);

    string8 out = { 
        .size = (u64)file_size.QuadPart,
        .str = PUSH_ARRAY(maybe_temp.arena, u8, (u64)file_size.QuadPart)
    };

    u64 total_read = 0;
    while (total_read < out.size) {
        u64 to_read = out.size - total_read;
        DWORD to_read_capped = (DWORD)MIN(to_read, (u64)_DWORD_MAX);

        DWORD cur_read = 0;
        if (!ReadFile(file_handle, out.str + total_read, to_read_capped, &cur_read, NULL)) {
            error_emitf("Failed to read from file \"%.*s\"", (int)file_name.size, (char*)file_name.str);

            arena_temp_end(maybe_temp);
            out = (string8){ 0 };

            break;
        }

        total_read += cur_read;
    }

    CloseHandle(file_handle);

    return out;
}

b32 plat_file_write(string8 file_name, const string8_list* list, b32 append) {
    mem_arena_temp scratch = arena_scratch_get(NULL, 0);

    string16 file_name16 = str16_from_str8(scratch.arena, file_name, true);
    HANDLE file_handle = CreateFileW(
        (LPCWSTR)file_name16.str,
        append ? FILE_APPEND_DATA : GENERIC_WRITE,
        FILE_SHARE_READ, NULL,
        append ? OPEN_ALWAYS : CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, NULL
    );

    arena_scratch_release(scratch);

    if (file_handle == INVALID_HANDLE_VALUE) {
        error_emitf("Failed to open file \"%.*s\"", (int)file_name.size, (char*)file_name.str);
        return false;
    }

    b32 out = true;

    // TODO: actually test concat vs individual WriteFile performance
    {
        mem_arena_temp scratch = arena_scratch_get(NULL, 0);

        string8 full_file = str8_concat_simple(scratch.arena, list);

        u64 total_written = 0;
        while (total_written < full_file.size) {
            u64 to_write = full_file.size - total_written;
            DWORD to_write_capped = (DWORD)MIN(to_write, (u64)_DWORD_MAX);

            DWORD written = 0;
            if (!WriteFile(file_handle, full_file.str + total_written, to_write_capped, &written, NULL)) {
                error_emitf("Failed to write to file \"%.*s\"", (int)file_name.size, (char*)file_name.str);
                out = false;

                break;
            }

            total_written += written;
        }

        arena_scratch_release(scratch);
    }

    CloseHandle(file_handle);

    return out;
}

b32 plat_file_delete(string8 file_name) {
    mem_arena_temp scratch = arena_scratch_get(NULL, 0);

    string16 file_name16 = str16_from_str8(scratch.arena, file_name, true);
    b32 ret = DeleteFileW((LPCWSTR)file_name16.str);

    arena_scratch_release(scratch);

    if (!ret) {
        error_emitf("Failed to delete file \"%.*s\"", (int)file_name.size, (char*)file_name.str);
    }

    return ret;
}

string8_list plat_list_dir(
    mem_arena* arena, string8 dir_path, b32 include_dirs
) {
    if (dir_path.size == 0) { return (string8_list) { 0 }; }

    mem_arena_temp scratch = arena_scratch_get(NULL, 0);
    string8 wildcard_path8 = { 
        // dir_path + wildcard
        .size = dir_path.size + 2
    };
    wildcard_path8.str = PUSH_ARRAY_NZ(scratch.arena, u8, wildcard_path8.size);

    // Constructing wildcard path in utf8
    memcpy(wildcard_path8.str, dir_path.str, dir_path.size);
    wildcard_path8.str[wildcard_path8.size-2] = '\\';
    wildcard_path8.str[wildcard_path8.size-1] = '*';

    string16 wildcard_path16 = str16_from_str8(
        scratch.arena, wildcard_path8, true
    );

    WIN32_FIND_DATAW find_data = { 0 };
    HANDLE find_handle = FindFirstFileW(wildcard_path16.str, &find_data);
    arena_scratch_release(scratch);

    if (find_handle == INVALID_HANDLE_VALUE) { 
        return (string8_list){ 0 };
    }

    string8_list files_list = { 0 };

    // cFileName is 260 u16s, the maximum length of the equivalent utf8 
    // encoding is 3 * 260 u8s
    u8 filename_utf8[3 * 260] = { 0 };

    b32 trailing_sep = (dir_path.str[dir_path.size-1] == '\\') ||
        (dir_path.str[dir_path.size-1] == '/');

    do {
        if (
            !include_dirs &&
            (find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        ) {
            continue;
        }

        string16 name16 = (string16){ .str = find_data.cFileName };
        while (name16.size < 260 && name16.str[name16.size] != 0) {
            name16.size++;
        }

        u64 pos16 = 0, pos8 = 0;
        while (pos16 < name16.size && pos8 < sizeof(filename_utf8)) {
            string_decode decode = utf16_decode(name16, pos16);
            pos16 += decode.len;

            pos8 += utf8_encode(decode.codepoint, filename_utf8 + pos8);
        }

        u64 path_size = dir_path.size + !trailing_sep + pos8;
        string8 path = {
            .size = path_size,
            .str = PUSH_ARRAY_NZ(arena, u8, path_size)
        };

        memcpy(path.str, dir_path.str, dir_path.size);
        if (!trailing_sep) {
            path.str[dir_path.size] = '\\';
            memcpy(path.str + dir_path.size + 1, filename_utf8, pos8);
        } else {
            memcpy(path.str + dir_path.size, filename_utf8, pos8);
        }

        str8_list_add(arena, &files_list, path);
    } while (FindNextFileW(find_handle, &find_data));

    return files_list;
}

void plat_get_entropy(void* data, u64 size) {
    BCryptGenRandom(NULL, data, (u32)(size & (~(u32)0)), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
}

// returns NULL on failure
void* plat_mem_reserve(u64 size) {
    return VirtualAlloc(NULL, size, MEM_RESERVE, PAGE_READWRITE);
}

b32 plat_mem_commit(void* mem, u64 size) {
    void* ret = VirtualAlloc(mem, size, MEM_COMMIT, PAGE_READWRITE);
    return ret != NULL;
}

b32 plat_mem_decommit(void* mem, u64 size) {
    return VirtualFree(mem, size, MEM_DECOMMIT);
}

b32 plat_mem_release(void* mem, u64 size) {
    return VirtualFree(mem, size, MEM_RELEASE);
}

u32 plat_page_size(void) {
    SYSTEM_INFO si = { 0 };
    GetSystemInfo(&si);
    return si.dwPageSize;
}

