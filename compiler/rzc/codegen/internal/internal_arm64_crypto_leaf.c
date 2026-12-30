#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

bool internal_arm64_crypto_leaf(InternalProgram *program, const InternalFunction *entry, bool console) {
    static const char CIPHER_ROOT[] = "<rzc>/libraries/crypt/cipher/linux/";
    static const char HASH_ROOT[] = "<rzc>/libraries/crypt/hash/linux/";
    const Function *function = entry->function;
    if (!function->is_library) {
        return false;
    }
    if (strncmp(function->source_path, HASH_ROOT, sizeof HASH_ROOT - 1) == 0) {
        const char *path = function->source_path + sizeof HASH_ROOT - 1;
        if (strcmp(path, "sha256_cpu_features.rz") == 0) {
            internal_instruction(program, ENCODER_LABEL, entry->label, 0);
            internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
            internal_instruction(program, ENCODER_RET, 0, 0);
            return true;
        }
        if (strcmp(path, "sha256_blocks_hardware.rz") == 0) {
            internal_instruction(program, ENCODER_LABEL, entry->label, 0);
            internal_instruction(program, ENCODER_RET, 0, 0);
            return true;
        }
        return false;
    }
    if (strncmp(function->source_path, CIPHER_ROOT, sizeof CIPHER_ROOT - 1) != 0) {
        return false;
    }
    const char *path = function->source_path + sizeof CIPHER_ROOT - 1;
    EncoderOperation operation;
    if (strcmp(path, "aes_cpu_features.rz") == 0) {
        operation = (console && !program->darwin && !program->windows) ? ENCODER_ARM64_AES_CPU_FEATURES : ENCODER_ZERO_REG32;
    } else if (strcmp(path, "aes_encrypt_hardware.rz") == 0) {
        operation = ENCODER_ARM64_AES_ENCRYPT_HARDWARE;
    } else if (strcmp(path, "gcm_multiply_hardware.rz") == 0) {
        operation = ENCODER_ARM64_GCM_MULTIPLY_HARDWARE;
    } else if (strcmp(path, "gcm_ctr_hardware.rz") == 0 || strcmp(path, "gcm_ghash_hardware.rz") == 0 ||
               strcmp(path, "gcm_table_hardware.rz") == 0 || strcmp(path, "gcm_seal_hardware.rz") == 0 ||
               strcmp(path, "gcm_seal_vaes_hardware.rz") == 0) {
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, ENCODER_RET, 0, 0);
        return true;
    } else {
        return false;
    }
    internal_instruction(program, ENCODER_LABEL, entry->label, 0);
    internal_instruction(program, operation, ENCODER_RAX, 0);
    if (operation == ENCODER_ZERO_REG32) {
        internal_instruction(program, ENCODER_RET, 0, 0);
    }
    return true;
}
#endif
