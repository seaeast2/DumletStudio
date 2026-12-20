/* Compile only. Test the exact VM operand macros with an unknown byte offset.
 * QEMU user mode permits unaligned words that rotate on the handheld. */
#include "dvm.c"

#define OPERAND_AT_OFFSET \
    int zero = 0; \
    dvm_operand opr[] = {{ &offset, &zero, 0, 0, 0 }}

int load_integer(dvm_ctx *vm, int offset) {
    OPERAND_AT_OFFSET;
    return OPRMEM(0);
}
void store_integer(dvm_ctx *vm, int offset, int value) {
    OPERAND_AT_OFFSET;
    OPRMEM(0) = value;
}
float load_float(dvm_ctx *vm, int offset) {
    OPERAND_AT_OFFSET;
    return OPRSSEMEM(0);
}
void store_float(dvm_ctx *vm, int offset, float value) {
    OPERAND_AT_OFFSET;
    OPRSSEMEM(0) = value;
}
