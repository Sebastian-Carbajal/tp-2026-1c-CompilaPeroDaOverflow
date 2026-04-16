#include <utils/utils.h>

void saludar(char* quien) {
    printf("Hola desde %s!!\n", quien);
}

t_log* iniciar_logger(char* archivo_log, char* nombre_modulo, char* nivel_str){
    t_log_level nivel = log_level_from_string(nivel_str);
    t_log* nuevo_logger = log_create(archivo_log, nombre_modulo, true, nivel);
    if (nuevo_logger == NULL) {
        perror("Error al crear el logger");
        exit(EXIT_FAILURE);
    }
    return nuevo_logger;
}

t_config* crear_config(char* path){
    t_config* nuevo_config;
    nuevo_config = config_create(path);
    if(nuevo_config == NULL) {
        perror("Error al cargar el archivo de configuracion");
        exit(EXIT_FAILURE);
    }
    return nuevo_config;
}

int crear_conexion(char *ip, char* puerto){
	struct addrinfo hints;
	struct addrinfo *server_info;
    int err;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;

	getaddrinfo(ip, puerto, &hints, &server_info);

	int socket_cliente = socket(server_info->ai_family,
							    server_info->ai_socktype,
							    server_info->ai_protocol);
    err = connect(socket_cliente, 
            server_info->ai_addr,
            server_info->ai_addrlen);

    if(err == -1){
        freeaddrinfo(server_info);
        close(socket_cliente);
        return -1;
    }

	freeaddrinfo(server_info);

	return socket_cliente;
}


//Cuidado con los parametros
int iniciar_servidor(char* puerto, t_log* logger){
    struct addrinfo hints;
    struct addrinfo* servinfo;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    getaddrinfo(NULL, puerto, &hints, &servinfo);
    int socket_servidor = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);
        if (socket_servidor < 0) {
        log_error(logger, "Error: no se pudo crear el socket correctamente");
        freeaddrinfo(servinfo);
        return -1;
    }
    int opt = 1;
    setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(int));
    bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen);
	listen(socket_servidor, SOMAXCONN);

    freeaddrinfo(servinfo);
    	return socket_servidor;

}

int esperar_cliente(int socket_servidor, t_log* logger)
{

	int socket_cliente = accept(socket_servidor, NULL, NULL);
  	if (socket_cliente == -1) {
        log_error(logger, "Error al aceptar cliente");
        return -1;
    }


	return socket_cliente;
}

void enviar_handshake(int socket, char* modulo) {

    send(socket, modulo, strlen(modulo) + 1, 0);
}