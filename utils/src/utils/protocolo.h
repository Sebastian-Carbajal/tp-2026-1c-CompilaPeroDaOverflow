#ifndef UTILS_PROTOCOLO_H_
#define UTILS_PROTOCOLO_H_

#include <stdint.h>
#include <stdlib.h>


typedef enum {
    MODULO_KERNEL_SCHEDULER,
    MODULO_KERNEL_MEMORY,
    MODULO_CPU,
    MODULO_MEMORY_STICK,
    MODULO_SWAP,
    MODULO_IO
} t_tipo_modulo;

typedef enum {
    HANDSHAKE,
    HANDSHAKE_OK,
    PETICION_INSTRUCCION,
    RESPUESTA_INSTRUCCION,
    IO_STDIN,
    PETICION_LECTURA_A_MEMORIA,    // PARA STDOUT
    PETICION_ESCRITURA_A_MEMORIA, // PARA STDIN
    RESPUESTA_OK_MEMORIA,         // PARA STDIN (y STDOUT)
    RESPUESTA_TEXTO_MEMORIA,      
    IO_STDOUT,
    IO_SLEEP,
    IO_FIN_OPERACION,
    CREAR_PROCESO,
    HANDSHAKE_SWAP,
    SWAP_RESERVAR_BLOQUE,
    SWAP_ESCRIBIR_BLOQUE,
    SWAP_LEER_BLOQUE,
    RESPUESTA_OK_SWAP,
    STICK_CREAR_ARCHIVO,
    STICK_LEER_BLOQUE,
    STICK_ESCRIBIR_BLOQUE,
    STICK_BORRAR_ARCHIVO,
    RESPUESTA_OK_STICK,
    RESPUESTA_ERROR_STICK,
} t_op_code;

typedef struct {

    uint32_t tamaño;
    void* stream;

} t_buffer;

typedef struct {

    t_op_code codigo_de_operacion;
    t_buffer* buffer;

} t_paquete;

typedef enum {
    INIT_PROC,
    FIN_QUANTUM,
    IO_SOLICITADA,
    EXIT,
    SEG_FAULT,
    MUTEX_CREATE,
    MUTEX_LOCK,
    MUTEX_UNLOCK,
    MEM_ALLOC,
    MEM_FREE,
} t_motivo_resultado_cpu;



typedef struct {
    int pid;
    int id_cpu;
    t_motivo_resultado_cpu motivo;
    char* path;      // para INIT_PROC
    int prioridad;   // para INIT_PROC
} t_resultado;

#endif
