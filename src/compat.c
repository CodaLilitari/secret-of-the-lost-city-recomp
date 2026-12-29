#include "cpu.h"
#include "runtime_api.h"
void dos_int21(CPU *cpu);
void KERNEL_DOS3CALL(CPU *cpu) {
    cpu->sp += 4;
    dos_int21(cpu);
}
