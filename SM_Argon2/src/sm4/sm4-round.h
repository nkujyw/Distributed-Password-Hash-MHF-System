#ifndef BLAKE_ROUND_MKA_H
#define BLAKE_ROUND_MKA_H

#include "blake2.h"
#include "blake2-impl.h"
#include "sm4_sbox.h"


static BLAKE2_INLINE uint64_t fBlaMka_sbox_hybrid(uint64_t x, uint64_t y,
                                                  const uint64_t sx, const uint64_t sy) {
    const uint64_t m = UINT64_C(0xFFFFFFFF);

    const uint64_t sxy = (sx & m) * (sy & m);

    return x + y + 2 * sxy;
}

/*
 * G 宏现在需要传递8个参数，包括4个当前值和4个对应的固定S盒值。
 */
#define G(a, b, c, d, sa, sb, sc, sd)                                           \
    do {                                                                       \
        a = fBlaMka_sbox_hybrid(a, b, sa, sb);                                  \
        d = rotr64(d ^ a, 32);                                                 \
        c = fBlaMka_sbox_hybrid(c, d, sc, sd);                                  \
        b = rotr64(b ^ c, 24);                                                 \
        a = fBlaMka_sbox_hybrid(a, b, sa, sb);                                  \
        d = rotr64(d ^ a, 16);                                                 \
        c = fBlaMka_sbox_hybrid(c, d, sc, sd);                                  \
        b = rotr64(b ^ c, 63);                                                 \
    } while ((void)0, 0)

#define BLAKE2_ROUND_NOMSG(v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11,   \
                           v12, v13, v14, v15)                                 \
    do {                                                                       \
        /* 阶段一：在开始时，计算并锁定4个输入的S盒值 */                 \
        const uint64_t sv0 = v0;    const uint64_t sv1 = v1;    \
        const uint64_t sv2 = v2;    const uint64_t sv3 = sm4_sbox_u64(v3);    \
        const uint64_t sv4 = v4;    const uint64_t sv5 = v5;    \
        const uint64_t sv6 = sm4_sbox_u64(v6);    const uint64_t sv7 = v7;    \
        const uint64_t sv8 = v8;    const uint64_t sv9 = sm4_sbox_u64(v9);    \
        const uint64_t sv10 = v10;  const uint64_t sv11 = v11;  \
        const uint64_t sv12 = sm4_sbox_u64(v12);  const uint64_t sv13 = v13;  \
        const uint64_t sv14 = v14;  const uint64_t sv15 = v15;  \
                                                                               \
        /* 阶段二：调用G宏进行混合。                                           */\
        /* G宏会修改v0,v1..等变量，但sv0,sv1..作为const不会改变。*/                \
        G(v0, v4, v8, v12,   sv0, sv4, sv8, sv12);                              \
        G(v1, v5, v9, v13,   sv1, sv5, sv9, sv13);                              \
        G(v2, v6, v10, v14,  sv2, sv6, sv10, sv14);                             \
        G(v3, v7, v11, v15,  sv3, sv7, sv11, sv15);                             \
                                                                               \
        G(v0, v5, v10, v15,  sv0, sv5, sv10, sv15);                             \
        G(v1, v6, v11, v12,  sv1, sv6, sv11, sv12);                             \
        G(v2, v7, v8, v13,   sv2, sv7, sv8, sv13);                              \
        G(v3, v4, v9, v14,   sv3, sv4, sv9, sv14);                              \
    } while ((void)0, 0)

#endif