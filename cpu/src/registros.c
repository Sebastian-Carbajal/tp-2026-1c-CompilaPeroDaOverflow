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

void* obtener_registro(t_registros* registros, char* nombre) {

    if (strcmp(nombre, "AX") == 0) return &(registros->AX);
    if (strcmp(nombre, "BX") == 0) return &(registros->BX);
    if (strcmp(nombre, "CX") == 0) return &(registros->CX);
    if (strcmp(nombre, "DX") == 0) return &(registros->DX);

    if (strcmp(nombre, "EAX") == 0) return &(registros->EAX);
    if (strcmp(nombre, "EBX") == 0) return &(registros->EBX);
    if (strcmp(nombre, "ECX") == 0) return &(registros->ECX);
    if (strcmp(nombre, "EDX") == 0) return &(registros->EDX);

    if (strcmp(nombre, "PC") == 0) return &(registros->PC);
    if (strcmp(nombre, "SI") == 0) return &(registros->SI);
    if (strcmp(nombre, "DI") == 0) return &(registros->DI);

    return NULL;
}