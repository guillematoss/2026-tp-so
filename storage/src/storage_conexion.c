#include "storage_conexion.h"

void escuchar_planificador(void) {
    char* puerto_escucha = configuracion.puerto_escucha;
    if (!puerto_escucha) {
        log_error(logger, "No se encontro PUERTO_ESCUCHA en la configuracion");
        exit(EXIT_FAILURE);
    }

    int socket_servidor = iniciar_servidor(puerto_escucha);
    log_info(logger, "STORAGE iniciado y escuchando en el puerto %s", puerto_escucha);

    while (1) {
        int socket_cliente = esperar_cliente(socket_servidor);
        
        if (socket_cliente != -1) {
            pthread_t hilo_cliente;
            
            int* arg_socket = malloc(sizeof(int));
            *arg_socket = socket_cliente;
            
            // Hilo detached para atender de forma concurrente
            pthread_create(&hilo_cliente, NULL, atender_planificador, arg_socket);
            pthread_detach(hilo_cliente);
        }
    }
}