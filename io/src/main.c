#include "main.h"
#include <utils/utils.h>
#include <utils/conexion.h>
#include <utils/protocolo.h>
#include <utils/proceso.h>
#include <utils/serializacion.h>
#include <readline/readline.h>
#include <commons/string.h>
#include <stdio.h>
#include <unistd.h>

t_log* io_logger;
t_config* io_config;

char* ip;
char* puerto;
char* nivel_log;
int punto_conexion_kernel;

char* ip_memory;
char* port_memory;
int memory_conection;


int main(int argc, char* argv[]) {
//  saludar("io");  
    if(argc < 3) {
        fprintf(stderr, "Error: Uso correcto: %s [config] [tipo]\n", argv[0]); // Validar argumentos ingresados en terminal
        return EXIT_FAILURE;
    }

    // Iniciar log y config IO
    io_config = crear_config(argv[1]);

    // Configurar datos de salida sobre Kernel
    ip = config_get_string_value(io_config, "IP_KERNEL");
    puerto = config_get_string_value(io_config, "PUERTO_KERNEL");
    nivel_log = config_get_string_value(io_config, "LOG_LEVEL");

    // Configurar datos de salida sobre Memoria
    ip_memory = config_get_string_value(io_config, "IP_MEMORIA");
    port_memory = config_get_string_value(io_config, "PUERTO_MEMORIA");

    io_logger = iniciar_logger("io.log", "IO", nivel_log);

    // Se informa por consola la salida del nivel del log
    log_info(io_logger, "IP Kernel: %s", ip);
    log_info(io_logger, "Puerto Kernel: %s", puerto);
    log_info(io_logger, "LOG_LEVEL=%s", nivel_log);

    // Funcion crear_conexion con Kernel Schedule
    punto_conexion_kernel = crear_conexion(ip, puerto, io_logger); 
    // Funcion crear_conexion con Memoria
    memory_conection = crear_conexion(ip_memory, port_memory, io_logger);
    
    if(punto_conexion_kernel == -1 || memory_conection == -1){
        log_info(io_logger, "Fallo al conectar con los servidores");
        return EXIT_FAILURE;
    }
    else{
        // Socket connect exitoso y retorno del handshake enviado
        log_info(io_logger, "## Conectado a Kernel Scheduler");
        enviar_handshake(punto_conexion_kernel, MODULO_IO);
        log_info(io_logger, "Handshake enviado: %s", argv[2]);

        // Retorno del handshake enviado a memoria
        enviar_handshake(memory_conection, MODULO_IO);
        log_info(io_logger, "Handshake enviado a memoria");

        int kernel_conectado = 1;

        while(kernel_conectado){
            t_op_code codigo_operacion = recibir_operacion(punto_conexion_kernel);

            // Verificar desconexión del Kernel 
            if (codigo_operacion == (t_op_code)-1) {
                log_info(io_logger, "El Kernel cerró la conexión. Finalizando ejecución del módulo I/O de forma segura...");
                kernel_conectado = 0; // Cambia la variable para que termine el while
                break;                // Rompe el switch al instante
            }


            switch(codigo_operacion){
                case IO_SLEEP: 
                {
                    int size_buffer;
                    void* buffer = recibir_buffer(&size_buffer, punto_conexion_kernel);
                    int tiempo_a_dormir = *((int*)buffer);
                    int pid;
                    int offset = 0;

                    memcpy(&pid, buffer + offset, sizeof(int));
                    offset += sizeof(int);
                    
                    memcpy(&tiempo_a_dormir, buffer + offset, sizeof(int));

                    log_info(io_logger, "## PID: %d - Inicio de IO", pid);

                    log_info(io_logger, "## PID: %d - Haciendo sleep por %d milisegundos.", pid, tiempo_a_dormir);
                    usleep(tiempo_a_dormir * 1000);
                    log_info(io_logger, "## PID: %d - Fin de IO", pid);
                    
                    t_paquete* paquete_ok = crear_paquete(IO_FIN_OPERACION);
                    agregar_a_paquete(paquete_ok, &pid, sizeof(int));
                    enviar_paquete(paquete_ok, punto_conexion_kernel);
                    
                    eliminar_paquete(paquete_ok);
                    free(buffer);
                    
                    break;
                }
                
                case IO_STDIN:
                {
                    // Recibir tamaño y contenido (payload) del paquete
                    int payload_size;
                    void* payload_kernel = recibir_buffer(&payload_size, punto_conexion_kernel);

                    // Inicializar variables para almacenar lo enviado por el Kernel
                    int pid;
                    int tamanio_lectura;
                    uint32_t direccion_fisica;
                    int offset_kernel = 0;

                    // Deserializar datos del buffer
                    //Extraer el PID inicialmente del buffer
                    memcpy(&pid, payload_kernel + offset_kernel, sizeof(int));
                    offset_kernel += sizeof(int);
                    // Extraer el tamaño del buffer
                    memcpy(&tamanio_lectura, payload_kernel + offset_kernel, sizeof(int));
                    offset_kernel += sizeof(int);

                    // Extraer dirección donde se almacena el contenido del buffer
                    memcpy(&direccion_fisica, payload_kernel + offset_kernel, sizeof(uint32_t));
                    offset_kernel += sizeof(int);

                    log_info(io_logger, "## PID: %d - Inicio de IO", pid);

                    log_info(io_logger, "## PID: %d - Ingrese %d caracteres:", pid, tamanio_lectura);

                    char* texto_ingresado = readline("> Ingrese texto: ");
                    // Establecer limite en el ingreso de texto para evitar buffer overflow
                    char* texto_resultante = string_substring_until(texto_ingresado, tamanio_lectura);
                    int longitud_texto = string_length(texto_resultante);

                    // CREAR PAQUETE A MEMORIA
                    t_paquete* peticion_escritura = crear_paquete(PETICION_ESCRITURA_A_MEMORIA);

                    // Serializar dirección de memoria de escritura, tamaño y string (texto) 
                    agregar_a_paquete(peticion_escritura, &direccion_fisica, sizeof(uint32_t));
                    agregar_a_paquete(peticion_escritura, &longitud_texto, sizeof(int));
                    agregar_a_paquete(peticion_escritura, &texto_resultante, longitud_texto + 1);

                    enviar_paquete(peticion_escritura, memory_conection);
                    eliminar_paquete(peticion_escritura);

                    // Esperar a que memoria avise el guardado del paquete
                    t_op_code ok_memoria = recibir_operacion(memory_conection);

                    // En caso de que la memoria pase por un crasheo
                        if(ok_memoria == (t_op_code)-1){
                            log_error(io_logger, "Error: La Memoria se desconectó en plena operación STDIN.");
                            free(texto_ingresado);
                            free(texto_resultante);
                            free(payload_kernel);
                            break;
                        }

                        if(ok_memoria == RESPUESTA_OK_MEMORIA) {
                            log_info(io_logger, "Memoria confirmó la escritura.");

                            int size_basura;
                            void* basura = recibir_buffer(&size_basura, memory_conection); 
                            free(basura);
                            
                        } else {
                            log_error(io_logger, "Error desconocido en memoria. Código recibido: %d", ok_memoria);
                            free(texto_ingresado);
                            free(texto_resultante);
                            free(payload_kernel);
                            break;
                        }

                    log_info(io_logger, "## PID: %d - Fin de IO", pid);

                    t_paquete* paquete_ok = crear_paquete(IO_FIN_OPERACION); 
                    agregar_a_paquete(paquete_ok, &pid, sizeof(int));
                    enviar_paquete(paquete_ok, punto_conexion_kernel);

                    eliminar_paquete(paquete_ok);

                    free(texto_ingresado);
                    free(texto_resultante);
                    free(payload_kernel);
                    break;

                }

                case IO_STDOUT:
                {
                    // Recibir tamaño y contenido (payload) del paquete
                    int payload_size;
                    void* payload_kernel = recibir_buffer(&payload_size, punto_conexion_kernel);

                    // Inicializar variables para almacenar lo enviado por el Kernel
                    int pid;
                    int tamanio_a_imprimir;
                    uint32_t direccion_fisica;
                    int offset_kernel = 0;

                    // Deserializar datos del buffer
                    //Extraer el PID inicialmente
                    memcpy(&pid, payload_kernel + offset_kernel, sizeof(int));
                    offset_kernel += sizeof(int);
                    // Extraer el tamaño del buffer
                    memcpy(&tamanio_a_imprimir, payload_kernel + offset_kernel, sizeof(int));
                    offset_kernel += sizeof(int);

                    // Extraer dirección donde se almacena el contenido del buffer
                    memcpy(&direccion_fisica, payload_kernel + offset_kernel, sizeof(uint32_t));
                    offset_kernel += sizeof(int);

                    log_info(io_logger, "## PID: %d - Inicio de IO", pid);

                    log_info(io_logger, "Petición STDOUT: Leer %d bytes y guardar en %d", tamanio_a_imprimir, direccion_fisica);

                    // CREAR PAQUETE A MEMORIA
                    t_paquete* peticion_lectura = crear_paquete(PETICION_LECTURA_A_MEMORIA);

                    // Serializar dirección de memoria de escritura, tamaño y string (texto) 
                    agregar_a_paquete(peticion_lectura, &direccion_fisica, sizeof(uint32_t));
                    agregar_a_paquete(peticion_lectura, &tamanio_a_imprimir, sizeof(int));

                    enviar_paquete(peticion_lectura, memory_conection);
                    eliminar_paquete(peticion_lectura);

                    // Esperar a que memoria avise el guardado del paquete
                    t_op_code ok_memoria = recibir_operacion(memory_conection);

                    // En caso de que la memoria pase por un crasheo 
                        if (ok_memoria == (t_op_code)-1) {
                            log_error(io_logger, "Error: La Memoria se desconectó en plena operación STDOUT.");
                            free(payload_kernel);
                            break; 
                        }

                        if(ok_memoria == RESPUESTA_TEXTO_MEMORIA){
                            int tamanio_texto;
                            void* texto_memoria = recibir_buffer(&tamanio_texto, memory_conection);
                            char* texto = malloc(tamanio_texto + 1);
                            memcpy(texto, texto_memoria, tamanio_texto);
                            texto[tamanio_texto] = '\0';

                            log_info(io_logger, "## PID: %d - %s", pid, texto);

                            free(texto);
                            free(texto_memoria);
                            
                        } else if(ok_memoria == RESPUESTA_OK_MEMORIA) {
                            // Se recibe una respuesta OK por parte de la memoria pero no envío contenido para imprimir
                            log_error(io_logger, "ERROR: La memoria devolvió OK pero no envió el texto.");
                            free(payload_kernel);
                            break;
                        } else {
                            log_error(io_logger, "Error desconocido en memoria. Código recibido: %d", ok_memoria);                            
                            free(payload_kernel);
                            break;
                        }

                    log_info(io_logger, "## PID: %d - Fin de IO", pid);

                    t_paquete* paquete_ok = crear_paquete(IO_FIN_OPERACION); 
                    agregar_a_paquete(paquete_ok, &pid, sizeof(int));
                    enviar_paquete(paquete_ok, punto_conexion_kernel);

                    eliminar_paquete(paquete_ok);
                    free(payload_kernel);
                    break;
                }
                default: 
                    log_warning(io_logger, "Operación desconocida recibida del Kernel.");
                    break;
            }
        }
    }

    close(punto_conexion_kernel);
    config_destroy(io_config);
    log_destroy(io_logger);

    return EXIT_SUCCESS;

}
