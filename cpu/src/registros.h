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

typedef enum {
    REG_8,
    REG_32
} t_tipo_registro;

typedef struct {
    void* ptr;
    t_tipo_registro tipo;
} t_registro_ref;   // Referencia al registro y da el tamaño

void inicializar_registros(t_registros* registros);

t_registro_ref obtener_registro(t_registros* registros, char* nombre);

#endif