#ifndef CONEXION_CON_MEMORIA_H
#define CONEXION_CON_MEMORIA_H

#include <stdbool.h>
#include <stdint.h>

// Peticiones request-response al Kernel Memory (socket_memoria_global,
// protegidas por mutex_peticiones_memoria).
void finalizar_proceso_en_memoria(int pid);
bool crear_segmento_en_memoria(int pid, int id_segmento, uint32_t tamanio);
void eliminar_segmento_en_memoria(int pid, int id_segmento);
bool suspender_proceso_en_memoria(int pid);
bool desuspender_proceso_en_memoria(int pid);

// Lectura/escritura de datos de usuario (para STDIN/STDOUT vía el KS)
void* leer_datos_de_memoria(int pid, uint32_t dir_fisica, uint32_t tamanio);
void escribir_datos_en_memoria(int pid, uint32_t dir_fisica, void* datos, uint32_t tamanio);

// Segunda conexión: hilo que escucha los mensajes que INICIA el KM
// (compactación, memoria nueva, memoria corrupta).
void* atender_notificaciones_memoria(void* arg);
int conectar_notificaciones_memoria(char* ip, char* puerto);

#endif
