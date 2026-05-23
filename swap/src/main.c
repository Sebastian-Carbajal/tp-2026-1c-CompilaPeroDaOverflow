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

int main(int argc, char* argv[]) {
    if(argc < 2) {
        fprintf(stderr, "Error: Uso correcto: %s [config] [tipo]\n", argv[0]); // Validar argumentos ingresados en terminal
        return EXIT_FAILURE;
    }

    swap_config = crear_config(argv[1]);

    char* nivel_log = config_get_string_value(swap_config, "LOG_LEVEL");
    char* path_archivo = config_get_string_value(swap_config, "SWAP_FILE_PATH");
    uint32_t tamanio_total = config_get_int_value(swap_config, "SWAP_FILE_SIZE");
    uint32_t tamanio_bloque = config_get_int_value(swap_config, "BLOCK_SIZE");

    swap_logger = iniciar_logger("swap.log", "SWAP", nivel_log);

    log_info(swap_logger, "LOG_LEVEL=%s", nivel_log);
    log_info(swap_logger, "SWAP_FILE_PATH=%s", path_archivo);
    log_info(swap_logger, "SWAP_FILE_SIZE=%u", tamanio_total);
    log_info(swap_logger, "BLOCK_SIZE=%u", tamanio_bloque);

    preparar_espacio_swap(path_archivo, tamanio_total, swap_logger);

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
                    int size_residual;
                    void* buf = recibir_buffer(&size_residual, marca_conexion);
                    free(buf);
                    log_info(swap_logger, "(MOCK) Petición recibida: RESERVAR BLOQUE.");
                    
                    int bloque_reservado = 0;
                    
                    t_paquete* paquete_reservado = crear_paquete(RESPUESTA_OK_SWAP);
                    
                    agregar_a_paquete(paquete_reservado, &bloque_reservado, sizeof(int));
                    enviar_paquete(paquete_reservado, marca_conexion);
                    eliminar_paquete(paquete_reservado);
                    break;

                case SWAP_ESCRIBIR_BLOQUE:
                    // Limpiar datos enviados por el Kernel Memory (Más adelante se alocan a la RAM)
                    int size_basura;
                    void* buffer = recibir_buffer(&size_basura, marca_conexion);
                    free(buffer);

                    log_info(swap_logger, "(MOCK) Petición recibida: ESCRIBIR BLOQUE. Datos descartados con éxito.");
                    
                    t_paquete* paquete_ok = crear_paquete(RESPUESTA_OK_SWAP);

                    enviar_paquete(paquete_ok, marca_conexion);
                    eliminar_paquete(paquete_ok);
                    break;

                case SWAP_LEER_BLOQUE:
                    // Mismo propósito que en case ESCRIBIR_BLOQUE
                    recibir_buffer(&size_basura, marca_conexion);
                    free(buffer); 

                    log_info(swap_logger, "(MOCK) Petición recibida: LEER BLOQUE. Devolviendo datos falsos...");
                
                    t_paquete* paquete_lectura = crear_paquete(RESPUESTA_OK_SWAP);
                    char* datos_prueba = "PAGINA_OK";
                    
                    agregar_a_paquete(paquete_lectura, datos_prueba, strlen(datos_prueba) + 1);
                    enviar_paquete(paquete_lectura, marca_conexion);
                    eliminar_paquete(paquete_lectura);
                    break;

                default:
                    log_warning(swap_logger, "Operación no reconocida.");
                    break;
            }
        }
    }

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
    FILE* file = fopen(path, "wb+");
    if (file == NULL) {
        log_error(logger, "Error al crear el archivo de swap en %s", path);
        exit(EXIT_FAILURE);
    }

    // Usamos ftruncate para establecer el tamaño exacto sin tener que escribir ceros uno por uno.
    int fd = fileno(file); // Se obtiene el fd (int) de file
    if (ftruncate(fd, tamanio) == -1) {
        log_error(logger, "Error al redimensionar el archivo de swap");
        fclose(file);
        exit(EXIT_FAILURE);
    }

//    log_info(logger, "Espacio de Swap creado exitosamente en %s (Tamaño: %u bytes)", path, tamanio);
    fclose(file);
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