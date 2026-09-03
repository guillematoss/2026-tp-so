#include "storage_atencion.h"

void* atender_planificador(void* arg) {
    int socket_cliente = *(int*)arg;
    free(arg); 

    op_code codigo = recibir_codigo(socket_cliente);
    
    if (codigo == HANDSHAKE_PLANIFICADOR) {
        log_info(logger, "## Módulo: PLANIFICADOR");
        enviar_codigo(socket_cliente, HANDSHAKE_OK);
    } else if (codigo == CLIENTE_DESCONECTADO) {
        log_warning(logger, "El cliente se desconecto antes de enviar el handshake.");
        liberar_conexion(socket_cliente);
        return NULL;
    } else {
        // Si se intenta conectar un modulo distinto al PLANIFICADOR lo rechazamos
        log_error(logger, "Conexion rechazada: El STORAGE solo atiende al PLANIFICADOR (Código recibido: %d)", codigo);
        liberar_conexion(socket_cliente);
        return NULL;
    }

    // Mantener el hilo vivo para el flujo de datos con el PLANIFICADOR
    while (1) {
        codigo = recibir_codigo(socket_cliente);
        if (codigo == CLIENTE_DESCONECTADO) {
            log_info(logger, "PLANIFICADOR desconectado.");
            break;
        }
        // Futuras implementaciones (Checkpoints 3 y 4)
        // Switch para procesar SAVE_CHECKPOINT, LOAD_CHECKPOINT, DELETE_CHECKPOINT
    }

    liberar_conexion(socket_cliente);
    return NULL;
}