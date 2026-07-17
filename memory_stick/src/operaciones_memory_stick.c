#include "operaciones_memory_stick.h"
#include <pthread.h>
#include <unistd.h>
#include <utils/serializacion.h>

pthread_mutex_t mutex_memoria_fisica = PTHREAD_MUTEX_INITIALIZER;

void procesar_peticiones(int socket_cliente, t_tipo_modulo modulo){
    while (1) {
        
        int size;
        int offset = 0;
        t_op_code operacion = recibir_operacion(socket_cliente);
        if (operacion == -1) {
            log_error(logger_memory_stick, "##Desconexión del modulo %d", modulo);
            break;
        }

        void *buffer = recibir_buffer(&size, socket_cliente);

        if (memory_delay > 0) {
            usleep(memory_delay * 1000);
        }

        switch (operacion) {

            //CHEQUEAR QUE EL K MEMORY LO SERIALIZE ASI
            //FIJARME QUE EL K MEMORY CHEQEUEE LO DE FIN DE STICK Y COMIENZO DEL SEIGUIENTE
            //FIJARME SI EL K MEMORY CHEQUEA EL ESPACIO LIBRE DEL STICK O LO HAGO YO
            case STICK_ESCRIBIR_BLOQUE: {
                uint32_t direccion_fisica;
                uint32_t tamanio;

                memcpy(&direccion_fisica, (char *)buffer + offset, sizeof(uint32_t));
                offset += sizeof(uint32_t);

                memcpy(&tamanio, (char *)buffer + offset, sizeof(uint32_t));
                offset += sizeof(uint32_t);

                if (direccion_fisica + tamanio > tamanio_stick){
                    log_error(logger_memory_stick, "NO hay memoria suficiente para escribirlo");
                    enviar_respuesta_ok_paquete(socket_cliente, RESPUESTA_ERROR_STICK);
                    break;
                }
            
                pthread_mutex_lock(&mutex_memoria_fisica);
                memcpy((char *)memoria + direccion_fisica, (char *)buffer + offset, tamanio);
                pthread_mutex_unlock(&mutex_memoria_fisica);

                log_info(logger_memory_stick, "## Escritura de %d bytes", tamanio);
                enviar_respuesta_ok_paquete(socket_cliente, RESPUESTA_OK_STICK);
                break;
            }

            case STICK_LEER_BLOQUE: {
                uint32_t direccion_fisica;
                uint32_t tamanio_lectura;
                
                memcpy(&direccion_fisica, (char *)buffer + offset, sizeof(uint32_t));
                offset += sizeof(uint32_t);

                memcpy(&tamanio_lectura, (char *)buffer + offset, sizeof(uint32_t));
                offset += sizeof(uint32_t);

                if (direccion_fisica + tamanio_lectura > tamanio_stick){
                    log_error(logger_memory_stick, "No se puede leer mas memoria de la que hay");
                    enviar_respuesta_ok_paquete(socket_cliente, RESPUESTA_ERROR_STICK);
                    break;
                }

                void* datos = malloc(tamanio_lectura);
                pthread_mutex_lock(&mutex_memoria_fisica);
                memcpy(datos, (char *)memoria + direccion_fisica, tamanio_lectura);
                pthread_mutex_unlock(&mutex_memoria_fisica);

                t_paquete* paquete = crear_paquete(RESPUESTA_OK_STICK);
                agregar_a_paquete(paquete, datos, tamanio_lectura);
                enviar_paquete(paquete, socket_cliente);
                eliminar_paquete(paquete);

                log_info(logger_memory_stick, "## Lectura de %d bytes", tamanio_lectura);
                free(datos);
               
                break;
            }

            default:
                log_warning(logger_memory_stick, "Operación desconocida recibida: %d", operacion);
                break;
        }
    
        free(buffer);
    }

}
void *atender_cliente(void *args) {
    int socket = *((int *)args);

    free(args);
    int tipo_modulo;
    recv(socket, &tipo_modulo, sizeof(int), MSG_WAITALL);

    if(tipo_modulo != MODULO_CPU){
        log_error(logger_memory_stick, "## Modulo no esperado: %d", tipo_modulo);
        close(socket);
        return NULL;
    }

    // 2. Mandamos el OK (Crudo)
    int todo_ok = RESPUESTA_OK; 
    // (Si RESPUESTA_OK no compila, podés poner directamente int todo_ok = 1;)
    send(socket, &todo_ok, sizeof(int), 0);

    // 3. Recibimos el ID (Crudo)
    int id_cpu;
    recv(socket, &id_cpu, sizeof(int), MSG_WAITALL);
    
    log_info(logger_memory_stick, "## CPU %d Conectada", id_cpu);

    procesar_peticiones(socket, MODULO_CPU);

    close(socket);
    return NULL;
}

void* atender_kernel_memory(void* arg) {
    int socket_kernel_memory = *(int*)arg;
    free(arg);

    procesar_peticiones(socket_kernel_memory, MODULO_KERNEL_MEMORY);
    
    close(socket_kernel_memory);
    return NULL;
}

