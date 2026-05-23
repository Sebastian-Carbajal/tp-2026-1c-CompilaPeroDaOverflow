#include <utils/utils.h>
#include <utils/conexion.h>
#include <utils/protocolo.h>
#include "main.h"

t_log* swap_logger;
t_config* swap_config;

int main(int argc, char* argv[]) {
//    saludar("swap");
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
        // TODO: despues del handshake, enviar tamanio_total y tamanio_bloque
        // al Kernel Memory como mensaje separado (para checkpoint 2+)
        // enviar_handshake_swap(marca_conexion, handshake_data);
    }

    // Loop de escucha: mantener conexión con Kernel Memory
    if(marca_conexion != -1) {
        log_info(swap_logger, "Esperando operaciones de Kernel Memory...");
        while(1) {
            t_op_code operacion = recibir_operacion(marca_conexion);
            if(operacion == (t_op_code)-1) {
                log_info(swap_logger, "Kernel Memory se desconectó");
                break;
            }
            // Por ahora solo loguear, la lógica real va en checkpoints futuros
            log_info(swap_logger, "Operación recibida: %d", operacion);
        }
    }

    config_destroy(swap_config);
    log_destroy(swap_logger);

    return 0;
}

// Funcion para enviar datos del SWAP al Kernel Memory (post-handshake)
// TODO: usar esto despues del handshake estandar para informar tamanios
void enviar_handshake_swap(int punto_conexion, t_handshake_swap datos){
    uint32_t tamanio_total = datos.tamanio_total;
    uint32_t tamanio_bloque = datos.tamanio_bloque;
    uint32_t codigo_operacion = 11; // Momentáneamente SWAP_HANDSHAKE = 11   

    send(punto_conexion, &codigo_operacion, sizeof(uint32_t), 0);
    send(punto_conexion, &tamanio_total, sizeof(uint32_t), 0);
    send(punto_conexion, &tamanio_bloque, sizeof(uint32_t), 0);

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
