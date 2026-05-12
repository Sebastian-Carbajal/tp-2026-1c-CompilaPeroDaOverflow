#ifndef UTILS_PROTOCOLO_H_
#define UTILS_PROTOCOLO_H_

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
    
} t_op_code;

typedef struct {

    uint32_t tamaño;
    void* stream;

} t_buffer;

typedef struct {

    t_op_code codigo_de_operacion;
    t_buffer* buffer;

} t_paquete;

#endif
