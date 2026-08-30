#include "placa_conexion.h"
#include "placa_atencion.h"

void escuchar_conexiones(void) {
    char *puerto = config_get_string_value(config, "PUERTO_ESCUCHA");
    int socket_servidor = iniciar_servidor(puerto);
    log_info(logger, "Placa escuchando en el puerto %s", puerto);

    while (1) {
        int *socket_cliente = malloc(sizeof(int));
        *socket_cliente = esperar_cliente(socket_servidor);
        if (*socket_cliente == -1) {
            free(socket_cliente);
            continue;
        }

        pthread_t hilo_atencion;
        pthread_create(&hilo_atencion, NULL, atender_conexion, socket_cliente);
        pthread_detach(hilo_atencion);
    }
}