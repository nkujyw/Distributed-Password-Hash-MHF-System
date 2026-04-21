#include "sm3_local.h"
#include <stdlib.h>
#include <../blake2/blake2-impl.h>
// SM3 初始向量（IV）
#define SM3_A0 0x7380166Fu
#define SM3_B0 0x4914B2B9u
#define SM3_C0 0x172442D7u
#define SM3_D0 0xDA8A0600u
#define SM3_E0 0xA96F30BCu
#define SM3_F0 0x163138AAu
#define SM3_G0 0xE38DEE4Du
#define SM3_H0 0xB0FB0E4Eu

// 将 4 字节大端读为 32 位整数
static inline uint32_t load_be32(const unsigned char *p) {
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] <<  8) |
           ((uint32_t)p[3]      );
}

// 将 32 位整数按大端写出到缓冲
static inline void store_be32(unsigned char *p, uint32_t v) {
    p[0] = (unsigned char)(v >> 24);
    p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);
    p[3] = (unsigned char)(v);
}

// 一次处理若干个 512-bit 分组
void ossl_sm3_block_data_order(SM3_CTX *c, const void *pin, size_t num)
{
    const unsigned char *data = (const unsigned char *)pin;

    while (num--) {
        // -------- 1) 消息扩展：W[0..67], W’[0..63] --------
        uint32_t W[68];
        uint32_t Wp[64];

        // 取 16 个字（大端）
        for (int i = 0; i < 16; ++i) {
            W[i] = load_be32(data + 4*i);
        }
        // 扩展到 W[16..67]
        for (int j = 16; j < 68; ++j) {
            uint32_t x = W[j-16] ^ W[j-9] ^ ROTL32(W[j-3], 15);
            W[j] = P1(x) ^ ROTL32(W[j-13], 7) ^ W[j-6];
        }
        // 计算 W’[j] = W[j] ^ W[j+4]
        for (int j = 0; j < 64; ++j) {
            Wp[j] = W[j] ^ W[j+4];
        }

        // -------- 2) 压缩迭代（64 轮）--------
        uint32_t A = c->A, B = c->B, C = c->C, D = c->D;
        uint32_t E = c->E, F = c->F, G = c->G, H = c->H;

        for (int j = 0; j < 64; ++j) {
            // 不同轮对应不同常量 Tj，并参与 SS1 的形成
            uint32_t Tj = (j < 16) ? Tj_0_15 : Tj_16_63;
            uint32_t A12 = ROTL32(A, 12);
            uint32_t SS1 = ROTL32((A12 + E + ROTL32(Tj, j % 32)), 7);
            uint32_t SS2 = SS1 ^ A12;

            // FF / GG 根据轮数使用不同公式
            uint32_t TT1 = ((j < 16) ? FF0(A, B, C) : FF1(A, B, C)) + D + SS2 + Wp[j];
            uint32_t TT2 = ((j < 16) ? GG0(E, F, G) : GG1(E, F, G)) + H + SS1 + W[j];

            D = C;
            C = ROTL32(B, 9);
            B = A;
            A = TT1;

            H = G;
            G = ROTL32(F, 19);
            F = E;
            E = P0(TT2);
        }

        // -------- 3) 与当前 state 异或，得到新 state --------
        c->A ^= A; c->B ^= B; c->C ^= C; c->D ^= D;
        c->E ^= E; c->F ^= F; c->G ^= G; c->H ^= H;

        data += SM3_CBLOCK; // 下一个 512-bit 块
    }
}

// 初始化：设置初始向量、清空计数与缓存
int ossl_sm3_init(SM3_CTX *c)
{
    if (!c) return 0;
    c->A = SM3_A0; c->B = SM3_B0; c->C = SM3_C0; c->D = SM3_D0;
    c->E = SM3_E0; c->F = SM3_F0; c->G = SM3_G0; c->H = SM3_H0;
    c->Nl_Nh = 0;
    c->num = 0;
    memset(c->data, 0, sizeof(c->data));
    return 1;
}

// 处理任意长度输入：分块馈入；满 64 字节就调用压缩
int ossl_sm3_update(SM3_CTX *c, const void *data, size_t len)
{
    if (!c || (!data && len)) return 0;
    const unsigned char *p = (const unsigned char *)data;

    // 累计比特数（使用 64 位计数足够绝大多数场景）
    c->Nl_Nh += (uint64_t)len * 8u;

    // 如果缓存里已有残留，先凑满 64 字节
    if (c->num) {
        size_t need = SM3_CBLOCK - c->num;
        if (len < need) {
            memcpy(c->data + c->num, p, len);
            c->num += len;
            return 1;
        }
        memcpy(c->data + c->num, p, need);
        ossl_sm3_block_data_order(c, c->data, 1);
        c->num = 0;
        p += need;
        len -= need;
    }

    // 直接按 64 字节整数倍批量处理
    if (len >= SM3_CBLOCK) {
        size_t blocks = len / SM3_CBLOCK;
        ossl_sm3_block_data_order(c, p, blocks);
        p   += blocks * SM3_CBLOCK;
        len -= blocks * SM3_CBLOCK;
    }

    // 剩余零头先放缓存，等待 final 时做填充
    if (len) {
        memcpy(c->data, p, len);
        c->num = len;
    }
    return 1;
}

// 收尾：做填充（0x80 + 零 + 64-bit 长度），输出 32 字节摘要
int ossl_sm3_final(unsigned char *md, SM3_CTX *c)
{
    if (!c || !md) return 0;

    // 1) 在缓冲末尾添加 0x80
    c->data[c->num++] = 0x80;

    // 2) 预留 8 字节存放消息长度（单位：比特，按大端）
    if (c->num > SM3_CBLOCK - 8) {
        // 当前块剩余空间不足以容纳 64-bit 长度，则先零填充并压缩一次
        memset(c->data + c->num, 0, SM3_CBLOCK - c->num);
        ossl_sm3_block_data_order(c, c->data, 1);
        c->num = 0;
    }
    // 填充 0 直到还剩最后 8 字节
    memset(c->data + c->num, 0, (SM3_CBLOCK - 8) - c->num);

    // 3) 写入总比特数（大端 64 位）
    uint64_t bits = c->Nl_Nh;
    unsigned char *p = c->data + SM3_CBLOCK - 8;
    // 写大端 64 位
    for (int i = 7; i >= 0; --i) {
        p[i] = (unsigned char)(bits & 0xFFu);
        bits >>= 8;
    }

    // 4) 压缩最后一个分组
    ossl_sm3_block_data_order(c, c->data, 1);

    // 5) 输出摘要（按大端 A..H）
    store_be32(md +  0, c->A);
    store_be32(md +  4, c->B);
    store_be32(md +  8, c->C);
    store_be32(md + 12, c->D);
    store_be32(md + 16, c->E);
    store_be32(md + 20, c->F);
    store_be32(md + 24, c->G);
    store_be32(md + 28, c->H);

    // 6) 擦除敏感状态（选做）
    // 为简单起见不再显式清零上下文各字段
    return 1;
}


 //  SM3 单次哈希函数
void sm3(const void* in, size_t inlen, void* out) {
    SM3_CTX sm3_ctx;
    ossl_sm3_init(&sm3_ctx);
    ossl_sm3_update(&sm3_ctx, in, inlen);
    ossl_sm3_final(out, &sm3_ctx);
}

// 基于 SM3 的可变长度哈希函数 (类似 Argon2 论文中的 H')
// 用于生成比 SM3 原生输出（32字节）更长的哈希值
void sm3_long(void* out, size_t outlen, const void* in, size_t inlen) {
    uint8_t V[SM3_DIGEST_LENGTH];
    uint8_t* out_ptr = (uint8_t*)out;
    uint32_t outlen_u32 = (uint32_t)outlen;
    uint8_t* tmp_in = (uint8_t*)malloc(4 + inlen);
    if (tmp_in == NULL) {
        return;
    }
    store32(tmp_in, outlen_u32);
    memcpy(tmp_in + 4, in, inlen);

    if (outlen <= SM3_DIGEST_LENGTH) {
        sm3(tmp_in, 4 + inlen, V);
        memcpy(out, V, outlen);
    } else {
        uint32_t r, i;
        r = (uint32_t)(outlen + SM3_DIGEST_LENGTH - 1) / SM3_DIGEST_LENGTH;

        // 第一个块 V_1 = H(outlen || in) - 仍然使用完整流程
        sm3(tmp_in, 4 + inlen, V);
        memcpy(out_ptr, V, SM3_DIGEST_LENGTH);
        out_ptr += SM3_DIGEST_LENGTH;

        // 后续块 V_i = H(V_{i-1}) - 使用优化流程
        for (i = 1; i < r; ++i) {
            // 直接对32字节的V进行哈希
            SM3_CTX sm3_ctx;
            ossl_sm3_init(&sm3_ctx);
            // 因为输入只有32字节，所以只会调用一次核心压缩函数
            ossl_sm3_update(&sm3_ctx, V, SM3_DIGEST_LENGTH);
            ossl_sm3_final(V, &sm3_ctx);

            size_t bytes_to_copy = (i == r - 1 && outlen % SM3_DIGEST_LENGTH != 0)
                ? (outlen % SM3_DIGEST_LENGTH)
                : SM3_DIGEST_LENGTH;
            if (bytes_to_copy == 0 && i < r - 1) { // 避免长度恰好是32倍时，最后一次多余的拷贝
                bytes_to_copy = SM3_DIGEST_LENGTH;
            } else if (bytes_to_copy == 0) {
                break;
            }

            memcpy(out_ptr, V, bytes_to_copy);
            out_ptr += bytes_to_copy;
        }
    }
    free(tmp_in);
}
