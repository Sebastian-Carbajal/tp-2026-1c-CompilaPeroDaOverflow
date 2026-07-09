#include <sys/mman.h> // Para mmap, PROT_READ, PROT_WRITE, MAP_SHARED
#include <fcntl.h>    // Para open, O_RDWR, O_CREAT
#include <unistd.h>
#include <sys/stat.h> // Para S_IRUSR, S_IWUSR
#include <utils/utils.h>
#include <utils/conexion.h>
#include <utils/protocolo.h>
#include <utils/serializacion.h>
#include <commons/bitarray.h>
#include <math.h>
#include "main.h"

t_log* swap_logger;
t_config* swap_config;

t_bitarray* bitmap_swap;
void* puntero_memoria_bitmap;
uint32_t cantidad_bloques_swap;
uint32_t tamanio_bloque;

void* espacio_memoria_swap;

int main(int argc, char* argv[]) {
    if(argc < 2) {
        fprintf(stderr, "Error: Uso correcto: %s [config] [tipo]\n", argv[0]); // Validar argumentos ingresados en terminal
        return EXIT_FAILURE;
    }

    swap_config = crear_config(argv[1]);

    char* nivel_log = config_get_string_value(swap_config, "LOG_LEVEL");
    char* path_archivo = config_get_string_value(swap_config, "SWAP_FILE_PATH");
    uint32_t tamanio_total = config_get_int_value(swap_config, "SWAP_FILE_SIZE");
    tamanio_bloque = config_get_int_value(swap_config, "BLOCK_SIZE");

    swap_logger = iniciar_logger("swap.log", "SWAP", nivel_log);

    log_info(swap_logger, "LOG_LEVEL=%s", nivel_log);
    log_info(swap_logger, "SWAP_FILE_PATH=%s", path_archivo);
    log_info(swap_logger, "SWAP_FILE_SIZE=%u", tamanio_total);
    log_info(swap_logger, "BLOCK_SIZE=%u", tamanio_bloque);

    preparar_espacio_swap(path_archivo, tamanio_total, swap_logger);

    inicializar_bitmap_swap(tamanio_total, tamanio_bloque);

    t_handshake_swap handshake_data;
    handshake_data.tamanio_total = tamanio_total;
    handshake_data.tamanio_bloque = tamanio_bloque;

    // Funcion crear_conexion con Kernel Memory
    char* ip_memoria = config_get_string_value(swap_config, "IP_KERNEL_MEMORIA");
    char* puerto_memoria = config_get_string_value(swap_config, "PUERTO_KERNEL_MEMORIA");

    int marca_conexion = crear_conexion(ip_memoria, puerto_memoria, swap_logger);

    if(marca_conexion == -1){
        log_info(swap_logger, "Fallo de conexion con el Kernel Memory"); 
    } else{
        log_info(swap_logger, "## Conectado a Kernel Memory");
        // Handshake estandar para que Kernel Memory identifique al modulo
        enviar_handshake(marca_conexion, MODULO_SWAP);
        // Posterior al handshake estándar, enviar tamanio_total y tamanio_bloque
        enviar_handshake_swap(marca_conexion, handshake_data);
    }

    // mantener conexion
    if(marca_conexion != -1) {
        log_info(swap_logger, "Esperando operaciones de Kernel Memory...");
        while(1) {
            t_op_code operacion = recibir_operacion(marca_conexion);
            if(operacion == (t_op_code)-1) {
                log_info(swap_logger, "Kernel Memory se desconectóo");
                break;
            }

            log_info(swap_logger, "Operación recibida: %d", operacion);

            switch(operacion){
                case SWAP_RESERVAR_BLOQUE:
                {
                    // Se hace limpieza en caso de que el Kernel mande datos basura
                    int size_residual;
                    void* buffer_residual = recibir_buffer(&size_residual, marca_conexion);
                    free(buffer_residual);

                    log_info(swap_logger, "Petición recibida: RESERVAR BLOQUE.");
                    
                    int bloque_reservado = -1;
                    
                    // Recorremos el swap bitarray mediante la búsqueda secuencial, bajo el criterio First-Fit 
                    for (int i = 0; i < cantidad_bloques_swap; i++) {
                        // bitarray_test_bit devuelve si está ocupado o libre 
                        if (bitarray_test_bit(bitmap_swap, i) == 0) {
                            
                            // Se encuentra el bloque libre, se lo setea a 1
                            bitarray_set_bit(bitmap_swap, i);
                            bloque_reservado = i;
                            
                            log_info(swap_logger, "Bloque %d reservado exitosamente.", bloque_reservado);
                            break;
                        }
                    }

                    if(bloque_reservado != -1){
                        // Se manda el indice del bloque reservado
                        t_paquete* paquete_reservado = crear_paquete(RESPUESTA_OK_SWAP);
                        agregar_a_paquete(paquete_reservado, &bloque_reservado, sizeof(int));
                        enviar_paquete(paquete_reservado, marca_conexion);
                        eliminar_paquete(paquete_reservado);
                    } else {
                        // Sin espacio en Swap
                        log_error(swap_logger, "ERROR: No hay bloques libres en SWAP");
                        
                        t_paquete* paquete_error = crear_paquete(RESPUESTA_OK_SWAP);
                        agregar_a_paquete(paquete_error, &bloque_reservado, sizeof(int));
                        enviar_paquete(paquete_error, marca_conexion);
                        eliminar_paquete(paquete_error);
                    }
                    
                    break;
                }    
                case SWAP_ESCRIBIR_BLOQUE:
                {
                    int size_buffer;
                    void* buffer = recibir_buffer(&size_buffer, marca_conexion);  

                    // 1. Deserializar los datos enviados por Kernel Memory
                    int offset_buffer = 0;
                    int numero_bloque;

                    memcpy(&numero_bloque, buffer + offset_buffer, sizeof(int));
                    offset_buffer += sizeof(int);
                    
                    // Bytes reales de la página
                    void* contenido_pagina = buffer + offset_buffer;

                    log_info(swap_logger, "Petición recibida: ESCRIBIR BLOQUE %d.", numero_bloque);

                    // Validación nro bloque
                    if (numero_bloque < 0 || numero_bloque >= cantidad_bloques_swap) {
                        log_error(swap_logger, "Error: Índice de bloque fuera de rango: %d", numero_bloque);
                        free(buffer);
                        break;
                    }

                    // Calcular el desplazamiento en el MMAP
                    uint32_t desplazamiento = numero_bloque * tamanio_bloque;

                    // Se copian los bytes del buffer al archivo mapeado 
                    memcpy(espacio_memoria_swap + desplazamiento, contenido_pagina, tamanio_bloque);

                    // 'msync' obliga al SO a que sincronicen los cambios instantaneamente
                    msync(espacio_memoria_swap + desplazamiento, tamanio_bloque, MS_SYNC);

                    log_info(swap_logger, "Bloque %d escrito correctamente en el archivo binario.", numero_bloque);

                // Respuesta tras realizar operación 
                    t_paquete* paquete_ok = crear_paquete(RESPUESTA_OK_SWAP);
                    enviar_paquete(paquete_ok, marca_conexion);

                // Se limpia el heap
                    eliminar_paquete(paquete_ok);
                    free(buffer);
                    break;
                }
                case SWAP_LEER_BLOQUE:
                {
                    int length_buffer;
                    void* buffer = recibir_buffer(&length_buffer, marca_conexion);

                    // Deserializar con el fin de extraer el bloque a leer por parte de Memory
                    int offset_buf = 0;
                    int nro_bloque;

                    memcpy(&nro_bloque, buffer + offset_buf, sizeof(int));
                    free(buffer);

                    log_info(swap_logger, "Petición recibida: LEER BLOQUE %d.", nro_bloque);

                    // Validación nro bloque
                    if (nro_bloque < 0 || nro_bloque >= cantidad_bloques_swap) {
                        log_error(swap_logger, "Error: Índice de bloque fuera de rango: %d", nro_bloque);
                        free(buffer);
                        break;
                    }

                    // Se cálcula dónde empiezan los datos
                    uint32_t desplazamiento_buffer = nro_bloque * tamanio_bloque;

                    // Reservar memoria en heap con el fin de extraer bytes del archivo
                    void* cont_pagina = malloc(tamanio_bloque);
                
                    // Se copian desde el archivo mapeado
                    memcpy(cont_pagina, espacio_memoria_swap + desplazamiento_buffer, tamanio_bloque);

                    log_info(swap_logger, "Bloque %d leído con éxito del archivo binario. Enviando a Memoria...", nro_bloque);

                    // Se empaqueta los bytes exactos para enviar a Memoria 
                    t_paquete* paquete_lectura = crear_paquete(RESPUESTA_OK_SWAP);
                    agregar_a_paquete(paquete_lectura, cont_pagina, tamanio_bloque);
                    enviar_paquete(paquete_lectura, marca_conexion);
                    
                    eliminar_paquete(paquete_lectura);
                    free(cont_pagina);
                    break;
                }
                case SWAP_LIBERAR_BLOQUE:
                {
                    int size_buffer;
                    void* buffer = recibir_buffer(&size_buffer, marca_conexion);
                    int numero_bloque;
                    memcpy(&numero_bloque, buffer, sizeof(int));
                    free(buffer);

                    log_info(swap_logger, "Petición recibida: LIBERAR BLOQUE %d.", numero_bloque);

                    // Validación nro bloque
                    if (numero_bloque >= 0 && numero_bloque < cantidad_bloques_swap) {
                        // Marcar el bloque como libre en el bitmap
                        bitarray_clean_bit(bitmap_swap, numero_bloque);
                        log_info(swap_logger, "Bloque %d liberado correctamente.", numero_bloque);
                    } else {
                        log_error(swap_logger, "Error: Índice de bloque fuera de rango: %d", numero_bloque);
                    }

                    // Confirmación al Kernel Memory
                    t_paquete* paquete_ok = crear_paquete(RESPUESTA_OK_SWAP);
                    enviar_paquete(paquete_ok, marca_conexion);
                    eliminar_paquete(paquete_ok);
                    break;
                }
                default:
                    log_warning(swap_logger, "Operación no reconocida.");
                    break;
            }
        }
    }

    munmap(espacio_memoria_swap, tamanio_total);

    bitarray_destroy(bitmap_swap);
    free(puntero_memoria_bitmap);

    config_destroy(swap_config);
    log_destroy(swap_logger);

    return 0;
}

// Funcion para enviar datos del SWAP al Kernel Memory (post-handshake)
// TODO: usar esto despues del handshake estandar para informar tamanios
void enviar_handshake_swap(int punto_conexion, t_handshake_swap datos){
    t_paquete* paquete = crear_paquete(HANDSHAKE_SWAP);

    agregar_a_paquete(paquete, &(datos.tamanio_total), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(datos.tamanio_bloque), sizeof(uint32_t));

    enviar_paquete(paquete, punto_conexion);

    eliminar_paquete(paquete);

    log_info(swap_logger, "Handshake especial enviado: Total %u | Bloque %u", datos.tamanio_total, datos.tamanio_bloque);

}

void preparar_espacio_swap(char* path, uint32_t tamanio, t_log* logger) {
    // Creación de archivo binario de escritura y lectura
    int fd = open(path, O_RDWR | O_CREAT, S_IRUSR | S_IWUSR);
    if(fd == -1){
        log_error(logger, "Error al crear/abrir el archivo de swap en %s", path);
        exit(EXIT_FAILURE); 
    }

    // Se usa ftruncate para establecer el tamaño exacto sin tener que escribir ceros uno por uno.
    if(ftruncate(fd, tamanio) == -1){
        log_error(logger, "Error al redimensionar el archivo de swap");
        close(fd);
        exit(EXIT_FAILURE);
    }

    espacio_memoria_swap = mmap(NULL, tamanio, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

    if (espacio_memoria_swap == MAP_FAILED) {
        log_error(logger, "Error al ejecutar mmap sobre el archivo swap");
        close(fd);
        exit(EXIT_FAILURE);
    }
    
    close(fd);
    log_info(logger, "Espacio de Swap mapeado exitosamente en %s", path);
    
}

void inicializar_bitmap_swap(uint32_t tamanio_total, uint32_t tamanio_bloque){
    cantidad_bloques_swap = tamanio_total / tamanio_bloque;

    // Calcular bytes necesarios para almacenar en RAM
    // Se suma por 7 por una cuestión de redondeo al dividir por 8
    uint32_t bytes_necesarios = (cantidad_bloques_swap + 7) / 8;

    puntero_memoria_bitmap = malloc(bytes_necesarios);
    memset(puntero_memoria_bitmap, 0, bytes_necesarios);

    bitmap_swap = bitarray_create_with_mode(puntero_memoria_bitmap, bytes_necesarios, LSB_FIRST);

    log_info(swap_logger, "Bitmap inicializado: %u bloques disponibles.", cantidad_bloques_swap);
}