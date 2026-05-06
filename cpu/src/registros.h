#ifndef REGISTROS_H
#define REGISTROS_H

#include <stdint.h>

typedef struct {
    uint32_t PC;

    uint8_t AX;
    uint8_t BX;
    uint8_t CX;
    uint8_t DX;

    uint32_t EAX;
    uint32_t EBX;
    uint32_t ECX;
    uint32_t EDX;

    uint32_t SI;
    uint32_t DI;

} t_registros;

void inicializar_registros(t_registros* registros);

void* obtener_registro(t_registros* registros, char* nombre);

#endif