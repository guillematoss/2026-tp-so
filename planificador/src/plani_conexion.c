#include "plani_conexion.h"
#include "plani_atencion.h"

 /*============================
lucas(29/8): MENSAJE PARA PLACA Y STORAGE:
de mi lado, conecto como cliente hacia ustedes dos, lo q necesito es q
me acepten el paquete con el op_code HANDSHAKE_PLANIFICADOR (viene con el payload
vacio ya que es solo para comenzar la comunicacion xd) y me contesten HANDSHAKE_OK, sin el ok
no puedo comenzar con la comunicacion (ademas el puerto que levanten tiene que ser el mismo que
tengo puesto en config o si quieren cambien el mio, como ustedes vean, lo copie del tp asi sin mas
=====================================================*/

void conectar_con_modulos(void) {
    socket_placa = conectar_modulo(HANDSHAKE_PLANIFICADOR, config, "PLACA"); //en utils/conexion pueden chusmear en la parte de cliente
    if (socket_placa == -1) exit(EXIT_FAILURE);
    log_info(logger, "Conectado a PLACA exitosamente"); //lo dejo log_info por el momento, pero despues lo tengo que cambiar mas adelante a log_debug al igual que la mayoria

    socket_storage = conectar_modulo(HANDSHAKE_PLANIFICADOR, config, "STORAGE");
    if (socket_storage == -1) exit(EXIT_FAILURE);
    log_info(logger, "Conectado a STORAGE exitosamente");
}

//~~~~~~~~~~~~servidor ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

void escuchar_cores(void) {
    char *puerto = config_get_string_value(config, "PUERTO_ESCUCHA");
    int socket_servidor = iniciar_servidor(puerto);
    log_info(logger, "Planificador escuchando en el puerto %s", puerto);

    while (1) {
        int *socket_cliente = malloc(sizeof(int)); //le mandamos al heap pa q no lo pisen
        *socket_cliente = esperar_cliente(socket_servidor);
        if (*socket_cliente == -1) { free(socket_cliente); 
            continue; }

        pthread_t hilo_atencion;
        pthread_create(&hilo_atencion, NULL, atender_core, socket_cliente);
        pthread_detach(hilo_atencion);
    }
}