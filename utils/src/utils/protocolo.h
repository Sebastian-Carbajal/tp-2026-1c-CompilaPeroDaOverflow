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
    MODULO_IO,
    HANDSHAKE_INTERRUPT,
    HANDSHAKE_NOTIFICACIONES   // 2da conexión Scheduler->KM: sólo mensajes que inicia el KM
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
    STICK_LEER_BLOQUE,
    STICK_ESCRIBIR_BLOQUE,
    RESPUESTA_OK_STICK,
    RESPUESTA_ERROR_STICK,
    // --- CP3 ---
    PEDIR_CONTEXTO,
    RESPUESTA_CONTEXTO,
    ACTUALIZAR_CONTEXTO,
    CREAR_SEGMENTO,
    ELIMINAR_SEGMENTO,
    FINALIZAR_PROCESO,
    RESPUESTA_OK,
    RESPUESTA_SEG_FAULT,
    RESPUESTA_NECESITA_COMPACTACION,
    COMPACTACION_FINALIZADA,
    DESALOJO_CONFIRMADO,
    PETICION_ESPACIO_LIBRE,
    RESPUESTA_ESPACIO_LIBRE,
    // --- Entrega Final ---
    NOTIFICAR_NUEVA_MEMORIA,     // KM -> Scheduler: se conectó un Memory Stick
    NOTIFICAR_MEMORIA_CORRUPTA,  // KM -> Scheduler: se desconectó un Memory Stick (BSOD)
    SUSPENDER_PROCESO,           // Scheduler -> KM: mover segmentos a SWAP
    DESUSPENDER_PROCESO,         // Scheduler -> KM: restaurar segmentos desde SWAP
    RESPUESTA_OK_DESUSPENSION,   // KM -> Scheduler: pudo des-suspender
    RESPUESTA_ERROR_DESUSPENSION, // KM -> Scheduler: no hay espacio para des-suspender
    SWAP_LIBERAR_BLOQUE,          // KM -> SWAP: marcar un bloque como libre
    CONTINUAR_EJECUCION_CPU,
    OBTENER_INFO_STICK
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
    // --- IO ---
    int tipo_io;             // IO_SLEEP / IO_STDIN / IO_STDOUT
    uint32_t io_tiempo;      // SLEEP
    uint32_t io_dir_logica;  // STDIN / STDOUT
    uint32_t io_tamanio;     // STDIN / STDOUT
    // --- MEM_ALLOC / MEM_FREE ---
    int id_segmento;
    uint32_t tam_segmento;
    // --- MUTEX_* ---
    char* nombre_mutex;
} t_resultado;

#endif
