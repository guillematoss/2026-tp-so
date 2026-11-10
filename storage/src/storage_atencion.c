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
        //si se intenta conectar un modulo distinto al PLANIFICADOR lo rechazamos
        log_error(logger, "Conexion rechazada: El STORAGE solo atiende al PLANIFICADOR (Código recibido: %d)", codigo);
        liberar_conexion(socket_cliente);
        return NULL;
    }

    //mantener el hilo vivo para el flujo de datos con el PLANIFICADOR
    while (1) {
        Paquete pedido;
        if (!recibir_paquete(socket_cliente, &pedido)) {
            log_info(logger, "PLANIFICADOR desconectado.");
            break;
        }

        switch (pedido.codigo_operacion) {
            case GUARDAR_CHECKPOINT: {
                char *nombre = buffer_leer_string(&pedido.payload);
                uint32_t tamanio = buffer_leer_uint32(&pedido.payload);
                void *datos = malloc(tamanio > 0 ? tamanio : 1);
                if (tamanio > 0) {
                    buffer_leer(&pedido.payload, datos, tamanio);
                }

                resultado_operacion resultado = storage_guardar_checkpoint(nombre, datos, tamanio);

                Paquete respuesta;
                crear_paquete(&respuesta, RESPUESTA_GUARDAR_CHECKPOINT);
                buffer_agregar_uint32(&respuesta.payload, (uint32_t) resultado);
                enviar_paquete(socket_cliente, &respuesta);
                liberar_paquete(&respuesta);

                free(datos);
                free(nombre);
                break;
            }

            case CARGAR_CHECKPOINT: {
                char *nombre = buffer_leer_string(&pedido.payload);
                void *datos = NULL;
                uint32_t tamanio = 0;

                resultado_operacion resultado = storage_cargar_checkpoint(nombre, &datos, &tamanio);

                Paquete respuesta;
                crear_paquete(&respuesta, RESPUESTA_CARGAR_CHECKPOINT);
                buffer_agregar_uint32(&respuesta.payload, (uint32_t) resultado);
                if (resultado == RESULTADO_OK) {
                    buffer_agregar_uint32(&respuesta.payload, tamanio);
                    buffer_agregar(&respuesta.payload, datos, tamanio);
                }
                enviar_paquete(socket_cliente, &respuesta);
                liberar_paquete(&respuesta);

                free(datos);
                free(nombre);
                break;
            }

            case ELIMINAR_CHECKPOINT: {
                char *nombre = buffer_leer_string(&pedido.payload);

                resultado_operacion resultado = storage_eliminar_checkpoint(nombre);

                Paquete respuesta;
                crear_paquete(&respuesta, RESPUESTA_ELIMINAR_CHECKPOINT);
                buffer_agregar_uint32(&respuesta.payload, (uint32_t) resultado);
                enviar_paquete(socket_cliente, &respuesta);
                liberar_paquete(&respuesta);

                free(nombre);
                break;
            }

            default:
                log_warning(logger, "Operacion desconocida recibida del PLANIFICADOR: %d", pedido.codigo_operacion);
                break;
        }

        liberar_paquete(&pedido);
    }

    liberar_conexion(socket_cliente);
    return NULL;
}