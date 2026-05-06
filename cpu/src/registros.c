#include "registros.h"
#include <string.h>

void inicializar_registros(t_registros* registros) {
    registros->PC = 0;

    registros->AX = 0;
    registros->BX = 0;
    registros->CX = 0;
    registros->DX = 0;

    registros->EAX = 0;
    registros->EBX = 0;
    registros->ECX = 0;
    registros->EDX = 0;

    registros->SI = 0;
    registros->DI = 0;
}

t_registro_ref obtener_registro(t_registros* registros, char* nombre) {

    if (strcmp(nombre, "AX") == 0) return (t_registro_ref){ &(registros->AX), REG_8 };
    if (strcmp(nombre, "BX") == 0) return (t_registro_ref){ &(registros->BX), REG_8 };
    if (strcmp(nombre, "CX") == 0) return (t_registro_ref){ &(registros->CX), REG_8 };
    if (strcmp(nombre, "DX") == 0) return (t_registro_ref){ &(registros->DX), REG_8 };

    if (strcmp(nombre, "EAX") == 0) return (t_registro_ref){ &(registros->EAX), REG_32 };
    if (strcmp(nombre, "EBX") == 0) return (t_registro_ref){ &(registros->EBX), REG_32 };
    if (strcmp(nombre, "ECX") == 0) return (t_registro_ref){ &(registros->ECX), REG_32 };
    if (strcmp(nombre, "EDX") == 0) return (t_registro_ref){ &(registros->EDX), REG_32 };

    if (strcmp(nombre, "PC") == 0) return (t_registro_ref){ &(registros->PC), REG_32 };
    if (strcmp(nombre, "SI") == 0) return (t_registro_ref){ &(registros->SI), REG_32 };
    if (strcmp(nombre, "DI") == 0) return (t_registro_ref){ &(registros->DI), REG_32 };


    return (t_registro_ref){ NULL, -1 };
}