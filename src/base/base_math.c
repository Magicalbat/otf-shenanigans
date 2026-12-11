
// Siphash adapted from 
// https://github.com/veorq/SipHash/blob/master/siphash.c

#define _SH_cROUNDS 2
#define _SH_dROUNDS 4

#define _SH_ROTL(x, b) (u64)(((x) << (b)) | ((x) >> (64 - (b))))

#define _SH_U32TO8_LE(p, v)                                               \
    (p)[0] = (u8)((v));                                                   \
    (p)[1] = (u8)((v) >> 8);                                              \
    (p)[2] = (u8)((v) >> 16);                                             \
    (p)[3] = (u8)((v) >> 24);

#define _SH_U64TO8_LE(p, v)                                               \
    U32TO8_LE((p), (u32)((v)));                                           \
    U32TO8_LE((p) + 4, (u32)((v) >> 32));

#define _SH_U8TO64_LE(p)                                             \
    (((u64)((p)[0])) | ((u64)((p)[1]) << 8) |                        \
     ((u64)((p)[2]) << 16) | ((u64)((p)[3]) << 24) |                 \
     ((u64)((p)[4]) << 32) | ((u64)((p)[5]) << 40) |                 \
     ((u64)((p)[6]) << 48) | ((u64)((p)[7]) << 56))

#define _SH_ROUND                                                              \
    do {                                                                       \
        v0 += v1;                                                              \
        v1 = _SH_ROTL(v1, 13);                                                 \
        v1 ^= v0;                                                              \
        v0 = _SH_ROTL(v0, 32);                                                 \
        v2 += v3;                                                              \
        v3 = _SH_ROTL(v3, 16);                                                 \
        v3 ^= v2;                                                              \
        v0 += v3;                                                              \
        v3 = _SH_ROTL(v3, 21);                                                 \
        v3 ^= v0;                                                              \
        v2 += v1;                                                              \
        v1 = _SH_ROTL(v1, 17);                                                 \
        v1 ^= v2;                                                              \
        v2 = _SH_ROTL(v2, 32);                                                 \
    } while (0)

u64 siphash(u8* data, u64 size) {
    u64 v0 = UINT64_C(0x736f6d6570736575);
    u64 v1 = UINT64_C(0x646f72616e646f6d);
    u64 v2 = UINT64_C(0x6c7967656e657261);
    u64 v3 = UINT64_C(0x7465646279746573);

    u64 k0 = UINT64_C(17147435145138653371);
    u64 k1 = UINT64_C(2368381449640675555);

    u64 m;
    i32 i;

    const u8 *end = data + size - (size % sizeof(u64));
    const int left = size & 7;
    u64 b = ((u64)size) << 56;

    v3 ^= k1;
    v2 ^= k0;
    v1 ^= k1;
    v0 ^= k0;

    for (; data != end; data += 8) {
        m = _SH_U8TO64_LE(data);
        v3 ^= m;

        for (i = 0; i < _SH_cROUNDS; ++i)
            _SH_ROUND;

        v0 ^= m;
    }

    switch (left) {
        case 7:
            b |= ((u64)data[6]) << 48;
            /* FALLTHRU */
        case 6:
            b |= ((u64)data[5]) << 40;
            /* FALLTHRU */
        case 5:
            b |= ((u64)data[4]) << 32;
            /* FALLTHRU */
        case 4:
            b |= ((u64)data[3]) << 24;
            /* FALLTHRU */
        case 3:
            b |= ((u64)data[2]) << 16;
            /* FALLTHRU */
        case 2:
            b |= ((u64)data[1]) << 8;
            /* FALLTHRU */
        case 1:
            b |= ((u64)data[0]);
            break;
        case 0:
            break;
    }

    v3 ^= b;

    for (i = 0; i < _SH_cROUNDS; ++i)
        _SH_ROUND;

    v0 ^= b;

    v2 ^= 0xff;

    for (i = 0; i < _SH_dROUNDS; ++i)
        _SH_ROUND;

    b = v0 ^ v1 ^ v2 ^ v3;

    return b;
}

