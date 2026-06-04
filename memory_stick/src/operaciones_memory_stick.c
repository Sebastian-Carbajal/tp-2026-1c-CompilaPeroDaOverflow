#include "operaciones_memory_stick.h"

void *atender_cliente(void *args) {
    //A args tratalo como si fuera un puntero a un int, y dame el valor
    int socket = *((int *)args);

    //libera el hilo, que cree para atender
    free(args);

    //recibo handshake de la cpu
    t_tipo_modulo tipo = recibir_handshake(socket);
    enviar_handshake_ok(socket);

    //checkeo que se haya conectado una cpu y no otro modulo
    if(tipo != MODULO_CPU){
        log_error(logger_memory_stick, "## Modulo no esperado: %d", tipo);
        close(socket);
        return NULL;
    }


    //la cpu envia el id por socket, y se recibe acaS
    int id_cpu;
    recibir_datos(socket, &id_cpu, sizeof(int));
    log_info(logger_memory_stick, "## CPU %d Conectada", id_cpu);

    close(socket);
    return NULL;
}

void* atender_kernel_memory(void* arg) {
    int socket_kernel_memory = *(int*)arg;
    free(arg);

    while (1) {
        t_op_code operacion = recibir_operacion(socket_kernel_memory);
        if (operacion == -1) {
            log_error(logger_memory_stick, "##Desconexión del Kernel Memory");
            break;
        }
        switch (operacion) {
            
            case STICK_CREAR_ARCHIVO: {
                //TO DO
               
                
                break;
            }

            case STICK_LEER_BLOQUE: {
                // TO DO
                
                break;
            }

            case STICK_ESCRIBIR_BLOQUE: {
                // TO DO
                
               
                break;
            }

            default:
                log_warning(logger_memory_stick, "Operación desconocida recibida: %d", operacion);
                break;
        }
    

    }
    
    close(socket_kernel_memory);
    return NULL;
}