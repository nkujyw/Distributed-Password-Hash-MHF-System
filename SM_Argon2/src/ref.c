#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#include "argon2.h"
#include "core.h"

#include "zuc/ZUC.h"        
#include "sm3/sm3_local.h" 

#include "blake2/blake2-impl.h"
#include "blake2/blake2.h"
#include "sm4/sm4-round.h"


/*
 * Function fills a new memory block and optionally XORs the old block over the new one.
 * @next_block must be initialized.
 * @param prev_block Pointer to the previous block
 * @param ref_block Pointer to the reference block
 * @param next_block Pointer to the block to be constructed
 * @param with_xor Whether to XOR into the new block (1) or just overwrite (0)
 * @pre all block pointers must be valid
 */
static void fill_block(const block *prev_block, const block *ref_block,
                       block *next_block, int with_xor) {
    block blockR, block_tmp;
    unsigned i;

    copy_block(&blockR, ref_block);
    xor_block(&blockR, prev_block);
    copy_block(&block_tmp, &blockR);
    /* Now blockR = ref_block + prev_block and block_tmp = ref_block + prev_block */
    if (with_xor) {
        /* Saving the next block contents for XOR over: */
        xor_block(&block_tmp, next_block);
        /* Now blockR = ref_block + prev_block and
           block_tmp = ref_block + prev_block + next_block */
    }

    /* Apply Blake2 on columns of 64-bit words: (0,1,...,15) , then
       (16,17,..31)... finally (112,113,...127) */
    for (i = 0; i < 8; ++i) {
        BLAKE2_ROUND_NOMSG(
            blockR.v[16 * i], blockR.v[16 * i + 1], blockR.v[16 * i + 2],
            blockR.v[16 * i + 3], blockR.v[16 * i + 4], blockR.v[16 * i + 5],
            blockR.v[16 * i + 6], blockR.v[16 * i + 7], blockR.v[16 * i + 8],
            blockR.v[16 * i + 9], blockR.v[16 * i + 10], blockR.v[16 * i + 11],
            blockR.v[16 * i + 12], blockR.v[16 * i + 13], blockR.v[16 * i + 14],
            blockR.v[16 * i + 15]);
    }

    /* Apply Blake2 on rows of 64-bit words: (0,1,16,17,...112,113), then
       (2,3,18,19,...,114,115).. finally (14,15,30,31,...,126,127) */
    for (i = 0; i < 8; i++) {
        BLAKE2_ROUND_NOMSG(
            blockR.v[2 * i], blockR.v[2 * i + 1], blockR.v[2 * i + 16],
            blockR.v[2 * i + 17], blockR.v[2 * i + 32], blockR.v[2 * i + 33],
            blockR.v[2 * i + 48], blockR.v[2 * i + 49], blockR.v[2 * i + 64],
            blockR.v[2 * i + 65], blockR.v[2 * i + 80], blockR.v[2 * i + 81],
            blockR.v[2 * i + 96], blockR.v[2 * i + 97], blockR.v[2 * i + 112],
            blockR.v[2 * i + 113]);
    }

    copy_block(next_block, &block_tmp);
    xor_block(next_block, &blockR);
}


/*
 * @brief 使用ZUC为整个段生成所有伪随机地址
 */
static void generate_address_stream_for_segment(
    const argon2_instance_t *instance, const argon2_position_t position,
    uint64_t *address_stream_buffer) {

    uint64_t seed_data[7];
    seed_data[0] = (uint64_t)position.pass;
    seed_data[1] = (uint64_t)position.lane;
    seed_data[2] = (uint64_t)position.slice;
    seed_data[3] = (uint64_t)instance->memory_blocks;
    seed_data[4] = (uint64_t)instance->passes;
    seed_data[5] = (uint64_t)instance->type;
    seed_data[6] = 0;

    unsigned char digest[SM3_DIGEST_LENGTH];
    SM3_CTX sm3_ctx;
    ossl_sm3_init(&sm3_ctx);
    ossl_sm3_update(&sm3_ctx, (const unsigned char*)seed_data, sizeof(seed_data));
    ossl_sm3_final(digest, &sm3_ctx);

    unsigned char key[16];
    unsigned char iv[16];
    memcpy(key, digest, 16);
    memcpy(iv, digest + 16, 16);

    Initialization(key, iv);

    unsigned int stream_len_in_words = instance->segment_length * 2;
    GenerateKeyStream((unsigned int*)address_stream_buffer, stream_len_in_words);
}



// src/ref.c (新的 fill_segment 函数)
void fill_segment(const argon2_instance_t *instance,
                  argon2_position_t position) {
    block *ref_block = NULL, *curr_block = NULL;
    uint64_t pseudo_rand, ref_index, ref_lane;
    uint32_t prev_offset, curr_offset;
    uint32_t starting_index;
    uint32_t i;
    int data_independent_addressing;

    // 为ZUC流预先分配的缓冲区
    uint64_t *address_stream = NULL;

    if (instance == NULL) {
        return;
    }

    data_independent_addressing =1;

    if (data_independent_addressing) {
        // 为整个段分配地址流缓冲区
        address_stream = (uint64_t *)malloc(instance->segment_length * sizeof(uint64_t));
        if (address_stream == NULL) {
            // 内存分配失败
            return;
        }
        // 调用您写的新函数来填充缓冲区
        generate_address_stream_for_segment(instance, position, address_stream);
    }

    starting_index = 0;
    if ((0 == position.pass) && (0 == position.slice)) {
        starting_index = 2; /* we have already generated the first two blocks */
    }

    /* Offset of the current block */
    curr_offset = position.lane * instance->lane_length +
                  position.slice * instance->segment_length + starting_index;

    if (0 == curr_offset % instance->lane_length) {
        /* Last block in this lane */
        prev_offset = curr_offset + instance->lane_length - 1;
    } else {
        /* Previous block */
        prev_offset = curr_offset - 1;
    }

    for (i = starting_index; i < instance->segment_length;
         ++i, ++curr_offset, ++prev_offset) {
        /*1.1 Rotating prev_offset if needed */
        if (curr_offset % instance->lane_length == 1) {
            prev_offset = curr_offset - 1;
        }

        /* 1.2 Computing the index of the reference block */
        // Directly use the data-independent method
        pseudo_rand = address_stream[i];

        /* 1.2.2 Computing the lane of the reference block */
        ref_lane = ((pseudo_rand >> 32)) % instance->lanes;

        if ((position.pass == 0) && (position.slice == 0)) {
            /* Can not reference other lanes yet */
            ref_lane = position.lane;
        }

        /* 1.2.3 Computing the number of possible reference block within the
         * lane.
         */
        position.index = i;
        ref_index = index_alpha(instance, &position, pseudo_rand & 0xFFFFFFFF,
                                ref_lane == position.lane);

        /* 2 Creating a new block */
        ref_block =
            instance->memory + instance->lane_length * ref_lane + ref_index;
        curr_block = instance->memory + curr_offset;
        if (ARGON2_VERSION_10 == instance->version) {
            /* version 1.2.1 and earlier: overwrite, not XOR */
            fill_block(instance->memory + prev_offset, ref_block, curr_block, 0);
        } else {
            if(0 == position.pass) {
                fill_block(instance->memory + prev_offset, ref_block,
                           curr_block, 0);
            } else {
                fill_block(instance->memory + prev_offset, ref_block,
                           curr_block, 1);
            }
        }
    }

    // 释放为ZUC流分配的内存，防止内存泄漏
    if (address_stream != NULL) {
        free(address_stream);
    }
}