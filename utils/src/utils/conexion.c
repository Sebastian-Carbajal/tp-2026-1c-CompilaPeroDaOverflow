#include <utils/conexion.h>

int enviar_datos(int socket, void* datos, int tamanio) {
    int bytes_enviados = 0;
    while (bytes_enviados < tamanio) {
        int resultado = send(socket, datos + bytes_enviados, tamanio - bytes_enviados, 0);
        if (resultado <= 0) return -1;
        bytes_enviados += resultado;
    }
    return 0;
}

int recibir_datos(int socket, void* buffer, int tamanio) {
    int bytes_recibidos = 0;
    while (bytes_recibidos < tamanio) {
        int resultado = recv(socket, buffer + bytes_recibidos, tamanio - bytes_recibidos, 0);
        if (resultado <= 0) return -1;
        bytes_recibidos += resultado;
    }
    return 0;
}

int crear_servidor(char* puerto, t_log* logger) {
    int socket_servidor = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_servidor == -1) {
        log_error(logger, "Error al crear el socket servidor");
        return -1;
    }

    int activado = 1;
    setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR, &activado, sizeof(activado));

    struct sockaddr_in direccion;
    direccion.sin_family = AF_INET;
    direccion.sin_port = htons(atoi(puerto));
    direccion.sin_addr.s_addr = INADDR_ANY;

    if (bind(socket_servidor, (struct sockaddr*)&direccion, sizeof(direccion)) == -1) {
        log_error(logger, "Error en bind del puerto %s", puerto);
        close(socket_servidor);
        return -1;
    }

    if (listen(socket_servidor, SOMAXCONN) == -1) {
        log_error(logger, "Error en listen");
        close(socket_servidor);
        return -1;
    }

    log_info(logger, "Servidor escuchando en puerto %s", puerto);
    return socket_servidor;
}

int esperar_cliente(int socket_servidor, t_log* logger) {
    int socket_cliente = accept(socket_servidor, NULL, NULL);
    if (socket_cliente == -1) {
        log_error(logger, "Error al aceptar conexión");
    }
    return socket_cliente;
}

int crear_conexion(char* ip, char* puerto, t_log* logger) {
    int socket_cliente = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_cliente == -1) {
        log_error(logger, "Error al crear socket cliente");
        return -1;
    }

    struct sockaddr_in direccion;
    direccion.sin_family = AF_INET;
    direccion.sin_port = htons(atoi(puerto));
    inet_pton(AF_INET, ip, &direccion.sin_addr);

    if (connect(socket_cliente, (struct sockaddr*)&direccion, sizeof(direccion)) == -1) {
        log_error(logger, "Error al conectar a %s:%s", ip, puerto);
        close(socket_cliente);
        return -1;
    }

    log_info(logger, "Conectado a %s:%s", ip, puerto);
    return socket_cliente;
}

int enviar_handshake(int socket, t_tipo_modulo tipo_modulo) {
    t_op_code operacion = HANDSHAKE;
    if (enviar_datos(socket, &operacion, sizeof(t_op_code)) == -1) return -1;
    if (enviar_datos(socket, &tipo_modulo, sizeof(t_tipo_modulo)) == -1) return -1;

    t_op_code respuesta;
    if (recibir_datos(socket, &respuesta, sizeof(t_op_code)) == -1) return -1;
    return (respuesta == HANDSHAKE_OK) ? 0 : -1;
}

t_tipo_modulo recibir_handshake(int socket) {
    t_op_code operacion;
    if (recibir_datos(socket, &operacion, sizeof(t_op_code)) == -1) return -1;
    if (operacion != HANDSHAKE) return -1;

    t_tipo_modulo tipo;
    if (recibir_datos(socket, &tipo, sizeof(t_tipo_modulo)) == -1) return -1;
    return tipo;
}

void enviar_handshake_ok(int socket) {
    t_op_code respuesta = HANDSHAKE_OK;
    enviar_datos(socket, &respuesta, sizeof(t_op_code));
}
