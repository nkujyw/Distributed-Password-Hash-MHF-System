#ifndef SM3_LOCAL_H
#define SM3_LOCAL_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

// SM3 输出长度（字节）
#ifndef SM3_DIGEST_LENGTH
#define SM3_DIGEST_LENGTH 32
#endif

// 每个消息块大小（字节）= 512 bit
#ifndef SM3_CBLOCK
#define SM3_CBLOCK 64
#endif

// SM3 上下文：包含 8 个 32 位寄存器（A..H）、已处理比特计数、缓冲区等
typedef struct {
    uint32_t A, B, C, D, E, F, G, H;  // 内部链变量（state）
    uint64_t Nl_Nh;                   // 已处理的比特数（低64位，这里简单用 64 位即可）
    unsigned char data[SM3_CBLOCK];   // 未对齐的输入缓存
    size_t num;                       // data 缓存中已使用的字节数
} SM3_CTX;

// --------- 置换 / 布尔函数（来自 SM3 标准）---------
#define ROTL32(x,n)   (((x) << (n)) | ((x) >> (32-(n))))
#define P0(x)         ((x) ^ ROTL32((x), 9) ^ ROTL32((x), 17))
#define P1(x)         ((x) ^ ROTL32((x), 15) ^ ROTL32((x), 23))

// FF、GG 在 j=0..15 与 j=16..63 取值不同
#define FF0(x,y,z)    ((x) ^ (y) ^ (z))
#define GG0(x,y,z)    ((x) ^ (y) ^ (z))
#define FF1(x,y,z)    (((x) & (y)) | ((x) & (z)) | ((y) & (z)))
#define GG1(x,y,z)    (((x) & (y)) | ((~(x)) & (z)))

// 常量 T_j（可以按轮动态取值：j=0..15 用 0x79CC4519；j=16..63 用 0x7A879D8A）
#define Tj_0_15       0x79CC4519u
#define Tj_16_63      0x7A879D8Au


int  ossl_sm3_init(SM3_CTX *c);
int  ossl_sm3_update(SM3_CTX *c, const void *data, size_t len);
int  ossl_sm3_final(unsigned char *md, SM3_CTX *c);

// 压缩函数：按块（512bit）处理
void ossl_sm3_block_data_order(SM3_CTX *c, const void *data, size_t num);

 //  SM3 单次哈希函数
void sm3(const void* in, size_t inlen, void* out);
// SM3 可变输出长度哈希函数
void sm3_long(void* out, size_t outlen, const void* in, size_t inlen);
#endif 
