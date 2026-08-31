#include <utils/conexion.h>

//manejo de errores generico para todas las funciones de conexion
static int informar_error(const char *llamada, const char *donde, const char *puerto) {
    assert(logger != NULL);
    log_error(logger, "ERROR %s en %s: %s [puerto=%s]", llamada, donde, strerror(errno), puerto);
    return EXIT_FAILURE;
}

//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ SERVIDOR ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
int iniciar_servidor(const char *puerto) {
    int socket_servidor = intentar_iniciar_servidor(puerto);
    if (socket_servidor == -1)
        exit(EXIT_FAILURE);
    return socket_servidor;
}

int intentar_iniciar_servidor(const char *puerto) {
    const char *llamada_que_fallo = NULL;
    int socket_servidor = -1;

    struct addrinfo criterios = {0}, *direccion_servidor = NULL;
    criterios.ai_family = AF_INET;
    criterios.ai_socktype = SOCK_STREAM;
    criterios.ai_flags = AI_PASSIVE; 

    if (getaddrinfo(NULL, puerto, &criterios, &direccion_servidor) != 0) {
        llamada_que_fallo = "getaddrinfo";
        goto limpieza_y_error;
    }

    socket_servidor = socket(direccion_servidor->ai_family,
                             direccion_servidor->ai_socktype,
                             direccion_servidor->ai_protocol);
    if (socket_servidor == -1) {
        llamada_que_fallo = "socket";
        goto limpieza_y_error;
    }

    int habilitado = 1;
    setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR, &habilitado, sizeof(habilitado));

    if (bind(socket_servidor, direccion_servidor->ai_addr, direccion_servidor->ai_addrlen) != 0) {
        llamada_que_fallo = "bind";
        goto limpieza_y_error;
    }

    if (listen(socket_servidor, SOMAXCONN) != 0) {
        llamada_que_fallo = "listen";
        goto limpieza_y_error;
    }

    freeaddrinfo(direccion_servidor);
    return socket_servidor;

limpieza_y_error:
    informar_error(llamada_que_fallo, __FUNCTION__, puerto);
    if (direccion_servidor != NULL) freeaddrinfo(direccion_servidor);
    if (socket_servidor != -1) close(socket_servidor);
    return -1;
}

int esperar_cliente(int socket_servidor) {
    int socket_cliente = accept(socket_servidor, NULL, NULL);
    if (socket_cliente == -1)
        log_perror(__FUNCTION__, "accept");
    return socket_cliente;
}

//~~~~~~~~~~~~~~~~~~~~~~~~~~ CLIENTE~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

int crear_conexion(const char *ip, const char *puerto) {
    //mismo criterios que el servid, pero sin AI_PASSIVE
    struct addrinfo criterios = {0}, *direccion_servidor = NULL;
    criterios.ai_family   = AF_INET;
    criterios.ai_socktype = SOCK_STREAM;

    if (getaddrinfo(ip, puerto, &criterios, &direccion_servidor) != 0) {
        informar_error("getaddrinfo", __FUNCTION__, puerto);
        return -1;
    }

    int socket_cliente = socket(direccion_servidor->ai_family,
                                direccion_servidor->ai_socktype,
                                direccion_servidor->ai_protocol);
    if (socket_cliente == -1) {
        informar_error("socket", __FUNCTION__, puerto);
        freeaddrinfo(direccion_servidor);
        return -1;
    }

    if (connect(socket_cliente, direccion_servidor->ai_addr, direccion_servidor->ai_addrlen) != 0) {
        if (errno == ECONNREFUSED)
            log_error(logger, "Conexion rechazada en %s:%s (el servidor no esta levantado?)", ip, puerto);
        else
            informar_error("connect", __FUNCTION__, puerto);
        close(socket_cliente);
        freeaddrinfo(direccion_servidor);
        return -1; //no cortamos, decide el que llama
    }

    freeaddrinfo(direccion_servidor);
    return socket_cliente;
}

void liberar_conexion(int socket_descriptor) {
    close(socket_descriptor);
}

//arma las claves del config ahi juntois, ponele "IP_" + "PLACA" ---> IP_PLACA
static bool obtener_ip_y_puerto(t_config *config, const char *nombre_modulo,
                                const char **ip, const char **puerto){
    char clave_ip[256]     = "IP_";
    char clave_puerto[256] = "PUERTO_";

    assert(strlen(nombre_modulo) < sizeof(clave_puerto) - strlen(clave_puerto));
    strncat(clave_ip,     nombre_modulo, sizeof(clave_ip) - strlen(clave_ip) - 1);
    strncat(clave_puerto, nombre_modulo, sizeof(clave_puerto) - strlen(clave_puerto) - 1);

    *ip     = config_get_string_value(config, clave_ip);
    *puerto = config_get_string_value(config, clave_puerto);

    if (*ip == NULL || *puerto == NULL) {
        log_error(logger, "No se pudo leer (%s | %s) del config", clave_ip, clave_puerto);
        return false;
    }
    return true;
}

int conectar_modulo(op_code tipo_handshake, t_config *config, const char *nombre_modulo) {
    Paquete handshake;
    crear_paquete(&handshake, tipo_handshake);
    int socket = conectar_modulo_con_paquete(&handshake, config, nombre_modulo);
    liberar_paquete(&handshake);
    return socket;
}

int conectar_modulo_con_paquete(const Paquete *handshake, t_config *config, const char *nombre_modulo) {
    const char *ip, *puerto;
    if (!obtener_ip_y_puerto(config, nombre_modulo, &ip, &puerto))
        return -1;

    int socket = crear_conexion(ip, puerto);
    if (socket == -1) {
        log_error(logger, "No se pudo conectar a %s (%s:%s)", nombre_modulo, ip, puerto);
        return -1;
    }

    if (!enviar_paquete(socket, handshake)) {
        log_error(logger, "Fallo el envio del handshake a %s", nombre_modulo);
        liberar_conexion(socket);
        return -1;
    }

    Paquete respuesta;
    if (!recibir_paquete(socket, &respuesta) || respuesta.codigo_operacion != HANDSHAKE_OK) {
        log_error(logger, "Handshake fallido: %s respondio op_code %d",
                  nombre_modulo, respuesta.codigo_operacion);
        liberar_paquete(&respuesta);
        liberar_conexion(socket);
        return -1;
    }
    liberar_paquete(&respuesta);
    return socket;
}

//~~~~~~~~~~~~~~~~~~~~PAQUETES~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~+
void crear_paquete(Paquete *paquete, op_code codigo_operacion) {
    paquete->codigo_operacion = codigo_operacion;
    crear_buffer(&paquete->payload);
}

void liberar_paquete(Paquete *paquete) {
    destruir_buffer(&paquete->payload);
}

bool enviar_bytes(int socket, const void *bytes, ssize_t cantidad) {
    const uint8_t *puntero = bytes;
    ssize_t faltan = cantidad;
    if (cantidad == 0)
        return true; //por las duds, enviar 0 bytes no es un error

    while (1) {
        ssize_t enviados = send(socket, puntero, faltan, MSG_NOSIGNAL);
        if (enviados == -1) {
            log_perror(__FUNCTION__, "send");
            return false;
        }
        if (enviados == 0)
            return false; 
        if (enviados >= faltan)
            return true;
        faltan  -= enviados;
        puntero += enviados;
    }
}

bool recibir_bytes(int socket, void *bytes, ssize_t cantidad) {
    uint8_t *puntero = bytes;
    ssize_t faltan = cantidad;

    if (cantidad == 0)
        return true;
    while (1) {
        ssize_t recibidos = recv(socket, puntero, faltan, MSG_WAITALL);
        if (recibidos == -1) {
            log_perror(__FUNCTION__, "recv");
            return false;
        }
        if (recibidos == 0)
            return false;  
        if (recibidos >= faltan)
            return true;
        faltan  -= recibidos;
        puntero += recibidos;
    }
}

bool enviar_buffer(int socket, const Buffer *buffer) {
    if (!enviar_bytes(socket, &buffer->size, sizeof(buffer->size)))
        return false;
    return enviar_bytes(socket, buffer->stream, buffer->size);
}

bool recibir_buffer(int socket, Buffer *buffer) {
    crear_buffer(buffer);
    if (!recibir_bytes(socket, &buffer->size, sizeof(buffer->size)))
        return false;
    if (buffer->size == 0)
        return true; 
    buffer->stream = malloc(buffer->size);
    if (buffer->stream == NULL) {
        log_perror(__FUNCTION__, "malloc");
        abort();
    }
    return recibir_bytes(socket, buffer->stream, buffer->size);
}

bool enviar_paquete(int socket, const Paquete *paquete) {
    if (!enviar_bytes(socket, &paquete->codigo_operacion, sizeof(paquete->codigo_operacion)))
        return false;
    return enviar_buffer(socket, &paquete->payload);
}

bool recibir_paquete(int socket, Paquete *paquete) {
    if (!recibir_bytes(socket, &paquete->codigo_operacion, sizeof(paquete->codigo_operacion))) {
        crear_paquete(paquete, CLIENTE_DESCONECTADO);
        return false;
    }
    if (!recibir_buffer(socket, &paquete->payload)) {
        destruir_buffer(&paquete->payload);
        return false;
    }
    return true;
}

void enviar_codigo(int socket, op_code codigo_operacion) {
    Paquete paquete;
    crear_paquete(&paquete, codigo_operacion);
    enviar_paquete(socket, &paquete);
    liberar_paquete(&paquete);
}

op_code recibir_codigo(int socket) {
    Paquete paquete;
    if (!recibir_paquete(socket, &paquete))
        return CLIENTE_DESCONECTADO;
    op_code codigo = paquete.codigo_operacion;
    liberar_paquete(&paquete);
    return codigo;
}

bool esperar_paquete(Paquete *paquete, op_code operacion_esperada, int socket) {
    while (1) {
        if (!recibir_paquete(socket, paquete))
            return false;
        if (paquete->codigo_operacion == operacion_esperada)
            return true;

        log_warning(logger, "op_code inesperado: %d. Ignorando paquete", paquete->codigo_operacion);
        liberar_paquete(paquete);
    }
}